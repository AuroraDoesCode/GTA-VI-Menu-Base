#include "scripts.hpp"
#include "natives/vehicle_actions.hpp"
extern "C" {
#include <lua.h>
#include <lauxlib.h>
#include <lualib.h>
}
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iterator>
#include <initializer_list>
#include <utility>
#include <stdexcept>
namespace aurora {
using Clock = std::chrono::steady_clock;
namespace {
constexpr std::size_t MemoryLimit = 8 * 1024 * 1024;
constexpr int InstructionLimit = 50000;
constexpr std::size_t MaxTasks = 16;
constexpr std::size_t MaxScripts = 8;
struct Memory {
    std::size_t used = 0;
};
void* allocate(void* ud, void* ptr, std::size_t old, std::size_t n) {
    auto& m = *static_cast<Memory*>(ud);
    if (!ptr)
        old = 0;
    if (!n) {
        std::free(ptr);
        m.used -= old;
        return nullptr;
    }
    if (n > old && n - old > MemoryLimit - std::min(m.used, MemoryLimit))
        return nullptr;
    void* p = std::realloc(ptr, n);
    if (p)
        m.used = m.used - old + n;
    return p;
}
void budget(lua_State* L, lua_Debug*) {
    luaL_error(L, "50,000 instruction budget exceeded");
}
void limit(lua_State* L) {
    lua_sethook(L, budget, LUA_MASKCOUNT, InstructionLimit);
}
std::string utf8(const std::filesystem::path& p) {
    auto s = p.u8string();
    return {s.begin(), s.end()};
}
} // namespace
struct Scripts::Instance {
    struct Task {
        lua_State* thread;
        int ref;
        Clock::time_point due;
    };
    Scripts& owner;
    std::filesystem::path file;
    std::string name;
    Memory memory;
    lua_State* L = nullptr;
    std::vector<Task> tasks;
    int draw_ref = LUA_NOREF, unload_ref = LUA_NOREF;
    UiPort* port = nullptr;
    bool loading = true;
    int ui_calls = 0;
    explicit Instance(Scripts& host, std::filesystem::path path)
        : owner(host), file(std::move(path)), name(utf8(file.filename())) {
        tasks.reserve(MaxTasks);
    }
    ~Instance() {
        if (L)
            lua_close(L);
    }
    void note(const std::string& line) {
        owner.log("[" + name + "] " + line);
    }
    void error(lua_State* s, const char* where) {
        const char* msg = lua_tostring(s, -1);
        const std::string message = std::string(where) + ": " + (msg ? msg : "unknown Lua error");
        note(message);
        owner.notifications_.push(name + ": " + message, NoticeTone::Error);
        lua_settop(s, 0);
    }
    static Instance& self(lua_State* s) {
        return *static_cast<Instance*>(lua_touserdata(s, lua_upvalueindex(1)));
    }
    static int log_info(lua_State* s) {
        const char* msg = luaL_checkstring(s, 1);
        self(s).note(std::string(msg, std::min<std::size_t>(std::strlen(msg), 1024)));
        return 0;
    }
    static int notify(lua_State* s) {
        std::size_t size = 0;
        const char* msg = luaL_checklstring(s, 1, &size);
        const char* tone = luaL_optstring(s, 2, "info");
        NoticeTone value = NoticeTone::Info;
        if (std::strcmp(tone, "success") == 0) value = NoticeTone::Success;
        else if (std::strcmp(tone, "warning") == 0) value = NoticeTone::Warning;
        else if (std::strcmp(tone, "error") == 0) value = NoticeTone::Error;
        else if (std::strcmp(tone, "info") != 0) return luaL_error(s, "unknown notification tone");
        lua_pushboolean(s, self(s).owner.notifications_.push(std::string_view(msg, size), value));
        return 1;
    }
    static int spawn(lua_State* s) {
        auto& i = self(s);
        luaL_checktype(s, 1, LUA_TFUNCTION);
        if (!i.loading)
            return luaL_error(s, "spawn is only allowed while loading a script");
        if (i.tasks.size() >= MaxTasks)
            return luaL_error(s, "task limit reached");
        lua_State* t = lua_newthread(s);
        int ref = luaL_ref(s, LUA_REGISTRYINDEX);
        lua_pushvalue(s, 1);
        lua_xmove(s, t, 1);
        i.tasks.push_back({t, ref, Clock::now()});
        return 0;
    }
    static int wait(lua_State* s) {
        lua_Integer ms = luaL_optinteger(s, 1, 0);
        if (ms < 0 || ms > 3600000)
            return luaL_error(s, "wait expects 0..3600000 ms");
        if (!lua_isyieldable(s))
            return luaL_error(s, "wait must be called from script.spawn");
        lua_pushinteger(s, ms);
        return lua_yield(s, 1);
    }
    static int register_cb(lua_State* s, int& ref) {
        auto& i = self(s);
        if (!i.loading)
            return luaL_error(s, "callbacks must be registered at load time");
        luaL_checktype(s, 1, LUA_TFUNCTION);
        if (ref != LUA_NOREF)
            luaL_unref(s, LUA_REGISTRYINDEX, ref);
        lua_pushvalue(s, 1);
        ref = luaL_ref(s, LUA_REGISTRYINDEX);
        return 0;
    }
    static int on_draw(lua_State* s) {
        return register_cb(s, self(s).draw_ref);
    }
    static int on_unload(lua_State* s) {
        return register_cb(s, self(s).unload_ref);
    }
    static UiPort& ui(lua_State* s) {
        auto& i = self(s);
        if (!i.port)
            luaL_error(s, "UI calls are only valid inside ui.on_draw");
        if (++i.ui_calls > 128)
            luaL_error(s, "UI widget limit reached");
        return *i.port;
    }
    static int text(lua_State* s) {
        const char* t = luaL_checkstring(s, 1);
        ui(s).text(t);
        return 0;
    }
    static int button(lua_State* s) {
        const char* t = luaL_checkstring(s, 1);
        lua_pushboolean(s, ui(s).button(t));
        return 1;
    }
    static int checkbox(lua_State* s) {
        const char* t = luaL_checkstring(s, 1);
        bool v = lua_toboolean(s, 2) != 0;
        lua_pushboolean(s, ui(s).checkbox(t, v));
        return 1;
    }
    static int slider(lua_State* s) {
        const char* t = luaL_checkstring(s, 1);
        float v = static_cast<float>(luaL_checknumber(s, 2));
        float lo = static_cast<float>(luaL_checknumber(s, 3)),
              hi = static_cast<float>(luaL_checknumber(s, 4));
        if (!std::isfinite(v) || !std::isfinite(lo) || !std::isfinite(hi) || lo >= hi)
            return luaL_error(s, "invalid slider range");
        lua_pushnumber(s, ui(s).slider(t, std::clamp(v, lo, hi), lo, hi));
        return 1;
    }
    static int image(lua_State* s) {
        const char* path = luaL_checkstring(s, 1);
        float w = static_cast<float>(luaL_checknumber(s, 2)), h = static_cast<float>(luaL_checknumber(s, 3));
        if (!(w > 0 && h > 0 && w <= 1024 && h <= 1024))
            return luaL_error(s, "image size must be 1..1024");
        lua_pushboolean(s, ui(s).image(path, w, h));
        return 1;
    }
    static GameSnapshot game_state(lua_State* s) noexcept {
        auto* g = self(s).owner.game_;
        return g ? g->snapshot() : GameSnapshot{};
    }
    static int game_player(lua_State* l) {
        auto v = game_state(l);
        if (!v.player_valid) {
            lua_pushnil(l);
            return 1;
        }
        lua_createtable(l, 0, 9);
        auto number = [&](const char* k, lua_Number n) {
            lua_pushnumber(l, n);
            lua_setfield(l, -2, k);
        };
        auto integer = [&](const char* k, lua_Integer n) {
            lua_pushinteger(l, n);
            lua_setfield(l, -2, k);
        };
        number("x", v.x);
        number("y", v.y);
        number("z", v.z);
        number("heading", v.heading);
        integer("health", v.health);
        integer("model", v.model);
        integer("frame", v.frame);
        integer("timer_ms", v.timer_ms);
        lua_pushboolean(l, v.in_vehicle);
        lua_setfield(l, -2, "in_vehicle");
        lua_pushboolean(l, v.writes_enabled);
        lua_setfield(l, -2, "writes_enabled");
        if (v.extras_valid) {
            integer("max_health", v.max_health);
            integer("wanted", v.wanted);
            lua_pushboolean(l, v.visible);
            lua_setfield(l, -2, "visible");
        }
        lua_pushboolean(l, v.wanted_cap_available);
        lua_setfield(l, -2, "wanted_cap_available");
        if (v.wanted_cap_available)
            integer("wanted_cap", v.wanted_cap);
        lua_pushinteger(l, v.player_extra_mask);
        lua_setfield(l, -2, "player_extra_mask");
        lua_pushboolean(l, v.infinite_ammo_requested);
        lua_setfield(l, -2, "infinite_ammo_requested");
        lua_pushboolean(l, v.ragdoll_available);
        lua_setfield(l, -2, "ragdoll_available");
        lua_pushboolean(l, v.god_requested);
        lua_setfield(l, -2, "god_requested");
        lua_pushboolean(l, v.never_wanted);
        lua_setfield(l, -2, "never_wanted");
        return 1;
    }
    static int submit(lua_State* l, PlayerAction a) {
        auto* g = self(l).owner.game_;
        lua_pushboolean(l, g && g->request_player_action(a));
        return 1;
    }
    static bool checked_bool(lua_State* l) {
        luaL_checktype(l, 1, LUA_TBOOLEAN);
        return lua_toboolean(l, 1) != 0;
    }
    static int game_seatbelt(lua_State* l) {
        return submit(l, {ActionKind::Seatbelt, checked_bool(l)});
    }
    static int game_heading(lua_State* l) {
        double n = luaL_checknumber(l, 1);
        if (!std::isfinite(n) || n < 0 || n > 360) {
            lua_pushboolean(l, 0);
            return 1;
        }
        return submit(l, {ActionKind::Heading, false, static_cast<float>(n)});
    }
    static int game_infinite_ammo(lua_State* l) {
        return submit(l, {ActionKind::InfiniteAmmo, checked_bool(l)});
    }
    static int game_refill_ammo(lua_State* l) {
        return submit(l, {ActionKind::RefillAmmo});
    }
    static int game_weapon_set(lua_State* l) {
        auto n = luaL_checkinteger(l, 1);
        if (n < 0 || n > 3) {
            lua_pushboolean(l, 0);
            return 1;
        }
        return submit(l, {ActionKind::GiveWeaponSet, false, static_cast<float>(n)});
    }
    static int game_all_weapons(lua_State* l) {
        return submit(l, {ActionKind::GiveAllWeapons});
    }
    static int game_ragdoll(lua_State* l) {
        return submit(l, {ActionKind::Ragdoll, checked_bool(l)});
    }
    static int game_health_percent(lua_State* l) {
        double n = luaL_checknumber(l, 1);
        if (!std::isfinite(n) || n < 1 || n > 100) {
            lua_pushboolean(l, 0);
            return 1;
        }
        return submit(l, {ActionKind::HealthPercent, false, static_cast<float>(n)});
    }
    static int game_heal(lua_State* l) {
        return submit(l, {ActionKind::Heal});
    }
    static int game_god(lua_State* l) {
        return submit(l, {ActionKind::God, checked_bool(l)});
    }
    static int game_visible(lua_State* l) {
        return submit(l, {ActionKind::Visible, checked_bool(l)});
    }
    static int game_clear_wanted(lua_State* l) {
        return submit(l, {ActionKind::ClearWanted});
    }
    static int game_never_wanted(lua_State* l) {
        return submit(l, {ActionKind::NeverWanted, checked_bool(l)});
    }
    static int game_teleport(lua_State* l) {
        double x = luaL_checknumber(l, 1), y = luaL_checknumber(l, 2), z = luaL_checknumber(l, 3);
        if (!std::isfinite(x) || !std::isfinite(y) || !std::isfinite(z) || std::abs(x) > 20000 ||
            std::abs(y) > 20000 || std::abs(z) > 3000) {
            lua_pushboolean(l, 0);
            return 1;
        }
        return submit(l, {ActionKind::Teleport, false, static_cast<float>(x), static_cast<float>(y),
                          static_cast<float>(z)});
    }
    static int vehicle_submit(lua_State* l, VehicleAction a) {
        auto* g = self(l).owner.game_;
        lua_pushboolean(l, g && native::valid_vehicle_action(a) && g->request_vehicle_action(a));
        return 1;
    }
    static int game_vehicle(lua_State* l) {
        auto v = game_state(l);
        if (!v.vehicle_valid) {
            lua_pushnil(l);
            return 1;
        }
        lua_newtable(l);
        char key[24]{};
        std::snprintf(key, sizeof(key), "%016llX", static_cast<unsigned long long>(v.vehicle_model));
        lua_pushstring(l, key);
        lua_setfield(l, -2, "model");
        lua_pushnumber(l, v.vehicle_speed);
        lua_setfield(l, -2, "speed");
        lua_pushnumber(l, v.engine_health);
        lua_setfield(l, -2, "engine_health");
        lua_pushnumber(l, v.body_health);
        lua_setfield(l, -2, "body_health");
        lua_pushboolean(l, v.vehicle_doors_available);
        lua_setfield(l, -2, "doors_available");
        lua_pushboolean(l, v.vehicle_engine_restore_available);
        lua_setfield(l, -2, "engine_restore_available");
        return 1;
    }
    static int game_spawn_vehicle(lua_State* l) {
        luaL_checktype(l, 1, LUA_TSTRING);
        size_t len = 0;
        const char* key = lua_tolstring(l, 1, &len);
        bool warp = false;
        if (!lua_isnoneornil(l, 2)) {
            luaL_checktype(l, 2, LUA_TBOOLEAN);
            warp = lua_toboolean(l, 2) != 0;
        }
        bool ground = true;
        if (!lua_isnoneornil(l, 3)) {
            luaL_checktype(l, 3, LUA_TBOOLEAN);
            ground = lua_toboolean(l, 3) != 0;
        }
        return vehicle_submit(
            l, {VehicleKind::Spawn, warp, 0, native::parse_model(std::string_view(key, len)), ground});
    }
    static int game_vehicle_repair(lua_State* l) {
        return vehicle_submit(l, {VehicleKind::Repair});
    }
    static int game_vehicle_wash(lua_State* l) {
        return vehicle_submit(l, {VehicleKind::Wash});
    }
    static int game_vehicle_engine(lua_State* l) {
        return vehicle_submit(l, {VehicleKind::Engine, checked_bool(l)});
    }
    static int game_vehicle_protection(lua_State* l) {
        return vehicle_submit(l, {VehicleKind::Protection, checked_bool(l)});
    }
    static int game_vehicle_gravity(lua_State* l) {
        return vehicle_submit(l, {VehicleKind::Gravity, checked_bool(l)});
    }
    static int game_vehicle_handbrake(lua_State* l) {
        return vehicle_submit(l, {VehicleKind::Handbrake, checked_bool(l)});
    }
    static int game_vehicle_ground(lua_State* l) {
        return vehicle_submit(l, {VehicleKind::Ground});
    }
    static int game_vehicle_close_doors(lua_State* l) {
        return vehicle_submit(l, {VehicleKind::CloseDoors});
    }
    static int vehicle_number(lua_State* l, VehicleKind k) {
        double n = luaL_checknumber(l, 1);
        if (!std::isfinite(n) || std::abs(n) > 100) {
            lua_pushboolean(l, 0);
            return 1;
        }
        return vehicle_submit(l, {k, false, static_cast<float>(n)});
    }
    static int game_vehicle_dirt(lua_State* l) {
        return vehicle_number(l, VehicleKind::Dirt);
    }
    static int game_vehicle_door(lua_State* l) {
        double n = luaL_checknumber(l, 1);
        bool on = lua_toboolean(l, 2) != 0;
        luaL_checktype(l, 2, LUA_TBOOLEAN);
        if (!std::isfinite(n) || n < 0 || n > 5 || std::floor(n) != n) {
            lua_pushboolean(l, 0);
            return 1;
        }
        return vehicle_submit(l, {VehicleKind::Door, on, static_cast<float>(n)});
    }
    static int game_vehicle_restore_engine(lua_State* l) {
        return vehicle_submit(l, {VehicleKind::RestoreEngine});
    }
    static int game_vehicle_lights(lua_State* l) {
        return vehicle_number(l, VehicleKind::Lights);
    }
    static int game_vehicle_speed(lua_State* l) {
        return vehicle_number(l, VehicleKind::Speed);
    }
    static int game_vehicle_power(lua_State* l) {
        return vehicle_number(l, VehicleKind::Power);
    }
    static int game_vehicle_top_speed(lua_State* l) {
        return vehicle_number(l, VehicleKind::TopSpeed);
    }
    static int game_vehicle_status(lua_State* l) {
        auto s = game_state(l);
        lua_pushstring(l, s.vehicle_status);
        lua_pushboolean(l, s.spawn_busy);
        lua_pushinteger(l, static_cast<lua_Integer>(s.vehicle_completed));
        lua_pushinteger(l, static_cast<lua_Integer>(s.vehicle_failed));
        return 4;
    }
    static int game_action_status(lua_State* l) {
        auto s = game_state(l);
        lua_pushstring(l, s.action_status);
        lua_pushinteger(l, static_cast<lua_Integer>(s.action_completed));
        lua_pushinteger(l, static_cast<lua_Integer>(s.action_failed));
        return 3;
    }
    static int game_native_count(lua_State* s) {
        lua_pushinteger(s, static_cast<lua_Integer>(game_state(s).native_count));
        return 1;
    }
    static int game_ambiguous_count(lua_State* s) {
        lua_pushinteger(s, static_cast<lua_Integer>(game_state(s).ambiguous_count));
        return 1;
    }
    static int game_status(lua_State* s) {
        lua_pushstring(s, game_state(s).status);
        return 1;
    }
    static int game_ticks(lua_State* s) {
        lua_pushinteger(s, static_cast<lua_Integer>(game_state(s).ticks));
        return 1;
    }
    static int game_request(lua_State* s) {
        auto* g = self(s).owner.game_;
        lua_pushboolean(s, g && g->request_mission_hash());
        return 1;
    }
    static int game_mission(lua_State* s) {
        auto v = game_state(s);
        if (v.result_valid)
            lua_pushinteger(s, v.mission_hash);
        else
            lua_pushnil(s);
        return 1;
    }
    void table(const char* name_, std::initializer_list<std::pair<const char*, lua_CFunction>> members) {
        lua_newtable(L);
        for (auto [key, fn] : members) {
            lua_pushlightuserdata(L, this);
            lua_pushcclosure(L, fn, 1);
            lua_setfield(L, -2, key);
        }
        lua_setglobal(L, name_);
    }
    static int init(lua_State* s) {
        auto& i = *static_cast<Instance*>(lua_touserdata(s, 1));
        for (auto [name_, fn] : {std::pair<const char*, lua_CFunction>{"_G", luaopen_base},
                                 {LUA_TABLIBNAME, luaopen_table},
                                 {LUA_STRLIBNAME, luaopen_string},
                                 {LUA_MATHLIBNAME, luaopen_math},
                                 {LUA_UTF8LIBNAME, luaopen_utf8}}) {
            luaL_requiref(s, name_, fn, 1);
            lua_pop(s, 1);
        }
        for (auto name_ :
             {"dofile", "loadfile", "load", "collectgarbage", "pcall", "xpcall", "print", "setmetatable"}) {
            lua_pushnil(s);
            lua_setglobal(s, name_);
        }
        i.table("game", {{"status", game_status},
                         {"player", game_player},
                         {"native_count", game_native_count},
                         {"ambiguous_count", game_ambiguous_count},
                         {"ticks", game_ticks},
                         {"request_mission_hash", game_request},
                         {"mission_hash", game_mission},
                         {"heal", game_heal},
                         {"set_ragdoll_allowed", game_ragdoll},
                         {"set_seatbelt", game_seatbelt},
                         {"set_heading", game_heading},
                         {"set_infinite_ammo", game_infinite_ammo},
                         {"refill_ammo", game_refill_ammo},
                         {"give_weapon_set", game_weapon_set},
                         {"give_all_weapons", game_all_weapons},
                         {"set_health_percent", game_health_percent},
                         {"set_god_mode", game_god},
                         {"set_visible", game_visible},
                         {"clear_wanted", game_clear_wanted},
                         {"set_never_wanted", game_never_wanted},
                         {"teleport", game_teleport},
                         {"action_status", game_action_status},
                         {"vehicle", game_vehicle},
                         {"spawn_vehicle", game_spawn_vehicle},
                         {"vehicle_repair", game_vehicle_repair},
                         {"vehicle_wash", game_vehicle_wash},
                         {"vehicle_dirt", game_vehicle_dirt},
                         {"vehicle_door", game_vehicle_door},
                         {"vehicle_restore_engine", game_vehicle_restore_engine},
                         {"vehicle_engine", game_vehicle_engine},
                         {"vehicle_protection", game_vehicle_protection},
                         {"vehicle_gravity", game_vehicle_gravity},
                         {"vehicle_handbrake", game_vehicle_handbrake},
                         {"vehicle_ground", game_vehicle_ground},
                         {"vehicle_close_doors", game_vehicle_close_doors},
                         {"vehicle_lights", game_vehicle_lights},
                         {"vehicle_speed", game_vehicle_speed},
                         {"vehicle_power", game_vehicle_power},
                         {"vehicle_top_speed", game_vehicle_top_speed},
                         {"vehicle_action_status", game_vehicle_status}});
        i.table("logger", {{"info", log_info}});
        i.table("notifications", {{"push", notify}});
        i.table("script", {{"spawn", spawn}, {"wait", wait}, {"on_unload", on_unload}});
        i.table("ui", {{"notify", notify},
                       {"on_draw", on_draw},
                       {"text", text},
                       {"button", button},
                       {"checkbox", checkbox},
                       {"slider", slider},
                       {"image", image}});
        return 0;
    }
    bool start(const std::string& source) {
        L = lua_newstate(allocate, &memory);
        if (!L) {
            note("could not create Lua state");
            return false;
        }
        lua_pushcfunction(L, init);
        lua_pushlightuserdata(L, this);
        if (lua_pcall(L, 1, 0, 0) != LUA_OK) {
            error(L, "initialisation");
            return false;
        }
        if (luaL_loadbufferx(L, source.data(), source.size(), name.c_str(), "t") != LUA_OK) {
            error(L, "parse");
            return false;
        }
        limit(L);
        if (lua_pcall(L, 0, 0, 0) != LUA_OK) {
            error(L, "load");
            return false;
        }
        loading = false;
        note("loaded");
        return true;
    }
    void callback(int ref, const char* where) {
        if (ref == LUA_NOREF)
            return;
        lua_rawgeti(L, LUA_REGISTRYINDEX, ref);
        limit(L);
        if (lua_pcall(L, 0, 0, 0) != LUA_OK) {
            error(L, where);
            if (ref == draw_ref) {
                luaL_unref(L, LUA_REGISTRYINDEX, draw_ref);
                draw_ref = LUA_NOREF;
            }
        }
    }
    void tick() {
        const auto now = Clock::now();
        for (auto it = tasks.begin(); it != tasks.end();) {
            if (now < it->due) {
                ++it;
                continue;
            }
            limit(it->thread); // Reset on every resume, never cumulatively across yields.
            int n = 0;
            int status = lua_resume(it->thread, nullptr, 0, &n);
            if (status == LUA_YIELD) {
                lua_Integer ms = n == 1 && lua_isinteger(it->thread, -1) ? lua_tointeger(it->thread, -1) : 0;
                lua_settop(it->thread, 0);
                it->due = now + std::chrono::milliseconds(std::clamp<lua_Integer>(ms, 0, 3600000));
                ++it;
            } else {
                if (status != LUA_OK)
                    error(it->thread, "task");
                luaL_unref(L, LUA_REGISTRYINDEX, it->ref);
                it = tasks.erase(it);
            }
        }
    }
};
Scripts::Scripts(std::filesystem::path directory, GamePort* game)
    : directory_(std::filesystem::absolute(std::move(directory))), game_(game) {
    std::filesystem::create_directories(directory_);
}
Scripts::~Scripts() {
    unload_all();
}
std::filesystem::path Scripts::resolve(const std::filesystem::path& file) const {
    if (file.empty() || file.has_parent_path() || file.extension() != ".lua")
        throw std::runtime_error("expected a .lua filename in scripts/");
    auto path = std::filesystem::canonical(directory_ / file);
    if (path.parent_path() != std::filesystem::canonical(directory_) ||
        !std::filesystem::is_regular_file(path))
        throw std::runtime_error("script outside scripts/");
    return path;
}
void Scripts::log(const std::string& msg) {
    if (logs_.size() >= 256)
        logs_.erase(logs_.begin());
    logs_.push_back(msg);
}
std::vector<Scripts::Entry> Scripts::entries() const {
    std::vector<Entry> out;
    std::error_code ec;
    for (std::filesystem::directory_iterator it(directory_, ec), end; !ec && it != end; it.increment(ec)) {
        auto p = it->path();
        if (p.extension() != ".lua" || !it->is_regular_file(ec))
            continue;
        bool active = std::any_of(active_.begin(), active_.end(),
                                  [&](const auto& i) { return i->file.filename() == p.filename(); });
        out.push_back({p.filename(), active, active ? "Loaded" : "Stopped"});
    }
    std::sort(out.begin(), out.end(), [](auto& a, auto& b) { return a.file < b.file; });
    return out;
}
bool Scripts::load(const std::filesystem::path& file) {
    try {
        auto path = resolve(file);
        if (std::any_of(active_.begin(), active_.end(), [&](auto& i) { return i->file == path; }))
            return true;
        if (active_.size() >= MaxScripts)
            throw std::runtime_error("script limit reached");
        if (std::filesystem::file_size(path) > 256 * 1024)
            throw std::runtime_error("script exceeds 256 KiB");
        std::ifstream in(path, std::ios::binary);
        if (!in)
            throw std::runtime_error("cannot open script");
        std::string src((std::istreambuf_iterator<char>(in)), {});
        auto instance = std::make_unique<Instance>(*this, path);
        if (!instance->start(src))
            return false;
        active_.push_back(std::move(instance));
        notifications_.push(utf8(file) + " loaded", NoticeTone::Success);
        return true;
    } catch (const std::exception& e) {
        log(std::string("Load: ") + e.what());
        notifications_.push(std::string("Lua load: ") + e.what(), NoticeTone::Error);
        return false;
    }
}
void Scripts::unload(const std::filesystem::path& file) {
    auto it =
        std::find_if(active_.begin(), active_.end(), [&](auto& i) { return i->file.filename() == file; });
    if (it == active_.end())
        return;
    (*it)->callback((*it)->unload_ref, "unload");
    (*it)->note("unloaded");
    notifications_.push(utf8(file) + " unloaded", NoticeTone::Info);
    active_.erase(it);
}
void Scripts::unload_all() {
    while (!active_.empty())
        unload(active_.back()->file.filename());
}
void Scripts::tick() {
    for (auto& i : active_)
        i->tick();
}
void Scripts::draw(const std::filesystem::path& file, UiPort& ui) {
    for (auto& i : active_)
        if (i->file.filename() == file) {
            i->port = &ui;
            i->ui_calls = 0;
            i->callback(i->draw_ref, "draw");
            i->port = nullptr;
            break;
        }
}
} // namespace aurora

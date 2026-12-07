#include "scripts.hpp"
extern "C" {
#include <lua.h>
#include <lauxlib.h>
#include <lualib.h>
}
#include <algorithm>
#include <cmath>
#include <cstdlib>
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
struct Memory { std::size_t used = 0; };
void* allocate(void* ud, void* ptr, std::size_t old, std::size_t n) {
    auto& m = *static_cast<Memory*>(ud);
    if (!ptr) old = 0;
    if (!n) { std::free(ptr); m.used -= old; return nullptr; }
    if (n > old && n - old > MemoryLimit - std::min(m.used, MemoryLimit)) return nullptr;
    void* p = std::realloc(ptr, n);
    if (p) m.used = m.used - old + n;
    return p;
}
void budget(lua_State* L, lua_Debug*) { luaL_error(L, "50,000 instruction budget exceeded"); }
void limit(lua_State* L) { lua_sethook(L, budget, LUA_MASKCOUNT, InstructionLimit); }
std::string utf8(const std::filesystem::path& p) { auto s = p.u8string(); return {s.begin(), s.end()}; }
}
struct Scripts::Instance {
    struct Task { lua_State* thread; int ref; Clock::time_point due; };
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
        : owner(host), file(std::move(path)), name(utf8(file.filename())) { tasks.reserve(MaxTasks); }
    ~Instance() { if (L) lua_close(L); }
    void note(const std::string& line) { owner.log("[" + name + "] " + line); }
    void error(lua_State* s, const char* where) {
        const char* msg = lua_tostring(s, -1);
        note(std::string(where) + ": " + (msg ? msg : "unknown Lua error"));
        lua_settop(s, 0);
    }
    static Instance& self(lua_State* s) { return *static_cast<Instance*>(lua_touserdata(s, lua_upvalueindex(1))); }
    static int log_info(lua_State* s) {
        const char* msg = luaL_checkstring(s, 1);
        self(s).note(std::string(msg, std::min<std::size_t>(std::strlen(msg), 1024)));
        return 0;
    }
    static int spawn(lua_State* s) {
        auto& i = self(s);
        luaL_checktype(s, 1, LUA_TFUNCTION);
        if (!i.loading) return luaL_error(s, "spawn is only allowed while loading a script");
        if (i.tasks.size() >= MaxTasks) return luaL_error(s, "task limit reached");
        lua_State* t = lua_newthread(s);
        int ref = luaL_ref(s, LUA_REGISTRYINDEX);
        lua_pushvalue(s, 1); lua_xmove(s, t, 1);
        i.tasks.push_back({t, ref, Clock::now()});
        return 0;
    }
    static int wait(lua_State* s) {
        lua_Integer ms = luaL_optinteger(s, 1, 0);
        if (ms < 0 || ms > 3600000) return luaL_error(s, "wait expects 0..3600000 ms");
        if (!lua_isyieldable(s)) return luaL_error(s, "wait must be called from script.spawn");
        lua_pushinteger(s, ms);
        return lua_yield(s, 1);
    }
    static int register_cb(lua_State* s, int& ref) {
        auto& i = self(s);
        if (!i.loading) return luaL_error(s, "callbacks must be registered at load time");
        luaL_checktype(s, 1, LUA_TFUNCTION);
        if (ref != LUA_NOREF) luaL_unref(s, LUA_REGISTRYINDEX, ref);
        lua_pushvalue(s, 1); ref = luaL_ref(s, LUA_REGISTRYINDEX); return 0;
    }
    static int on_draw(lua_State* s) { return register_cb(s, self(s).draw_ref); }
    static int on_unload(lua_State* s) { return register_cb(s, self(s).unload_ref); }
    static UiPort& ui(lua_State* s) {
        auto& i = self(s);
        if (!i.port) luaL_error(s, "UI calls are only valid inside ui.on_draw");
        if (++i.ui_calls > 128) luaL_error(s, "UI widget limit reached");
        return *i.port;
    }
    static int text(lua_State* s) { const char* t = luaL_checkstring(s, 1); ui(s).text(t); return 0; }
    static int button(lua_State* s) { const char* t = luaL_checkstring(s, 1); lua_pushboolean(s, ui(s).button(t)); return 1; }
    static int checkbox(lua_State* s) { const char* t = luaL_checkstring(s, 1); bool v = lua_toboolean(s, 2) != 0; lua_pushboolean(s, ui(s).checkbox(t,v)); return 1; }
    static int slider(lua_State* s) {
        const char* t = luaL_checkstring(s, 1);
        float v = static_cast<float>(luaL_checknumber(s, 2));
        float lo = static_cast<float>(luaL_checknumber(s, 3)), hi = static_cast<float>(luaL_checknumber(s, 4));
        if (!std::isfinite(v) || !std::isfinite(lo) || !std::isfinite(hi) || lo >= hi) return luaL_error(s, "invalid slider range");
        lua_pushnumber(s, ui(s).slider(t, std::clamp(v,lo,hi),lo,hi)); return 1;
    }
    static int image(lua_State* s) {
        const char* path = luaL_checkstring(s, 1);
        float w = static_cast<float>(luaL_checknumber(s, 2)), h = static_cast<float>(luaL_checknumber(s, 3));
        if (!(w > 0 && h > 0 && w <= 1024 && h <= 1024)) return luaL_error(s,"image size must be 1..1024");
        lua_pushboolean(s, ui(s).image(path,w,h)); return 1;
    }
    static GameSnapshot game_state(lua_State* s) noexcept {
        auto* g=self(s).owner.game_;return g?g->snapshot():GameSnapshot{};
    }
    static int game_native_count(lua_State* s) { lua_pushinteger(s,static_cast<lua_Integer>(game_state(s).native_count));return 1; }
    static int game_ambiguous_count(lua_State* s) { lua_pushinteger(s,static_cast<lua_Integer>(game_state(s).ambiguous_count));return 1; }
    static int game_status(lua_State* s) { lua_pushstring(s,game_state(s).status);return 1; }
    static int game_ticks(lua_State* s) { lua_pushinteger(s,static_cast<lua_Integer>(game_state(s).ticks));return 1; }
    static int game_request(lua_State* s) { auto* g=self(s).owner.game_;lua_pushboolean(s,g&&g->request_mission_hash());return 1; }
    static int game_mission(lua_State* s) { auto v=game_state(s);if(v.result_valid)lua_pushinteger(s,v.mission_hash);else lua_pushnil(s);return 1; }
    void table(const char* name_, std::initializer_list<std::pair<const char*, lua_CFunction>> members) {
        lua_newtable(L);
        for (auto [key, fn] : members) { lua_pushlightuserdata(L,this); lua_pushcclosure(L,fn,1); lua_setfield(L,-2,key); }
        lua_setglobal(L,name_);
    }
    static int init(lua_State* s) {
        auto& i = *static_cast<Instance*>(lua_touserdata(s,1));
        for (auto [name_,fn] : {std::pair<const char*,lua_CFunction>{"_G",luaopen_base}, {LUA_TABLIBNAME,luaopen_table}, {LUA_STRLIBNAME,luaopen_string}, {LUA_MATHLIBNAME,luaopen_math}, {LUA_UTF8LIBNAME,luaopen_utf8}}) {
            luaL_requiref(s,name_,fn,1); lua_pop(s,1);
        }
        for (auto name_ : {"dofile","loadfile","load","collectgarbage","pcall","xpcall","print","setmetatable"}) { lua_pushnil(s); lua_setglobal(s,name_); }
        i.table("game",{{"status",game_status},{"native_count",game_native_count},{"ambiguous_count",game_ambiguous_count},{"ticks",game_ticks},{"request_mission_hash",game_request},{"mission_hash",game_mission}});
        i.table("logger",{{"info",log_info}});
        i.table("script",{{"spawn",spawn},{"wait",wait},{"on_unload",on_unload}});
        i.table("ui",{{"on_draw",on_draw},{"text",text},{"button",button},{"checkbox",checkbox},{"slider",slider},{"image",image}});
        return 0;
    }
    bool start(const std::string& source) {
        L = lua_newstate(allocate,&memory);
        if (!L) { note("could not create Lua state"); return false; }
        lua_pushcfunction(L,init); lua_pushlightuserdata(L,this);
        if (lua_pcall(L,1,0,0) != LUA_OK) { error(L,"initialisation"); return false; }
        if (luaL_loadbufferx(L,source.data(),source.size(),name.c_str(),"t") != LUA_OK) { error(L,"parse"); return false; }
        limit(L);
        if (lua_pcall(L,0,0,0) != LUA_OK) { error(L,"load"); return false; }
        loading = false; note("loaded"); return true;
    }
    void callback(int ref, const char* where) {
        if (ref == LUA_NOREF) return;
        lua_rawgeti(L,LUA_REGISTRYINDEX,ref); limit(L);
        if (lua_pcall(L,0,0,0) != LUA_OK) { error(L,where); if (ref == draw_ref) { luaL_unref(L,LUA_REGISTRYINDEX,draw_ref); draw_ref = LUA_NOREF; } }
    }
    void tick() {
        const auto now = Clock::now();
        for (auto it = tasks.begin(); it != tasks.end();) {
            if (now < it->due) { ++it; continue; }
            limit(it->thread); // Reset on every resume, never cumulatively across yields.
            int n = 0;
            int status = lua_resume(it->thread,nullptr,0,&n);
            if (status == LUA_YIELD) {
                lua_Integer ms = n == 1 && lua_isinteger(it->thread,-1) ? lua_tointeger(it->thread,-1) : 0;
                lua_settop(it->thread,0);
                it->due = now + std::chrono::milliseconds(std::clamp<lua_Integer>(ms,0,3600000)); ++it;
            } else {
                if (status != LUA_OK) error(it->thread,"task");
                luaL_unref(L,LUA_REGISTRYINDEX,it->ref); it = tasks.erase(it);
            }
        }
    }
};
Scripts::Scripts(std::filesystem::path directory,GamePort* game):directory_(std::filesystem::absolute(std::move(directory))),game_(game) { std::filesystem::create_directories(directory_); }
Scripts::~Scripts() { unload_all(); }
std::filesystem::path Scripts::resolve(const std::filesystem::path& file) const {
    if (file.empty() || file.has_parent_path() || file.extension() != ".lua") throw std::runtime_error("expected a .lua filename in scripts/");
    auto path = std::filesystem::canonical(directory_/file);
    if (path.parent_path() != std::filesystem::canonical(directory_) || !std::filesystem::is_regular_file(path)) throw std::runtime_error("script outside scripts/");
    return path;
}
void Scripts::log(const std::string& msg) { if (logs_.size() >= 256) logs_.erase(logs_.begin()); logs_.push_back(msg); }
std::vector<Scripts::Entry> Scripts::entries() const {
    std::vector<Entry> out;
    std::error_code ec;
    for (std::filesystem::directory_iterator it(directory_,ec), end; !ec && it != end; it.increment(ec)) {
        auto p = it->path(); if (p.extension() != ".lua" || !it->is_regular_file(ec)) continue;
        bool active = std::any_of(active_.begin(),active_.end(),[&](const auto& i){ return i->file.filename() == p.filename(); });
        out.push_back({p.filename(),active,active?"Loaded":"Stopped"});
    }
    std::sort(out.begin(),out.end(),[](auto& a,auto& b){return a.file < b.file;}); return out;
}
bool Scripts::load(const std::filesystem::path& file) {
    try {
        auto path = resolve(file);
        if (std::any_of(active_.begin(),active_.end(),[&](auto& i){return i->file == path;})) return true;
        if (active_.size() >= MaxScripts) throw std::runtime_error("script limit reached");
        if (std::filesystem::file_size(path) > 256*1024) throw std::runtime_error("script exceeds 256 KiB");
        std::ifstream in(path,std::ios::binary); if (!in) throw std::runtime_error("cannot open script");
        std::string src((std::istreambuf_iterator<char>(in)),{});
        auto instance = std::make_unique<Instance>(*this,path);
        if (!instance->start(src)) return false;
        active_.push_back(std::move(instance)); return true;
    } catch (const std::exception& e) { log(std::string("Load: ")+e.what()); return false; }
}
void Scripts::unload(const std::filesystem::path& file) {
    auto it=std::find_if(active_.begin(),active_.end(),[&](auto& i){return i->file.filename()==file;});
    if (it==active_.end()) return;
    (*it)->callback((*it)->unload_ref,"unload"); (*it)->note("unloaded"); active_.erase(it);
}
void Scripts::unload_all() { while (!active_.empty()) unload(active_.back()->file.filename()); }
void Scripts::tick() { for(auto& i:active_) i->tick(); }
void Scripts::draw(const std::filesystem::path& file, UiPort& ui) {
    for (auto& i : active_) if (i->file.filename()==file) { i->port=&ui; i->ui_calls=0; i->callback(i->draw_ref,"draw"); i->port=nullptr; break; }
}
}

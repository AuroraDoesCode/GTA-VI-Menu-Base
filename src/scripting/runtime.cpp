#include "scripting/runtime.hpp"
#include "ui/fontawesome_icons.hpp"
#include "games/common/gta_v_vehicle_features.hpp"
#include "scripting/script_storage.hpp"
#include "scripting/script_menu.hpp"
#include "scripting/script_utility.hpp"
#include "scripting/script_reference.hpp"
#include "games/gta_vi/natives/native_dictionary_lua.hpp"
#include "scripting/native_views.hpp"
#include "scripting/player_requests.hpp"
#include <charconv>
#include <limits>
#include "games/gta_vi/natives/vehicle_actions.hpp"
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
}
struct Scripts::Instance {
    struct Task {
        lua_State* thread;
        int ref;
        Clock::time_point due;
        lua_Integer id;
        bool cancelled = false;
    };
    Scripts& owner;
    std::filesystem::path file;
    std::string name;
    Memory memory;
    script_storage::Values config_values;
    bool config_loaded = false;
    lua_State* L = nullptr;
    std::vector<Task> tasks;
    int draw_ref = LUA_NOREF, menu_ref = LUA_NOREF, unload_ref = LUA_NOREF;
    int window_ref = LUA_NOREF, hud_ref = LUA_NOREF;
    std::string window_title;
    float window_width = 400, window_height = 300;
    bool window_visible = true;
    DrawPort* draw_port = nullptr;
    int hud_calls = 0, scope_depth = 0;
    bool table_scope_stack[8]{};
    UiPort* port = nullptr;
    bool loading = true, unloading = false;
    lua_Integer next_task_id = 1;
    enum Event { Ready, Unready, PlayerChanged, VehicleEntered, VehicleExited, WantedChanged, Tick, EventCount };
    const char* event_names[EventCount] = {"ready", "unready", "player_changed", "vehicle_entered", "vehicle_exited", "wanted_changed", "tick"};
    int event_refs[EventCount] = {LUA_NOREF, LUA_NOREF, LUA_NOREF, LUA_NOREF, LUA_NOREF, LUA_NOREF, LUA_NOREF};
    GameSnapshot previous{};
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

    static int module_chunk(lua_State* s) {
        std::size_t size{};
        const char* name = luaL_checklstring(s, 1, &size);
        try {
            auto path = script_storage::module_path(self(s).owner.directory_, std::string(name, size));
            auto source = script_storage::read_bounded(path, 256 * 1024);
            if (luaL_loadbufferx(s, source.data(), source.size(), name, "t") == LUA_OK) return 1;
        } catch (const std::exception& e) { lua_pushstring(s, e.what()); }
        return lua_error(s);
    }
    void ensure_config() {
        if (config_loaded) return;
        config_values = script_storage::load(script_storage::config_path(owner.directory_, name));
        config_loaded = true;
    }
    static int config_get(lua_State* s) {
        std::size_t len{};
        const char* key = luaL_checklstring(s, 1, &len);
        auto& i = self(s);
        try {
            std::string k(key, len);
            if (!script_storage::identifier(k)) throw std::runtime_error("invalid config key");
            i.ensure_config();
            auto it = i.config_values.find(k);
            if (it == i.config_values.end()) { lua_settop(s, 2); return 1; }
            const auto& v = it->second;
            if (v[0] == 's') { lua_pushlstring(s, v.data()+1, v.size()-1); return 1; }
            if (v == "b0" || v == "b1") { lua_pushboolean(s, v[1]=='1'); return 1; }
            if (v[0] == 'i') {
                lua_Integer n{}; auto r=std::from_chars(v.data()+1,v.data()+v.size(),n);
                if(r.ec==std::errc{} && r.ptr==v.data()+v.size()) {lua_pushinteger(s,n);return 1;}
            }
            if (v[0] == 'n') {
                double n{}; auto r=std::from_chars(v.data()+1,v.data()+v.size(),n);
                if(r.ec==std::errc{} && r.ptr==v.data()+v.size() && std::isfinite(n)) {lua_pushnumber(s,n);return 1;}
            }
            throw std::runtime_error("invalid stored value");
        } catch(const std::exception& e) {lua_pushstring(s,e.what());}
        return lua_error(s);
    }
    static int config_set(lua_State* s) {
        std::size_t len{}; const char* key=luaL_checklstring(s,1,&len);
        auto& i=self(s);
        try {
            std::string k(key,len), v;
            if (!script_storage::identifier(k)) throw std::runtime_error("invalid config key");
            i.ensure_config();
            switch(lua_type(s,2)) {
                case LUA_TNIL: i.config_values.erase(k); lua_pushboolean(s,true); return 1;
                case LUA_TBOOLEAN: v=lua_toboolean(s,2)?"b1":"b0"; break;
                case LUA_TSTRING: {std::size_t n{}; const char* p=lua_tolstring(s,2,&n); if(n>1024)throw std::runtime_error("config string too long");v="s";v.append(p,n);break;}
                case LUA_TNUMBER: {
                    char buf[128]; std::to_chars_result r;
                    if(lua_isinteger(s,2)) {v="i";r=std::to_chars(buf,buf+sizeof(buf),lua_tointeger(s,2));}
                    else {auto n=lua_tonumber(s,2);if(!std::isfinite(n))throw std::runtime_error("nonfinite config value");v="n";r=std::to_chars(buf,buf+sizeof(buf),n,std::chars_format::general,std::numeric_limits<double>::max_digits10);}
                    if(r.ec!=std::errc{})throw std::runtime_error("config number conversion failed");v.append(buf,r.ptr);break;
                }
                default: throw std::runtime_error("config supports scalar values only");
            }
            if(i.config_values.size()>=128&&!i.config_values.contains(k))throw std::runtime_error("config key limit reached");
            i.config_values[k]=v;lua_pushboolean(s,true);return 1;
        } catch(const std::exception& e) {lua_pushstring(s,e.what());}
        return lua_error(s);
    }
    static int config_save(lua_State* s) {
        auto& i=self(s);
        try {i.ensure_config();script_storage::save(script_storage::config_path(i.owner.directory_,i.name),i.config_values);lua_pushboolean(s,true);return 1;}
        catch(const std::exception& e){lua_pushnil(s);lua_pushstring(s,e.what());return 2;}
    }
    static int monotonic_ms(lua_State* s) {
        lua_pushinteger(s,std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now().time_since_epoch()).count());return 1;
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
        if (i.unloading)
            return luaL_error(s, "cannot spawn a task during unload");
        if (i.tasks.size() >= MaxTasks)
            return luaL_error(s, "task limit reached");
        lua_State* t = lua_newthread(s);
        int ref = luaL_ref(s, LUA_REGISTRYINDEX);
        lua_pushvalue(s, 1);
        lua_xmove(s, t, 1);
        const auto id = i.next_task_id++;
        i.tasks.push_back({t, ref, Clock::now(), id});
        lua_pushinteger(s, id);
        return 1;
    }
    static int cancel(lua_State* s) {
        auto& i = self(s);
        const auto id = luaL_checkinteger(s, 1);
        for (auto& task : i.tasks) {
            if (task.id == id && !task.cancelled) {
                task.cancelled = true;
                lua_pushboolean(s, true);
                return 1;
            }
        }
        lua_pushboolean(s, false);
        return 1;
    }
    std::size_t task_count() const {
        return std::count_if(tasks.begin(), tasks.end(), [](const Task& task) { return !task.cancelled; });
    }
    static int count_tasks(lua_State* s) {
        lua_pushinteger(s, static_cast<lua_Integer>(self(s).task_count()));
        return 1;
    }
    static int script_info(lua_State* s) {
        auto& i = self(s);
        lua_createtable(s, 0, 4);
        lua_pushstring(s, i.name.c_str()); lua_setfield(s, -2, "name");
        lua_pushliteral(s, "0.6.1"); lua_setfield(s, -2, "api_version");
        lua_pushinteger(s, static_cast<lua_Integer>(i.memory.used)); lua_setfield(s, -2, "memory_bytes");
        lua_pushinteger(s, static_cast<lua_Integer>(i.task_count())); lua_setfield(s, -2, "tasks");
        return 1;
    }
    static int on_event(lua_State* s) {
        auto& i = self(s);
        const char* name = luaL_checkstring(s, 1);
        if (!i.loading) return luaL_error(s, "events must be registered at load time");
        luaL_checktype(s, 2, LUA_TFUNCTION);
        for (int j = 0; j < EventCount; ++j) {
            if (std::strcmp(name, i.event_names[j]) != 0) continue;
            auto& ref = i.event_refs[j];
            if (ref != LUA_NOREF) luaL_unref(s, LUA_REGISTRYINDEX, ref);
            lua_pushvalue(s, 2);
            ref = luaL_ref(s, LUA_REGISTRYINDEX);
            return 0;
        }
        return luaL_error(s, "unknown event name");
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
            luaL_error(s, "UI calls are only valid inside g_imgui draw callbacks");
        if (++i.ui_calls > 128)
            luaL_error(s, "UI widget limit reached");
        return *i.port;
    }
    static int icon(lua_State* s) {
        std::size_t n = 0;
        const char* name = luaL_checklstring(s, 1, &n);
        const auto* entry = icons::find(std::string_view(name,n));
        if (entry) lua_pushstring(s, entry->glyph); else lua_pushnil(s);
        return 1;
    }
    static int icon_names(lua_State* s) {
        lua_createtable(s, static_cast<int>(icons::solid.size()), 0);
        lua_Integer index = 1;
        for (const auto& entry : icons::solid) {
            lua_pushlstring(s, entry.name.data(), entry.name.size());
            lua_rawseti(s, -2, index++);
        }
        return 1;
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
    static int menu_heading(lua_State* s) {
        const char* value = luaL_checkstring(s, 1);
        ui(s).heading(value);
        return 0;
    }
    static int separator(lua_State* s) { ui(s).separator(); return 0; }
    static int same_line(lua_State* s) { ui(s).same_line(); return 0; }
    static int input_text(lua_State* s) {
        const char* label = luaL_checkstring(s, 1);
        std::size_t size = 0;
        const char* value = luaL_checklstring(s, 2, &size);
        if (size > 1023 || std::memchr(value, 0, size)) return luaL_error(s, "text must contain at most 1023 bytes and no NUL");
        char buffer[1024]{};
        std::memcpy(buffer, value, size);
        ui(s).input_text(label, buffer, sizeof(buffer));
        buffer[sizeof(buffer) - 1] = 0;
        lua_pushstring(s, buffer);
        return 1;
    }
    static int input_int(lua_State* s) {
        const char* label = luaL_checkstring(s, 1);
        auto value = luaL_checkinteger(s, 2), lo = luaL_checkinteger(s, 3), hi = luaL_checkinteger(s, 4);
        if (lo > hi || lo < -1000000000LL || hi > 1000000000LL) return luaL_error(s, "invalid integer range");
        auto result = ui(s).input_int(label, static_cast<int>(std::clamp(value, lo, hi)), static_cast<int>(lo), static_cast<int>(hi));
        lua_pushinteger(s, std::clamp<lua_Integer>(result, lo, hi));
        return 1;
    }
    static int progress(lua_State* s) {
        const double fraction = luaL_checknumber(s, 1);
        const char* label = luaL_optstring(s, 2, "");
        if (!std::isfinite(fraction)) return luaL_error(s, "invalid progress value");
        ui(s).progress(static_cast<float>(std::clamp(fraction, 0., 1.)), label);
        return 0;
    }
    static int image(lua_State* s) {
        const char* path = luaL_checkstring(s, 1);
        float w = static_cast<float>(luaL_checknumber(s, 2)), h = static_cast<float>(luaL_checknumber(s, 3));
        if (!(w > 0 && h > 0 && w <= 1024 && h <= 1024))
            return luaL_error(s, "image size must be 1..1024");
        lua_pushboolean(s, ui(s).image(path, w, h));
        return 1;
    }
    static float number(lua_State* s, int arg, float lo=-32768.f, float hi=32768.f) {
        const double n=luaL_checknumber(s,arg);
        if(!std::isfinite(n)||n<lo||n>hi) luaL_error(s,"number outside allowed range");
        return static_cast<float>(n);
    }
    static float optional_number(lua_State* s,int arg,float fallback,float lo,float hi) {
        return lua_isnoneornil(s,arg)?fallback:number(s,arg,lo,hi);
    }
    static const char* bounded_text(lua_State* s,int arg,std::size_t max=1024) {
        std::size_t n{}; const char* t=luaL_checklstring(s,arg,&n);
        if(n>max||std::memchr(t,0,n)) luaL_error(s,"invalid text length or NUL");
        return t;
    }
    static DrawColor color(lua_State* s,int start) {
        DrawColor c; unsigned char* channels[]={&c.r,&c.g,&c.b,&c.a};
        for(int i=0;i<4;++i) {
            auto v=(i==3&&lua_isnoneornil(s,start+i))?255:luaL_checkinteger(s,start+i);
            if(v<0||v>255) luaL_error(s,"colour channels must be 0..255");
            *channels[i]=static_cast<unsigned char>(v);
        }
        return c;
    }
    static int on_window(lua_State* s) {
        auto& i=self(s); const char* title=bounded_text(s,1,96);
        if(!i.loading) return luaL_error(s,"callbacks must be registered at load time");
        if(!*title||std::strstr(title,"##")) return luaL_error(s,"invalid window title");
        luaL_checktype(s,2,LUA_TFUNCTION);
        auto w=optional_number(s,3,400,100,1200), h=optional_number(s,4,300,80,740);
        i.window_title=title; i.window_width=w; i.window_height=h;
        lua_pushvalue(s,2);
        if(i.window_ref!=LUA_NOREF) luaL_unref(s,LUA_REGISTRYINDEX,i.window_ref);
        i.window_ref=luaL_ref(s,LUA_REGISTRYINDEX); return 0;
    }
    static int window_visible_set(lua_State* s) { self(s).window_visible=lua_toboolean(s,1)!=0; return 0; }
    static int window_visible_get(lua_State* s) { lua_pushboolean(s,self(s).window_visible); return 1; }
    static int spacing(lua_State* s) { ui(s).spacing(); return 0; }
    static int dummy(lua_State* s) { auto w=number(s,1,0,2048),h=number(s,2,0,2048); ui(s).dummy(w,h); return 0; }
    static int text_colored(lua_State* s) { auto t=bounded_text(s,1); auto c=color(s,2); ui(s).text_colored(t,c); return 0; }
    static int item_width(lua_State* s) { auto w=number(s,1,-2048,2048); ui(s).item_width(w); return 0; }
    static int slider_int(lua_State* s) {
        auto t=bounded_text(s,1); auto v=luaL_checkinteger(s,2),lo=luaL_checkinteger(s,3),hi=luaL_checkinteger(s,4);
        if(lo>=hi||lo< -1000000000LL||hi>1000000000LL) return luaL_error(s,"invalid integer range");
        lua_pushinteger(s,std::clamp<lua_Integer>(ui(s).slider_int(t,static_cast<int>(std::clamp(v,lo,hi)),static_cast<int>(lo),static_cast<int>(hi)),lo,hi)); return 1;
    }
    static int selectable(lua_State* s) { auto t=bounded_text(s,1); bool selected=lua_toboolean(s,2)!=0; lua_pushboolean(s,ui(s).selectable(t,selected));return 1; }
    static int combo(lua_State* s) {
        auto t=bounded_text(s,1); auto selected=luaL_checkinteger(s,2); luaL_checktype(s,3,LUA_TTABLE);
        auto n=lua_rawlen(s,3); if(n<1||n>64||selected<1||selected>static_cast<lua_Integer>(n)) return luaL_error(s,"invalid combo index or size");
        const char* values[64]{};
        for(std::size_t j=0;j<n;++j) {lua_rawgeti(s,3,static_cast<lua_Integer>(j+1)); if(lua_type(s,-1)!=LUA_TSTRING) return luaL_error(s,"combo entries must be strings"); values[j]=bounded_text(s,-1,256); lua_pop(s,1);}
        auto result=ui(s).combo(t,static_cast<int>(selected-1),values,static_cast<int>(n));lua_pushinteger(s,std::clamp(result,0,static_cast<int>(n)-1)+1);return 1;
    }
    static int color_edit3(lua_State* s) {
        auto t=bounded_text(s,1); float values[3]={number(s,2,0,1),number(s,3,0,1),number(s,4,0,1)};
        ui(s).color_edit3(t,values); for(float v:values)lua_pushnumber(s,std::clamp(v,0.f,1.f));return 3;
    }

    static int child(lua_State* s) {
        auto& i=self(s); auto label=bounded_text(s,1,128); auto w=number(s,2,0,2048), h=number(s,3,0,2048);
        luaL_checktype(s,4,LUA_TFUNCTION); auto& p=ui(s);
        if(i.scope_depth>=8||!lua_checkstack(s,1)) return luaL_error(s,"container nesting limit reached");
        bool visible=p.begin_child(label,w,h); int status=LUA_OK;
        if(visible) { i.table_scope_stack[i.scope_depth++]=false; lua_pushvalue(s,4); status=lua_pcall(s,0,0,0); --i.scope_depth; }
        p.end_child(); if(status!=LUA_OK) return lua_error(s); lua_pushboolean(s,visible); return 1;
    }
    static int table_scope(lua_State* s) {
        auto& i=self(s); auto label=bounded_text(s,1,128); auto cols=luaL_checkinteger(s,2);
        luaL_checktype(s,3,LUA_TFUNCTION); auto& p=ui(s);
        if(cols<1||cols>8||i.scope_depth>=8||!lua_checkstack(s,1)) return luaL_error(s,"invalid table size or nesting");
        bool visible=p.begin_table(label,static_cast<int>(cols)); int status=LUA_OK;
        if(visible) { i.table_scope_stack[i.scope_depth++]=true; lua_pushvalue(s,3); status=lua_pcall(s,0,0,0); --i.scope_depth; p.end_table(); }
        if(status!=LUA_OK) return lua_error(s); lua_pushboolean(s,visible); return 1;
    }
    static int table_next(lua_State* s) {
        auto& i=self(s); if(!i.scope_depth||!i.table_scope_stack[i.scope_depth-1]) return luaL_error(s,"table_next_column requires a table callback");
        lua_pushboolean(s,ui(s).table_next_column()); return 1;
    }
    static int on_hud(lua_State* s) { return register_cb(s,self(s).hud_ref); }
    static DrawPort& hud(lua_State* s) {
        auto& i=self(s); if(!i.draw_port) luaL_error(s,"g_draw calls require g_draw.on_draw");
        if(++i.hud_calls>128) luaL_error(s,"HUD draw limit reached"); return *i.draw_port;
    }
    template<bool Filled> static int draw_rect(lua_State* s) {
        auto x=number(s,1),y=number(s,2),w=number(s,3,0,8192),h=number(s,4,0,8192); auto c=color(s,5);
        auto rounding=optional_number(s,9,0,0,256),thick=optional_number(s,10,1,0.5f,32);
        hud(s).rect(x,y,w,h,c,rounding,thick,Filled); return 0;
    }
    static int draw_gradient(lua_State* s) {
        auto x=number(s,1),y=number(s,2),w=number(s,3,0,8192),h=number(s,4,0,8192);

        auto tl=color(s,5),tr=color(s,9),br=color(s,13),bl=color(s,17);
        hud(s).gradient(x,y,w,h,tl,tr,br,bl);return 0;
    }
    static int draw_line(lua_State* s) {
        auto x=number(s,1),y=number(s,2),x2=number(s,3),y2=number(s,4); auto c=color(s,5);
        auto thick=optional_number(s,9,1,0.5f,32); hud(s).line(x,y,x2,y2,c,thick); return 0;
    }
    template<bool Filled> static int draw_circle(lua_State* s) {
        auto x=number(s,1),y=number(s,2),r=number(s,3,0,4096); auto c=color(s,4);
        auto thick=optional_number(s,8,1,0.5f,32); hud(s).circle(x,y,r,c,thick,Filled); return 0;
    }
    template<bool Filled> static int draw_triangle(lua_State* s) {
        auto x=number(s,1),y=number(s,2),x2=number(s,3),y2=number(s,4),x3=number(s,5),y3=number(s,6); auto c=color(s,7);
        auto thick=optional_number(s,11,1,0.5f,32); hud(s).triangle(x,y,x2,y2,x3,y3,c,thick,Filled); return 0;
    }
    static int draw_text(lua_State* s) {
        auto x=number(s,1),y=number(s,2); auto t=bounded_text(s,3); auto c=color(s,4); auto size=optional_number(s,8,16,6,128);
        hud(s).text(x,y,t,c,size); return 0;
    }
    static int draw_image(lua_State* s) {
        auto path=bounded_text(s,1); auto x=number(s,2),y=number(s,3),w=number(s,4,1,1024),h=number(s,5,1,1024);
        auto c=lua_isnoneornil(s,6)?DrawColor{255,255,255,255}:color(s,6);
        lua_pushboolean(s,hud(s).image(path,x,y,w,h,c)); return 1;
    }
    static int screen_size(lua_State* s) { auto [w,h]=hud(s).screen_size(); lua_pushnumber(s,w);lua_pushnumber(s,h);return 2; }
    static int text_size(lua_State* s) { auto t=bounded_text(s,1); auto size=optional_number(s,2,16,6,128); auto [w,h]=hud(s).text_size(t,size);lua_pushnumber(s,w);lua_pushnumber(s,h);return 2; }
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
        lua_createtable(l, 0, 24);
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
        if (v.vi_model_key) {
            char model_key[19]{};
            std::snprintf(model_key, sizeof(model_key), "0x%016llX", static_cast<unsigned long long>(v.vi_model_key));
            lua_pushstring(l, model_key);
            lua_setfield(l, -2, "model_key");
        }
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
        if (v.wanted_score_available)
            integer("wanted_score", v.wanted_score);
        lua_pushboolean(l, v.police_reports_available);
        lua_setfield(l, -2, "police_reports_available");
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
        lua_pushboolean(l, v.auto_heal);
        lua_setfield(l, -2, "auto_heal");
        lua_pushboolean(l, v.undo_teleport); lua_setfield(l,-2,"undo_teleport");
        lua_pushboolean(l,v.teleport_exact_available); lua_setfield(l,-2,"teleport_exact_available");
        lua_pushboolean(l,v.teleport_ground_available); lua_setfield(l,-2,"teleport_ground_available");
        lua_pushboolean(l,v.teleport_waypoint_available); lua_setfield(l,-2,"teleport_waypoint_available");
        lua_pushboolean(l,v.teleport_busy); lua_setfield(l,-2,"teleport_busy");
        lua_pushboolean(l,v.teleport_vehicle_available); lua_setfield(l,-2,"teleport_vehicle_available");
        lua_pushboolean(l,v.teleport_vehicle_ground_available); lua_setfield(l,-2,"teleport_vehicle_ground_available");
        if(v.armour>=0)integer("armour",v.armour);
        if(v.max_armour>=0)integer("max_armour",v.max_armour);
        if(v.stamina_percent>=0)number("stamina_percent",v.stamina_percent);
        if(v.story_cash_cents>=0)integer("story_cash_cents",v.story_cash_cents);
        if(v.story_cash_dollars>=0)integer("story_cash_dollars",v.story_cash_dollars);
        if(v.ped_camera>=0)integer("ped_camera",v.ped_camera);
        if(v.vehicle_camera>=0)integer("vehicle_camera",v.vehicle_camera);
        if(v.eye_colour>=0)integer("eye_colour",v.eye_colour);
        if(v.current_weapon)integer("current_weapon",v.current_weapon);
        if(v.current_ammo>=0)integer("current_ammo",v.current_ammo);
        if(v.hair_tint_count>0)integer("hair_tint_count",v.hair_tint_count);
        auto ranks=[&](const char* name,const std::array<int,3>& values){
            if(std::all_of(values.begin(),values.end(),[](int n){return n<0;}))return;
            lua_createtable(l,3,0);
            for(int j=0;j<3;++j){lua_pushinteger(l,values[j]);lua_rawseti(l,-2,j+1);}lua_setfield(l,-2,name);
        };
        ranks("attribute_cores",v.attribute_cores);ranks("base_attribute_ranks",v.base_attribute_ranks);ranks("max_attribute_ranks",v.max_attribute_ranks);
        lua_pushboolean(l,v.player_stream_busy);lua_setfield(l,-2,"player_stream_busy");
        lua_pushstring(l,v.player_stream_status);lua_setfield(l,-2,"player_stream_status");
        integer("weapon_catalog_count", v.weapon_catalog_count);
        integer("weapon_queue_remaining", v.weapon_queue_remaining);
        integer("weapon_granted", static_cast<lua_Integer>(v.weapon_granted));
        integer("weapon_skipped", static_cast<lua_Integer>(v.weapon_skipped));
        integer("weapon_failed", static_cast<lua_Integer>(v.weapon_failed));
        lua_pushboolean(l, v.weapon_catalog_ready);
        lua_setfield(l, -2, "weapon_catalog_ready");
        lua_pushstring(l, v.weapon_status ? v.weapon_status : "unavailable");
        lua_setfield(l, -2, "weapon_status");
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
    static int world_number(lua_State* l, ActionKind kind, double lo, double hi, bool whole = false) {
        const double n = luaL_checknumber(l, 1);
        if (!std::isfinite(n) || n < lo || n > hi || (whole && std::floor(n) != n)) {
            lua_pushboolean(l, 0); return 1;
        }
        return submit(l, {kind, false, static_cast<float>(n)});
    }

    static int refused(lua_State* l){lua_pushboolean(l,0);return 1;}
    static int submit_player_extension(lua_State* l,const PlayerAction& a){
        auto* g=self(l).owner.game_;
        lua_pushboolean(l,g&&script_player::supported(g->identity().target,g->snapshot(),a)&&g->request_player_action(a));return 1;
    }
    template<ActionKind K> static int extension_empty(lua_State* l){return submit_player_extension(l,{K});}
    template<ActionKind K,int Min,int Max> static int extension_int(lua_State* l){
        const auto v=luaL_checkinteger(l,1);if(v<Min||v>Max)return refused(l);
        return submit_player_extension(l,{K,false,float(v)});
    }
    template<ActionKind K> static int extension_movement(lua_State* l){
        const auto v=luaL_checknumber(l,1);if(!std::isfinite(v)||v<1||v>1.49)return refused(l);
        return submit_player_extension(l,{K,false,float(v)});
    }
    static int extension_model(lua_State* l){
        auto hash=luaL_checkinteger(l,1);if(hash<=0||static_cast<uint64_t>(hash)>0xffffffffULL)return refused(l);
        PlayerAction a{ActionKind::ChangeModel};a.target_hash=static_cast<uint32_t>(hash);return submit_player_extension(l,a);
    }
    static int extension_clothing(lua_State* l){
        auto slot=luaL_checkinteger(l,1),draw=luaL_checkinteger(l,2),tex=luaL_checkinteger(l,3);
        if(slot<0||slot>11||draw<0||draw>4095||tex<0||tex>4095)return refused(l);
        return submit_player_extension(l,{ActionKind::SetClothingComponent,false,float(slot),float(draw),float(tex)});
    }
    static int extension_clothing_read(lua_State* l){
        auto i=luaL_checkinteger(l,1);auto s=game_state(l);
        if(i<0||i>11||!s.player_valid||!s.clothing_write||s.clothing[size_t(i)].count<=0){lua_pushnil(l);return 1;}
        auto c=s.clothing[size_t(i)];lua_createtable(l,0,4);
        lua_pushinteger(l,c.drawable);lua_setfield(l,-2,"drawable");lua_pushinteger(l,c.texture);lua_setfield(l,-2,"texture");
        lua_pushinteger(l,c.palette);lua_setfield(l,-2,"palette");lua_pushinteger(l,c.count);lua_setfield(l,-2,"count");return 1;
    }
    static int extension_outfit_read(lua_State* l){
        auto s=game_state(l);if(!s.player_valid||!s.outfit_available||s.captured_outfit.model!=s.model){lua_pushnil(l);return 1;}
        auto record=script_player::encode_outfit(s.captured_outfit);
        if(record.empty())lua_pushnil(l);else lua_pushlstring(l,record.data(),record.size());return 1;
    }
    static int extension_outfit_apply(lua_State* l){
        size_t len=0;auto* data=luaL_checklstring(l,1,&len);auto outfit=script_player::decode_outfit({data,len});
        if(!outfit)return refused(l);PlayerAction a{ActionKind::ApplyOutfit};a.outfit=*outfit;
        if(!lua_isnoneornil(l,2)){if(!lua_isboolean(l,2))return refused(l);a.outfit.include_hair=lua_toboolean(l,2)!=0;}
        return submit_player_extension(l,a);
    }
    static int extension_hair(lua_State* l){
        auto primary=luaL_checkinteger(l,1),highlight=luaL_checkinteger(l,2);
        if(primary<0||primary>255||highlight<0||highlight>255)return refused(l);
        return submit_player_extension(l,{ActionKind::SetHairTint,false,float(primary),float(highlight)});
    }
    static int extension_overlay(lua_State* l){
        auto slot=luaL_checkinteger(l,1),index=luaL_checkinteger(l,2);auto opacity=luaL_checknumber(l,3);
        if(slot<0||slot>12||index<0||index>255||!std::isfinite(opacity)||opacity<0||opacity>1)return refused(l);
        return submit_player_extension(l,{ActionKind::SetHeadOverlay,false,float(slot),float(index),float(opacity)});
    }
    static int extension_heritage(lua_State* l){
        PlayerAction a{ActionKind::SetHeritage};int* ids[]={&a.heritage.shape_first,&a.heritage.shape_second,&a.heritage.skin_first,&a.heritage.skin_second};
        for(int i=0;i<4;++i){auto v=luaL_checkinteger(l,i+1);if(v<0||v>45)return refused(l);*ids[i]=int(v);}
        auto shape=luaL_checknumber(l,5),skin=luaL_checknumber(l,6);if(!std::isfinite(shape)||!std::isfinite(skin)||shape<0||shape>1||skin<0||skin>1)return refused(l);
        a.heritage.shape_mix=float(shape);a.heritage.skin_mix=float(skin);return submit_player_extension(l,a);
    }
    static int extension_overlay_tint(lua_State* l){
        auto slot=luaL_checkinteger(l,1),primary=luaL_checkinteger(l,2),secondary=luaL_optinteger(l,3,primary);
        if(slot<0||slot>12||primary<0||primary>255||secondary<0||secondary>255)return refused(l);
        return submit_player_extension(l,{ActionKind::SetOverlayTint,false,float(slot),float(primary),float(secondary)});
    }
    static int extension_tattoo_catalog(lua_State* l){
        auto* g=self(l).owner.game_;lua_newtable(l);if(!g||!is_gta_v(g->identity().target))return 1;
        auto s=game_state(l);if(!s.player_valid)return 1;
        int j=1;for(unsigned i=0;i<v_player::tattoos.size();++i){const auto& t=v_player::tattoos[i];auto overlay=v_player::tattoo_overlay(t,s.model);if(overlay.empty())continue;
            lua_createtable(l,0,5);auto str=[&](const char* key,std::string_view v){lua_pushlstring(l,v.data(),v.size());lua_setfield(l,-2,key);};
            lua_pushinteger(l,i+1);lua_setfield(l,-2,"id");str("name",t.name);str("collection",t.collection);str("overlay",overlay);lua_pushinteger(l,t.zone);lua_setfield(l,-2,"zone");lua_rawseti(l,-2,j++);
        }return 1;
    }
    static int extension_tattoo(lua_State* l){auto i=luaL_checkinteger(l,1);if(i<1||i>static_cast<lua_Integer>(v_player::tattoos.size()))return refused(l);return submit_player_extension(l,{ActionKind::ApplyTattoo,false,float(i-1)});}
    static int extension_clear_tattoos(lua_State* l){if(!lua_isboolean(l,1)||!lua_toboolean(l,1))return refused(l);return submit_player_extension(l,{ActionKind::ClearTattoos});}
    static int extension_face(lua_State* l){
        auto slot=luaL_checkinteger(l,1);auto amount=luaL_checknumber(l,2);
        if(slot<0||slot>19||!std::isfinite(amount)||amount< -1||amount>1)return refused(l);
        return submit_player_extension(l,{ActionKind::SetFaceFeature,false,float(slot),float(amount)});
    }
    template<bool Cents> static int extension_cash(lua_State* l){
        auto amount=luaL_checkinteger(l,1);auto* g=self(l).owner.game_;
        if(!g||amount<0||amount>2000000000LL||(Cents?g->identity().target!=GameTarget::Rdr2:!is_gta_v(g->identity().target)))return refused(l);
        PlayerAction a{ActionKind::SetStoryCash};a.amount=int(amount);return submit_player_extension(l,a);
    }
    static int extension_rank(lua_State* l){
        auto slot=luaL_checkinteger(l,1),rank=luaL_checkinteger(l,2);
        if(slot<0||slot>2||rank<1||rank>std::numeric_limits<int>::max())return refused(l);
        PlayerAction a{ActionKind::SetAttributeRank,false,float(slot)};a.amount=int(rank);return submit_player_extension(l,a);
    }
    static int extension_ammo(lua_State* l){
        auto hash=luaL_checkinteger(l,1),amount=luaL_checkinteger(l,2);
        if(hash<=0||static_cast<uint64_t>(hash)>0xffffffffULL||amount<0||amount>9999)return refused(l);
        PlayerAction a{ActionKind::SetCurrentAmmo,false,float(amount)};a.target_hash=uint32_t(hash);return submit_player_extension(l,a);
    }
    static int extension_activity_list(lua_State* l){
        using namespace v_player::activities;
        auto* g=self(l).owner.game_;if(!g||!is_gta_v(g->identity().target)){lua_createtable(l,0,0);return 1;}
        lua_createtable(l,int(activities.size()),0);
        for(size_t j=0;j<activities.size();++j){const auto& a=activities[j];lua_createtable(l,0,8);
            auto str=[&](const char* field,std::string_view text){lua_pushlstring(l,text.data()?text.data():"",text.size());lua_setfield(l,-2,field);};
            lua_pushinteger(l,j+1);lua_setfield(l,-2,"id");str("name",a.name);str("identifier",a.identifier);str("clip",a.clip);str("category",a.category);
            str("kind",a.kind==ActivityKind::Clip?"clip":a.kind==ActivityKind::Walk?"walk":"scenario");
            lua_pushinteger(l,a.duration_ms);lua_setfield(l,-2,"duration_ms");lua_pushinteger(l,a.flags);lua_setfield(l,-2,"flags");
            if(a.kind==ActivityKind::Scenario){lua_pushinteger(l,v_player::scenario_hash(a.identifier));lua_setfield(l,-2,"hash");}
            lua_rawseti(l,-2,j+1);
        }return 1;
    }
    static int extension_clip(lua_State* l){
        const auto index=luaL_checkinteger(l,1);if(index<1||index>lua_Integer(v_player::activities::activities.size()))return refused(l);
        PlayerAction a{ActionKind::PlayClip,false,float(index-1)};
        if(!lua_isnoneornil(l,2)){
            auto ms=luaL_checkinteger(l,2);auto rate=luaL_optnumber(l,3,1);bool loop=true;
            if(!lua_isnoneornil(l,4)){if(!lua_isboolean(l,4))return refused(l);loop=lua_toboolean(l,4)!=0;}
            if(ms!= -1&&(ms<100||ms>600000))return refused(l);
            if(!std::isfinite(rate)||rate<.1||rate>1)return refused(l);
            a.playback={true,int(ms),float(rate),loop};
        }else if(!lua_isnoneornil(l,3)||!lua_isnoneornil(l,4))return refused(l);
        return submit_player_extension(l,a);
    }
    static int extension_walk(lua_State* l){
        auto index=luaL_checkinteger(l,1);if(index<1||index>lua_Integer(v_player::activities::activities.size()))return refused(l);
        return submit_player_extension(l,{ActionKind::ApplyWalkingStyle,false,float(index-1)});
    }
    static int game_set_clock(lua_State* l) {
        const auto h = luaL_checkinteger(l, 1), m = luaL_checkinteger(l, 2);
        if (h < 0 || h > 23 || m < 0 || m > 59) { lua_pushboolean(l, 0); return 1; }
        return submit(l, {ActionKind::SetClock, false, float(h), float(m)});
    }
    static int game_pause_clock(lua_State* l) { return submit(l, {ActionKind::PauseClock, checked_bool(l)}); }
    static int game_set_weather(lua_State* l) { return world_number(l, ActionKind::SetWeather, 0, 10, true); }
    static int game_reset_weather(lua_State* l) { return submit(l, {ActionKind::ResetWeather}); }
    static int game_set_rain(lua_State* l) { return world_number(l, ActionKind::SetRain, 0, 1); }
    static int game_time_scale(lua_State* l) { return world_number(l, ActionKind::TimeScale, .1, 1); }
    static int game_restore_vitals(lua_State* l) { return submit(l, {ActionKind::RestoreVitals}); }
    static int game_freeze_player(lua_State* l) { return submit(l, {ActionKind::FreezePlayer, checked_bool(l)}); }
    static int game_clock(lua_State* l) {
        auto v = game_state(l);
        if (!v.player_valid || !v.clock_valid) { lua_pushnil(l); return 1; }
        lua_createtable(l, 0, 2);
        lua_pushinteger(l, v.clock_hour); lua_setfield(l, -2, "hour");
        lua_pushinteger(l, v.clock_minute); lua_setfield(l, -2, "minute");
        return 1;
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
    static int game_scan_weapons(lua_State* l) {
        auto* g = self(l).owner.game_;
        lua_pushboolean(l, g && g->request_weapon_catalog_scan());
        return 1;
    }
    static int game_give_weapon(lua_State* l) {
        const auto n = luaL_checkinteger(l, 1);
        if (n <= 0 || static_cast<unsigned long long>(n) > 0xFFFFFFFFull) {
            lua_pushboolean(l, 0);
            return 1;
        }
        auto* g = self(l).owner.game_;
        lua_pushboolean(l, g && g->request_weapon_grant(static_cast<std::uint32_t>(n)));
        return 1;
    }
    static int game_all_weapons(lua_State* l) {
        auto* g = self(l).owner.game_;
        lua_pushboolean(l, g && g->request_weapon_grant_all());
        return 1;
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
    static int game_undo_teleport(lua_State* l) { return submit(l,{ActionKind::UndoTeleport}); }
    static int game_hold_weather(lua_State* l) {
        const bool on = checked_bool(l);
        const auto index = on ? luaL_checkinteger(l,2) : 0;
        if (index < 0 || index >= 11) { lua_pushboolean(l,0); return 1; }
        return submit(l,{ActionKind::HoldWeather,on,static_cast<float>(index)});
    }
    static int game_hold_speed(lua_State* l) {
        const bool on = checked_bool(l);
        const auto scale = on ? luaL_checknumber(l,2) : 1.0;
        if (!std::isfinite(scale) || scale < .1 || scale > 1.0) { lua_pushboolean(l,0); return 1; }
        return submit(l,{ActionKind::HoldSpeed,on,static_cast<float>(scale)});
    }
    static int game_clean_player(lua_State* l) { return submit(l, {ActionKind::CleanPlayer}); }
    static int game_auto_heal(lua_State* l) { return submit(l, {ActionKind::AutoHeal, checked_bool(l)}); }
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
    static int game_teleport_ground(lua_State* l) {
        double x=luaL_checknumber(l,1), y=luaL_checknumber(l,2), z=luaL_optnumber(l,3,0.0);
        if(!std::isfinite(x)||!std::isfinite(y)||!std::isfinite(z)||std::abs(x)>20000||std::abs(y)>20000||std::abs(z)>3000){lua_pushboolean(l,0);return 1;}
        return submit(l,{ActionKind::TeleportGround,false,static_cast<float>(x),static_cast<float>(y),static_cast<float>(z)});
    }
    static int game_teleport_waypoint(lua_State* l) {return submit(l,{ActionKind::TeleportWaypoint});}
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
        lua_pushboolean(l, v.vehicle_ownership_available);
        lua_setfield(l, -2, "ownership_available");
        lua_pushboolean(l, v.vehicle_lock_available);
        lua_setfield(l, -2, "lock_available");
        lua_pushboolean(l, v.vehicle_flip_available);
        lua_setfield(l, -2, "flip_available");
        lua_pushboolean(l, v.vehicle_tyres_available);
        lua_setfield(l, -2, "tyres_available");
        lua_pushboolean(l, v.vehicle_cruise_available);
        lua_setfield(l, -2, "cruise_available");
        lua_pushboolean(l, v.vehicle_cruise_active);
        lua_setfield(l, -2, "cruise_active");
        lua_pushboolean(l, v.vehicle_neon_channels_available);
        lua_setfield(l, -2, "neon_channels_available");
        lua_pushboolean(l, v.vehicle_neon_colour_available);
        lua_setfield(l, -2, "neon_colour_available");
        lua_pushboolean(l, v.vehicle_presets_available);
        lua_setfield(l, -2, "presets_available");
        lua_pushboolean(l, v.vehicle_physics_available);
        lua_setfield(l, -2, "physics_available");
        lua_pushboolean(l, v.auto_protection);
        lua_setfield(l, -2, "auto_protection");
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
    template<VehicleKind Kind> static int spawn_local_model(lua_State* l) {
        size_t len=0;const auto* key=luaL_checklstring(l,1,&len);
        auto* g=self(l).owner.game_;VehicleAction a{Kind};
        if(len==0||len>64||!g||!is_gta_v(g->identity().target)){lua_pushboolean(l,0);return 1;}
        std::string_view text(key,len);
        if(text.starts_with("0x")||text.starts_with("0X")){
            uint32_t value=0;auto result=std::from_chars(text.data()+2,text.data()+text.size(),value,16);
            if(result.ec!=std::errc{}||result.ptr!=text.data()+text.size()){lua_pushboolean(l,0);return 1;}a.model=value;
        }else{
            for(unsigned char c:text)if(!((c>='a'&&c<='z')||(c>='A'&&c<='Z')||(c>='0'&&c<='9')||c=='_')){lua_pushboolean(l,0);return 1;}
            a.model=v_vehicle::model_hash(text);
        }
        if constexpr(Kind==VehicleKind::SpawnObject){
            if(!lua_isnoneornil(l,2)){a.placement=SpawnPlacement::SceneObject;for(int i=0;i<3;++i){const auto v=luaL_checknumber(l,2+i);if(!std::isfinite(v)||std::abs(v)>20000){lua_pushboolean(l,0);return 1;}a.position[i]=float(v);}}
        }
        lua_pushboolean(l,v_vehicle::spawn_valid(a,g->snapshot())&&g->request_vehicle_action(a));return 1;
    }
    static int scenario_play(lua_State* l){
        const auto hash=luaL_checkinteger(l,1);auto* g=self(l).owner.game_;
        lua_pushboolean(l,g&&hash>0&&static_cast<uint64_t>(hash)<=0xffffffffULL&&g->snapshot().scenario_playback_available&&g->request_animation_action({AnimationActionKind::PlayScenario,static_cast<uint32_t>(hash)}));return 1;
    }
    static int scenario_stop(lua_State* l){auto* g=self(l).owner.game_;lua_pushboolean(l,g&&g->snapshot().animation_stop_available&&g->request_animation_action({AnimationActionKind::Stop,0}));return 1;}
    static int game_vehicle_auto_protection(lua_State* l) { return vehicle_submit(l,{VehicleKind::AutoProtection,checked_bool(l)}); }
    static int game_vehicle_lock(lua_State* l) { return vehicle_submit(l, {VehicleKind::DoorLock, checked_bool(l)}); }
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
    static int game_vehicle_flip_upright(lua_State* l) {
        return vehicle_submit(l, {VehicleKind::FlipUpright});
    }
    static int game_vehicle_fix_tyres(lua_State* l) {
        return vehicle_submit(l, {VehicleKind::FixTyres});
    }
    static int game_vehicle_open_all_doors(lua_State* l) {
        return vehicle_submit(l, {VehicleKind::OpenAllDoors});
    }
    static int game_vehicle_speed_boost(lua_State* l) {
        return vehicle_submit(l, {VehicleKind::SpeedBoost});
    }
    static int game_vehicle_cruise(lua_State* l) {
        const bool enabled = checked_bool(l);
        double speed_kmh = 90.0;
        if (!lua_isnoneornil(l, 2))
            speed_kmh = luaL_checknumber(l, 2);
        if (!std::isfinite(speed_kmh) || speed_kmh < 30.0 || speed_kmh > 200.0) {
            lua_pushboolean(l, 0);
            return 1;
        }
        return vehicle_submit(l, {VehicleKind::Cruise, enabled, static_cast<float>(speed_kmh / 3.6)});
    }
    static int game_vehicle_neon_channels(lua_State* l) {
        std::uint64_t mask = 0;
        for (int i = 0; i < 4; ++i) {
            luaL_checktype(l, i + 1, LUA_TBOOLEAN);
            if (lua_toboolean(l, i + 1)) mask |= 1ull << i;
        }
        return vehicle_submit(l, {VehicleKind::NeonChannels, false, 0.f, mask});
    }
    static int game_vehicle_neon_colour(lua_State* l) {
        std::uint32_t channels[3]{};
        for (int i = 0; i < 3; ++i) {
            const double value = luaL_checknumber(l, i + 1);
            if (!std::isfinite(value) || value < 0.0 || value > 255.0) {
                lua_pushboolean(l, 0);
                return 1;
            }
            channels[i] = static_cast<std::uint32_t>(std::lround(value));
        }
        const auto rgb = (channels[0] << 16) | (channels[1] << 8) | channels[2];
        return vehicle_submit(l, {VehicleKind::NeonColour, false, 0.f, rgb});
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
    static int game_vehicle_auto_repair(lua_State* l) { return vehicle_submit(l, {VehicleKind::AutoRepair, checked_bool(l)}); }
    static int game_vehicle_max_performance(lua_State* l) { return vehicle_submit(l, {VehicleKind::MaxPerformance}); }
    static int game_vehicle_take_ownership(lua_State* l) {
        return vehicle_submit(l, {VehicleKind::MarkOwned});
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
    static GameIdentity game_identity(lua_State* s) noexcept {
        auto* g = self(s).owner.game_;
        return g ? g->identity() : GameIdentity{};
    }
    static int dictionary_count(lua_State* s) {
        lua_pushinteger(s, static_cast<lua_Integer>(native_dictionary::entries(game_identity(s).target).size())); return 1;
    }
    static int dictionary_source(lua_State* s) {
        lua_pushstring(s, native_dictionary::source(game_identity(s).target)); return 1;
    }
    static int dictionary_list(lua_State* s) { return native_dictionary::page(s, game_identity(s).target, false); }
    static int dictionary_search(lua_State* s) { return native_dictionary::page(s, game_identity(s).target, true); }
    static int dictionary_find(lua_State* s) { return native_dictionary::lookup(s, game_identity(s).target, false); }
    static int dictionary_get(lua_State* s) { return native_dictionary::lookup(s, game_identity(s).target, true); }
    static int dictionary_exists(lua_State* s) { return native_dictionary::lookup(s, game_identity(s).target, false, true); }
    static int dictionary_signature(lua_State* s) { return native_dictionary::signature(s, game_identity(s).target); }
    static int dictionary_namespaces(lua_State* s) { return native_dictionary::namespaces(s, game_identity(s).target); }
    static int dictionary_supported(lua_State* s) {

        native_dictionary::lookup(s, game_identity(s).target, false, true);
        if (!lua_toboolean(s, -1)) return 1;
        lua_pop(s, 1); lua_pushnil(s); lua_pushliteral(s, "runtime support not verified by dictionary"); return 2;
    }
    static int game_title_binding(lua_State* s) {
        lua_pushstring(s, game_title(game_identity(s).target)); return 1;
    }
    static int game_edition_binding(lua_State* s) {
        lua_pushstring(s, game_edition(game_identity(s).target)); return 1;
    }
    static int game_backend_binding(lua_State* s) {
        lua_pushstring(s, backend_name(game_identity(s).backend)); return 1;
    }
    static int game_build_binding(lua_State* s) {
        const auto build = game_identity(s).build;
        if (build) lua_pushstring(s, build); else lua_pushnil(s);
        return 1;
    }
    static int game_supports_binding(lua_State* s) {
        std::size_t length = 0;
        const char* key = luaL_checklstring(s, 1, &length);
        lua_pushboolean(s, supports(self(s).owner.game_, std::string_view(key, length)));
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
    static int capabilities(lua_State* s) {
        const auto v = game_state(s);
        lua_createtable(s, 0, 16);
        auto flag = [&](const char* key, bool value) { lua_pushboolean(s, value); lua_setfield(s, -2, key); };
        flag("player", v.player_valid); flag("writes", v.writes_enabled);
        flag("vehicle", v.vehicle_valid); flag("vehicle_controls", v.vehicle_controls);
        flag("spawn", v.spawn_available); flag("spawn_busy", v.spawn_busy);
        flag("clock", v.clock_valid); flag("ownership", v.vehicle_ownership_available);
        flag("vehicle_flip", v.vehicle_flip_available);
        flag("vehicle_tyres", v.vehicle_tyres_available);
        flag("vehicle_cruise", v.vehicle_cruise_available);
        flag("vehicle_cruise_active", v.vehicle_cruise_active);
        flag("armour",v.armour_write);flag("stamina",v.stamina_write);flag("cores",v.core_write);flag("wanted_level",v.wanted_write);
        flag("run_multiplier",v.run_multiplier_write);flag("swim_multiplier",v.swim_multiplier_write);
        flag("clothing",v.clothing_write);flag("outfit",v.outfit_available);flag("model_change",v.model_change_available);
        flag("animation_clip",v.clip_available);flag("walking_style",v.walk_available);flag("player_stream_busy",v.player_stream_busy);
        flag("hair_tint",v.hair_tint_available);flag("head_overlay",v.head_overlay_available);flag("face_feature",v.face_feature_available);flag("eye_colour",v.eye_colour_available);
        flag("heritage",v.heritage_available);flag("overlay_tint",v.overlay_tint_available);flag("tattoos",v.tattoo_available);flag("clear_tattoos",v.tattoo_clear_available);
        flag("story_cash",v.story_cash_write);flag("attribute_rank",v.attribute_rank_write);
        flag("ped_camera",v.ped_camera_write);flag("vehicle_camera",v.vehicle_camera_write);flag("current_ammo",v.current_ammo_write);
        lua_pushinteger(s, static_cast<lua_Integer>(v.sample_age_ms)); lua_setfield(s, -2, "sample_age_ms");
        return 1;
    }
    static int stats_status(lua_State* s) {
        auto* game = self(s).owner.game_;
        const auto v = game ? game->stats_snapshot() : StatsSnapshot{};
        lua_createtable(s, 0, 7);
        lua_pushboolean(s, v.available); lua_setfield(s, -2, "available");
        lua_pushboolean(s, v.busy); lua_setfield(s, -2, "busy");
        lua_pushboolean(s, v.valid); lua_setfield(s, -2, "valid");
        lua_pushstring(s, v.status); lua_setfield(s, -2, "status");
        if (v.valid) {
            lua_pushinteger(s, v.id.base); lua_setfield(s, -2, "base");
            lua_pushinteger(s, v.id.perm); lua_setfield(s, -2, "permission");
            lua_pushinteger(s, v.id.prefix); lua_setfield(s, -2, "prefix");
            switch (v.type) {
                case StatType::Integer: lua_pushinteger(s, v.value.integer); break;
                case StatType::Float: lua_pushnumber(s, v.value.decimal); break;
                case StatType::Boolean: lua_pushboolean(s, v.value.boolean); break;
            }
            lua_setfield(s, -2, "value");
        }
        return 1;
    }
    static int plugins_available(lua_State* s) {
        lua_pushboolean(s, self(s).owner.plugins_ != nullptr); return 1;
    }
    template<bool load> static int plugin_change(lua_State* s) {
        size_t n = 0;
        const char* name = luaL_checklstring(s, 1, &n);
        auto* host = self(s).owner.plugins_;
        if (!host || n == 0 || n > 64) {
            lua_pushnil(s); lua_pushliteral(s, "Plugin service unavailable or invalid plugin ID"); return 2;
        }
        try {
            std::string error;
            bool ok = load ? host->load({name, n}, error) : host->unload({name, n}, error);
            if (ok) { lua_pushboolean(s, true); return 1; }
            lua_pushnil(s); lua_pushlstring(s, error.data(), error.size()); return 2;
        } catch (const std::exception& e) { lua_pushnil(s); lua_pushstring(s, e.what()); return 2; }
    }
    static void push_plugin(lua_State* s, const PluginInfo& p) {
        lua_createtable(s, 0, 4);
        lua_pushlstring(s, p.name.data(), p.name.size()); lua_setfield(s, -2, "name");
        lua_pushlstring(s, p.version.data(), p.version.size()); lua_setfield(s, -2, "version");
        lua_pushlstring(s, p.description.data(), p.description.size()); lua_setfield(s, -2, "description");
        lua_pushboolean(s, p.loaded); lua_setfield(s, -2, "loaded");
    }
    static int plugins_list(lua_State* s) {
        auto* host = self(s).owner.plugins_;
        try {
            const auto items = host ? host->list() : std::vector<PluginInfo>{};
            lua_createtable(s, static_cast<int>(items.size()), 0);
            int i = 0;
            for (const auto& p : items) { push_plugin(s, p); lua_rawseti(s, -2, ++i); }
            return 1;
        } catch (const std::exception& e) { lua_pushnil(s); lua_pushstring(s, e.what()); return 2; }
    }
    template<int kind> static int plugin_lookup(lua_State* s) {
        size_t n = 0;
        const char* name = luaL_checklstring(s, 1, &n);
        auto* host = self(s).owner.plugins_;
        try {
            if (host && n <= 64) for (const auto& p : host->list()) {
                if (p.name != std::string_view(name, n)) continue;
                if constexpr (kind == 0) lua_pushboolean(s, p.loaded);
                if constexpr (kind == 1) { if (p.version.empty()) lua_pushnil(s); else lua_pushlstring(s, p.version.data(), p.version.size()); }
                if constexpr (kind == 2) push_plugin(s, p);
                return 1;
            }
            if constexpr (kind == 0) lua_pushboolean(s, false); else lua_pushnil(s);
            return 1;
        } catch (const std::exception& e) { lua_pushnil(s); lua_pushstring(s, e.what()); return 2; }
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
        i.table("g_plugins", {{"available", plugins_available}, {"load", plugin_change<true>},
            {"unload", plugin_change<false>}, {"is_loaded", plugin_lookup<0>},
            {"list", plugins_list}, {"get_version", plugin_lookup<1>}, {"get_info", plugin_lookup<2>}});
        i.table("game", {{"status", game_status}, {"capabilities", capabilities},
                         {"title", game_title_binding}, {"edition", game_edition_binding},
                         {"backend", game_backend_binding}, {"build", game_build_binding},
                         {"supports", game_supports_binding},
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
                         {"clock", game_clock}, {"set_clock", game_set_clock},
                         {"pause_clock", game_pause_clock}, {"set_weather", game_set_weather},
                         {"reset_weather", game_reset_weather}, {"set_rain", game_set_rain},
                         {"set_time_scale", game_time_scale}, {"restore_vitals", game_restore_vitals},
                         {"freeze_player", game_freeze_player},
                         {"set_infinite_ammo", game_infinite_ammo},
                         {"refill_ammo", game_refill_ammo},
                         {"scan_weapons", game_scan_weapons},
                         {"give_weapon", game_give_weapon},
                         {"give_all_weapons", game_all_weapons},
                         {"set_health_percent", game_health_percent},
                         {"set_god_mode", game_god},
                         {"set_visible", game_visible},
                         {"clear_wanted", game_clear_wanted},
                         {"set_never_wanted", game_never_wanted},
                         {"teleport", game_teleport}, {"teleport_ground",game_teleport_ground}, {"teleport_waypoint",game_teleport_waypoint},
                         {"action_status", game_action_status},
                         {"vehicle", game_vehicle},
                         {"spawn_vehicle", game_spawn_vehicle},
                         {"vehicle_repair", game_vehicle_repair},
                         {"vehicle_wash", game_vehicle_wash},
                         {"vehicle_dirt", game_vehicle_dirt},
                         {"vehicle_door", game_vehicle_door},
                         {"vehicle_restore_engine", game_vehicle_restore_engine},
                         {"vehicle_take_ownership", game_vehicle_take_ownership},
                         {"vehicle_auto_repair", game_vehicle_auto_repair},
                         {"vehicle_max_performance", game_vehicle_max_performance},
                         {"vehicle_engine", game_vehicle_engine},
                         {"vehicle_protection", game_vehicle_protection},
                         {"vehicle_gravity", game_vehicle_gravity},
                         {"vehicle_handbrake", game_vehicle_handbrake},
                         {"vehicle_ground", game_vehicle_ground},
                         {"vehicle_close_doors", game_vehicle_close_doors},
                         {"vehicle_flip_upright", game_vehicle_flip_upright},
                         {"vehicle_fix_tyres", game_vehicle_fix_tyres},
                         {"vehicle_open_all_doors", game_vehicle_open_all_doors},
                         {"vehicle_speed_boost", game_vehicle_speed_boost},
                         {"vehicle_cruise", game_vehicle_cruise},
                         {"vehicle_neon_channels", game_vehicle_neon_channels},
                         {"vehicle_neon_colour", game_vehicle_neon_colour},
                         {"vehicle_lights", game_vehicle_lights},
                         {"vehicle_speed", game_vehicle_speed},
                         {"vehicle_power", game_vehicle_power},
                         {"vehicle_top_speed", game_vehicle_top_speed},
                         {"vehicle_action_status", game_vehicle_status}});
        i.table("logger", {{"info", log_info}});
        i.table("config", {{"get", config_get}, {"set", config_set}, {"save", config_save}});
        i.table("util", {{"monotonic_ms", monotonic_ms}});
        lua_pushlightuserdata(s, &i);
        lua_pushcclosure(s, module_chunk, 1);
        lua_setglobal(s, "__aurora_module_chunk");
        i.table("notifications", {{"push", notify}});
        i.table("script", {{"spawn", spawn}, {"wait", wait}, {"cancel", cancel}, {"info", script_info}, {"on_unload", on_unload}});
        i.table("scheduler", {{"spawn", spawn}, {"wait", wait}, {"cancel", cancel}, {"count", count_tasks}});
        i.table("events", {{"on", on_event}});
        i.table("player", {{"get", game_player}, {"heal", game_heal}, {"clean", game_clean_player}, {"auto_heal", game_auto_heal}, {"undo_teleport", game_undo_teleport}, {"restore_vitals", game_restore_vitals},
            {"set_god_mode", game_god}, {"set_visible", game_visible}, {"clear_wanted", game_clear_wanted},
            {"set_never_wanted", game_never_wanted}, {"teleport", game_teleport}, {"teleport_ground",game_teleport_ground}, {"teleport_waypoint",game_teleport_waypoint}, {"set_heading", game_heading},
            {"set_health_percent", game_health_percent}, {"freeze", game_freeze_player},
            {"set_ragdoll_allowed", game_ragdoll}, {"set_seatbelt", game_seatbelt}, {"action_status", game_action_status},
            {"set_armour",extension_int<ActionKind::SetArmour,0,10000>},{"restore_stamina",extension_empty<ActionKind::RestoreStamina>},
            {"restore_health_core",extension_empty<ActionKind::RestoreHealthCore>},{"restore_stamina_core",extension_empty<ActionKind::RestoreStaminaCore>},{"restore_dead_eye_core",extension_empty<ActionKind::RestoreDeadEyeCore>},
            {"set_run_multiplier",extension_movement<ActionKind::SetRunMultiplier>},{"set_swim_multiplier",extension_movement<ActionKind::SetSwimMultiplier>},
            {"set_wanted_level",extension_int<ActionKind::SetWantedLevel,0,5>},{"change_model",extension_model},
            {"inspect_clothing",extension_int<ActionKind::InspectClothing,0,11>},{"clothing",extension_clothing_read},{"set_clothing_component",extension_clothing},
            {"capture_outfit",extension_empty<ActionKind::CaptureOutfit>},{"captured_outfit",extension_outfit_read},{"apply_outfit",extension_outfit_apply},
            {"set_hair_tint",extension_hair},{"set_head_overlay",extension_overlay},{"set_face_feature",extension_face},{"set_eye_colour",extension_int<ActionKind::SetEyeColour,0,31>},
            {"set_heritage",extension_heritage},{"set_overlay_tint",extension_overlay_tint},{"tattoo_catalog",extension_tattoo_catalog},{"apply_tattoo",extension_tattoo},{"clear_tattoos",extension_clear_tattoos},
            {"set_story_cash_dollars",extension_cash<false>},{"set_story_cash_cents",extension_cash<true>},{"set_attribute_rank",extension_rank},
            {"cancel_stream",extension_empty<ActionKind::CancelPlayerStream>}});
        i.table("weapons", {{"set_infinite_ammo", game_infinite_ammo}, {"refill_ammo", game_refill_ammo},
            {"scan", game_scan_weapons}, {"give", game_give_weapon}, {"give_all", game_all_weapons}, {"set_current_ammo",extension_ammo}});
        i.table("vehicle", {{"get", game_vehicle}, {"spawn", game_spawn_vehicle}, {"set_locked", game_vehicle_lock}, {"auto_protection", game_vehicle_auto_protection}, {"repair", game_vehicle_repair},
            {"wash", game_vehicle_wash}, {"set_dirt", game_vehicle_dirt}, {"set_door", game_vehicle_door},
            {"restore_engine", game_vehicle_restore_engine}, {"take_ownership", game_vehicle_take_ownership},
            {"auto_repair", game_vehicle_auto_repair}, {"max_performance", game_vehicle_max_performance},
            {"set_engine", game_vehicle_engine}, {"set_protection", game_vehicle_protection},
            {"set_gravity", game_vehicle_gravity}, {"set_handbrake", game_vehicle_handbrake},
            {"ground", game_vehicle_ground}, {"close_doors", game_vehicle_close_doors},
            {"flip_upright", game_vehicle_flip_upright}, {"fix_tyres", game_vehicle_fix_tyres},
            {"open_all_doors", game_vehicle_open_all_doors}, {"speed_boost", game_vehicle_speed_boost},
            {"cruise", game_vehicle_cruise}, {"set_neon_channels", game_vehicle_neon_channels},
            {"set_neon_colour", game_vehicle_neon_colour}, {"set_lights", game_vehicle_lights},
            {"set_speed", game_vehicle_speed}, {"set_power", game_vehicle_power}, {"set_top_speed", game_vehicle_top_speed},
            {"action_status", game_vehicle_status}});
        i.table("world", {{"clock", game_clock}, {"hold_weather", game_hold_weather}, {"hold_time_scale", game_hold_speed}, {"set_clock", game_set_clock}, {"pause_clock", game_pause_clock},
            {"set_weather", game_set_weather}, {"reset_weather", game_reset_weather}, {"set_rain", game_set_rain},
            {"set_time_scale", game_time_scale}});
        lua_getglobal(s,"world");lua_setglobal(s,"g_world");
        lua_getglobal(s,"vehicle");lua_setglobal(s,"g_vehicles");
        i.table("g_animations",{{"play_scenario",scenario_play},{"stop",scenario_stop},{"catalog",extension_activity_list},{"play_clip",extension_clip},{"stop_clip",extension_empty<ActionKind::StopClip>},{"apply_walking_style",extension_walk},{"reset_walking_style",extension_empty<ActionKind::ResetWalkingStyle>}});
        i.table("g_camera",{{"set_ped_mode",extension_int<ActionKind::SetPedCamera,0,4>},{"set_vehicle_mode",extension_int<ActionKind::SetVehicleCamera,0,4>}});
        lua_getglobal(s,"events");lua_setglobal(s,"g_events");
        i.table("g_spawner",{{"vehicle",game_spawn_vehicle},{"ped",spawn_local_model<VehicleKind::SpawnPed>},{"object",spawn_local_model<VehicleKind::SpawnObject>}});
        i.table("g_stats", {{"snapshot", stats_status}});
        lua_getglobal(s, "g_stats"); lua_setglobal(s, "stats");
        i.table("g_imgui", {{"notify", notify}, {"icon", icon}, {"icon_names", icon_names},
                       {"on_draw", on_draw},
                       {"text", text},
                       {"button", button},
                       {"checkbox", checkbox},
                       {"slider", slider},
                       {"image", image}, {"separator", separator}, {"same_line", same_line},
                       {"input_text", input_text}, {"input_int", input_int}, {"progress", progress},
                       {"on_window", on_window}, {"set_window_visible", window_visible_set}, {"is_window_visible", window_visible_get},
                       {"slider_float", slider}, {"slider_int", slider_int}, {"spacing", spacing}, {"dummy", dummy},
                       {"text_colored", text_colored}, {"set_next_item_width", item_width},
                       {"selectable",selectable}, {"combo",combo}, {"color_edit3",color_edit3},
                       {"child", child}, {"table", table_scope}, {"table_next_column", table_next}});
        i.table("g_draw", {{"on_draw",on_hud}, {"rect",draw_rect<false>}, {"rect_filled",draw_rect<true>},
                       {"rect_gradient",draw_gradient}, {"line",draw_line}, {"circle",draw_circle<false>}, {"circle_filled",draw_circle<true>},
                       {"triangle",draw_triangle<false>}, {"triangle_filled",draw_triangle<true>},
                       {"text",draw_text}, {"image",draw_image}, {"screen_size",screen_size}, {"text_size",text_size}});
        lua_getglobal(s, "g_imgui"); lua_setglobal(s, "ui");
        i.table("g_natives", {{"count", dictionary_count}, {"source", dictionary_source},
            {"list", dictionary_list}, {"search", dictionary_search}, {"find", dictionary_find},
            {"get", dictionary_get}, {"exists", dictionary_exists}, {"namespaces", dictionary_namespaces},
            {"signature", dictionary_signature}, {"is_supported", dictionary_supported}});

        constexpr auto helpers = R"lua(
            local chunk = __aurora_module_chunk
            __aurora_module_chunk = nil
            local cache, loading = {}, {}
            function require(name)
                assert(type(name) == 'string', 'expected module name')
                if cache[name] ~= nil then return cache[name] end
                assert(not loading[name], 'module cycle or previous module failure')
                loading[name] = true
                local result = chunk(name)()
                if result == nil then result = true end
                cache[name], loading[name] = result, nil
                return result
            end
            function util.clamp(value, low, high)
                assert(type(value)=='number' and type(low)=='number' and type(high)=='number' and low<=high, 'invalid range')
                return math.max(low, math.min(high, value))
            end
            function util.lerp(a,b,t) return a+(b-a)*t end
            function util.api_version() return '0.6.1' end
            function util.joaat(text)
                assert(type(text)=='string' and #text<=4096, 'expected string up to 4096 bytes')
                local hash = 0
                for j=1,#text do
                    local byte = string.byte(text,j)
                    if byte>=65 and byte<=90 then byte=byte+32 end
                    hash=(hash+byte)&0xffffffff
                    hash=(hash+(hash<<10))&0xffffffff
                    hash=hash~(hash>>6)
                end
                hash=(hash+(hash<<3))&0xffffffff
                hash=hash~(hash>>11)
                return (hash+(hash<<15))&0xffffffff
            end
            local spawn, wait = scheduler.spawn, scheduler.wait
            local function check(ms, fn)
                assert(type(ms) == 'number' and math.type(ms) == 'integer' and ms >= 0 and ms <= 3600000, 'invalid delay')
                assert(type(fn) == 'function', 'expected function')
            end
            function scheduler.after(ms, fn)
                check(ms, fn)
                return spawn(function() wait(ms); fn() end)
            end
            function scheduler.every(ms, fn)
                check(ms, fn)
                return spawn(function() while true do fn(); wait(ms) end end)
            end
        )lua";
        if (luaL_loadstring(s, helpers) != LUA_OK) return lua_error(s);
        lua_call(s, 0, 0);
        if (luaL_loadstring(s, native_views::bootstrap) != LUA_OK) return lua_error(s);
        lua_call(s, 0, 0);
        if (luaL_loadstring(s, script_reference::bootstrap) != LUA_OK) return lua_error(s);
        lua_call(s, 0, 0);
        lua_pushlightuserdata(s, &i);
        lua_pushcclosure(s, menu_heading, 1);
        lua_setglobal(s, "__aurora_menu_heading");
        if (luaL_loadstring(s, script_menu::bootstrap) != LUA_OK) return lua_error(s);
        lua_call(s, 0, 1);
        i.menu_ref = luaL_ref(s, LUA_REGISTRYINDEX);
        if (luaL_loadstring(s, script_utility::bootstrap) != LUA_OK) return lua_error(s);
        lua_call(s, 0, 0);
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
            } else if (ref == window_ref) {
                luaL_unref(L,LUA_REGISTRYINDEX,window_ref); window_ref=LUA_NOREF;
            } else if (ref == hud_ref) {
                luaL_unref(L,LUA_REGISTRYINDEX,hud_ref); hud_ref=LUA_NOREF;
            } else if (ref == menu_ref) {
                luaL_unref(L, LUA_REGISTRYINDEX, menu_ref);
                menu_ref = LUA_NOREF;
            }
        }
    }
    void fire(Event event) {
        auto& ref = event_refs[event];
        if (ref == LUA_NOREF) return;
        lua_rawgeti(L, LUA_REGISTRYINDEX, ref);
        limit(L);
        if (lua_pcall(L, 0, 0, 0) != LUA_OK) {
            error(L, event_names[event]);
            luaL_unref(L, LUA_REGISTRYINDEX, ref);
            ref = LUA_NOREF;
        }
    }
    void dispatch_events() {
        const auto v = owner.game_ ? owner.game_->snapshot() : GameSnapshot{};
        const auto old = previous;
        previous = v;
        const bool changed = v.player_valid && old.player_valid &&
            (v.ped_low != old.ped_low || v.ped_high != old.ped_high);
        const bool vehicle_changed = v.vehicle_valid && old.vehicle_valid &&
            (v.vehicle_low != old.vehicle_low || v.vehicle_high != old.vehicle_high);
        if (old.player_valid && !v.player_valid) fire(Unready);
        if (!old.player_valid && v.player_valid) fire(Ready);
        if (changed) fire(PlayerChanged);
        if (old.vehicle_valid && (!v.vehicle_valid || vehicle_changed)) fire(VehicleExited);
        if (v.vehicle_valid && (!old.vehicle_valid || vehicle_changed)) fire(VehicleEntered);
        if (v.player_valid && old.player_valid && !changed && v.extras_valid && old.extras_valid && v.wanted != old.wanted)
            fire(WantedChanged);
        fire(Tick);
    }
    void tick() {

        const auto initial = tasks.size();
        dispatch_events();
        const auto now = Clock::now();
        for (std::size_t index = 0; index < initial; ++index) {
            auto& task = tasks[index];
            if (task.cancelled || now < task.due) continue;
            limit(task.thread);
            int n = 0;
            const int status = lua_resume(task.thread, nullptr, 0, &n);
            if (status == LUA_YIELD) {
                const lua_Integer ms = n == 1 && lua_isinteger(task.thread, -1) ? lua_tointeger(task.thread, -1) : 0;
                lua_settop(task.thread, 0);
                task.due = Clock::now() + std::chrono::milliseconds(std::clamp<lua_Integer>(ms, 0, 3600000));
            } else {
                if (status != LUA_OK) error(task.thread, "task");
                task.cancelled = true;
            }
        }

        for (auto it = tasks.begin(); it != tasks.end();) {
            if (!it->cancelled) { ++it; continue; }
            luaL_unref(L, LUA_REGISTRYINDEX, it->ref);
            it = tasks.erase(it);
        }
    }

};
Scripts::Scripts(std::filesystem::path directory, GamePort* game, PluginPort* plugins)
    : directory_(std::filesystem::absolute(std::move(directory))), game_(game), plugins_(plugins) {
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
        const auto active = std::find_if(active_.begin(), active_.end(),
                                  [&](const auto& i) { return i->file.filename() == p.filename(); });
        const bool running = active != active_.end();
        out.push_back({p.filename(), running, running ? "Loaded" : "Stopped",
                       running ? (*active)->task_count() : 0, running ? (*active)->memory.used : 0});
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
    (*it)->unloading = true;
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
            ui.stable_ids(true);
            i->callback(i->menu_ref, "menu draw");
            ui.stable_ids(false);
            i->ui_calls = 0;
            i->callback(i->draw_ref, "draw");
            i->port = nullptr;
            break;
        }
}
void Scripts::draw_windows(UiPort& ui) {
    for(auto& i:active_) {
        if(i->window_ref==LUA_NOREF||!i->window_visible) continue;
        bool show=ui.begin_window(i->window_title.c_str(),script_storage::hex(i->name).c_str(),i->window_width,i->window_height,i->window_visible);
        if(show) {
            i->port=&ui; i->ui_calls=0; ui.stable_ids(false);
            i->callback(i->window_ref,"window draw"); i->port=nullptr;
        }
        ui.end_window();
    }
}
void Scripts::draw_hud(DrawPort& draw) {
    for(auto& i:active_) {
        if(i->hud_ref==LUA_NOREF) continue;
        i->draw_port=&draw; i->hud_calls=0;
        i->callback(i->hud_ref,"HUD draw"); i->draw_port=nullptr;
    }
}
}

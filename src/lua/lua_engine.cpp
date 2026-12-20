#include "lua/lua_engine.hpp"
#include "game/catalog.hpp"
extern "C" {
#include <lua.h>
#include <lauxlib.h>
#include <lualib.h>
}
#include <fstream>
#include <cstdlib>
#include <algorithm>
#include <cmath>
#include <limits>
#include <unordered_map>
#include <system_error>

namespace iv {

namespace {
constexpr int instructionsPerExecution=150000;
constexpr size_t maxScriptBytes=512*1024;
constexpr size_t maxScriptMemory=32*1024*1024;
constexpr auto defaultInterval=std::chrono::milliseconds(50);
std::string pathText(const std::filesystem::path& p) {
    auto u=p.u8string();return {u.begin(),u.end()};
}
bool scriptName(std::string_view s) {
    if(s.empty()||s.size()>200||!s.ends_with(".lua"))return false;
    for(unsigned char c:s)if(c<32||c==127||c=='/'||c=='\\'||c==':'||c=='*'||c=='?'||c=='"'||c=='<'||c=='>'||c=='|')return false;
    return s!=".lua"&&s!="..lua";
}
void* allocateLua(void* ud,void* ptr,size_t oldSize,size_t newSize) noexcept {
    auto& used=*static_cast<size_t*>(ud);
    if(!ptr)oldSize=0; // Lua supplies a type tag for a fresh allocation.
    if(!newSize){std::free(ptr);used=oldSize<=used?used-oldSize:0;return nullptr;}
    const size_t base=oldSize<=used?used-oldSize:0;
    if(newSize>maxScriptMemory||base>maxScriptMemory-newSize)return nullptr;
    if(auto* next=std::realloc(ptr,newSize)){used=base+newSize;return next;}
    return nullptr;
}
void instructionLimit(lua_State* L,lua_Debug*) {luaL_error(L,"Aurora instruction budget exceeded; use on_tick for ongoing work");}
void openLibrary(lua_State* L,const char* name,lua_CFunction fn) {luaL_requiref(L,name,fn,1);lua_pop(L,1);}
void removeGlobal(lua_State* L,const char* name){lua_pushnil(L);lua_setglobal(L,name);}
bool ready(const View* v){return v&&v->player.ready&&v->player.controllable;}
int result(lua_State* L,bool ok,const char* why=nullptr) {
    lua_pushboolean(L,ok);
    if(!ok){lua_pushstring(L,why?why:"Request unavailable");return 2;}
    return 1;
}
}

struct LuaEngine::Impl {
    Bridge& bridge;LuaControl& control;
    std::filesystem::path directory;
    LuaView view;
    bool initialized{},dirty{};
    struct Script {
        Impl* host{};std::string name;
        size_t memory{};
        lua_State* L{};
        int callback{LUA_NOREF};
        std::chrono::milliseconds interval{defaultInterval};
        Clock::time_point next{},last{};
        const View* current{};
        ~Script(){current=nullptr;if(L){lua_sethook(L,instructionLimit,LUA_MASKCOUNT,instructionsPerExecution);lua_close(L);}}
    };
    std::unordered_map<std::string,std::unique_ptr<Script>> running;
    explicit Impl(Bridge& b,LuaControl& c):bridge(b),control(c){}
    void log(std::string message) {
        if(message.size()>2048)message.resize(2048);
        if(view.messages.size()>=100)view.messages.erase(view.messages.begin());
        view.messages.push_back(std::move(message));dirty=true;
    }
    LuaEntry* entry(const std::string& name) {
        auto i=std::find_if(view.entries.begin(),view.entries.end(),[&](auto& e){return e.name==name;});
        return i==view.entries.end()?nullptr:&*i;
    }
    static Script& self(lua_State* L){return *static_cast<Script*>(lua_touserdata(L,lua_upvalueindex(1)));}
    static int registerTick(lua_State* L) {
        luaL_checktype(L,1,LUA_TFUNCTION);
        auto ms=luaL_optinteger(L,2,50);
        if(ms<16||ms>60000)return luaL_error(L,"Tick interval must be 16..60000 ms");
        auto& s=self(L);
        if(s.callback!=LUA_NOREF)luaL_unref(L,LUA_REGISTRYINDEX,s.callback);
        lua_pushvalue(L,1);s.callback=luaL_ref(L,LUA_REGISTRYINDEX);
        s.interval=std::chrono::milliseconds(ms);return 0;
    }
    static int luaLog(lua_State* L) {
        size_t n{};const char* value=luaL_checklstring(L,1,&n);
        try {auto& s=self(L);s.host->log(s.name+": "+std::string(value,std::min(n,size_t{1800})));}catch(...){}
        return 0;
    }
    static int snapshot(lua_State* L) {
        const auto* v=self(L).current;
        if(!v||!v->player.ready){lua_pushnil(L);return 1;}
        const auto& p=v->player;
        lua_createtable(L,0,16);
        auto integer=[&](const char* key,lua_Integer val){lua_pushinteger(L,val);lua_setfield(L,-2,key);};
        auto number=[&](const char* key,lua_Number val){lua_pushnumber(L,val);lua_setfield(L,-2,key);};
        auto boolean=[&](const char* key,bool val){lua_pushboolean(L,val);lua_setfield(L,-2,key);};
        integer("health",p.health);integer("armour",p.armour);integer("wanted",p.wanted);
        integer("cash",v->advanced.cash);integer("episode",v->advanced.episode);
        integer("hour",p.hour);integer("minute",p.minute);
        number("x",p.pos.x);number("y",p.pos.y);number("z",p.pos.z);
        number("speed_mps",p.carSpeed);boolean("in_vehicle",p.car!=0);boolean("controllable",p.controllable);
        boolean("god_mode",v->options.god);boolean("never_wanted",v->options.neverWanted);
        return 1;
    }
    enum class Op { God,NeverWanted,Heal,Armour,ClearWanted,Wanted,Cash,Health,Stamina,
                    Repair,VehicleGod,Spawn,Ammo,GiveAll,Time,Weather,Teleport,Waypoint };
    static int command(lua_State* L) {
        auto& s=self(L);
        if(!ready(s.current))return result(L,false,"Story character not controllable");
        auto op=static_cast<Op>(lua_tointeger(L,lua_upvalueindex(2)));
        // Validate Lua inputs before constructing C++ Command strings, so a Lua
        // argument error cannot jump across nontrivial C++ destructors.
        bool flag{};lua_Integer i{},j{};double x{},y{},z{};
        std::optional<unsigned> model;
        switch(op) {
        case Op::God:case Op::NeverWanted:case Op::Stamina:case Op::VehicleGod:case Op::Ammo:
            luaL_checktype(L,1,LUA_TBOOLEAN);flag=lua_toboolean(L,1)!=0;break;
        case Op::Wanted:case Op::Cash:case Op::Health:case Op::Weather:
            i=luaL_checkinteger(L,1);break;
        case Op::Time:i=luaL_checkinteger(L,1);j=luaL_checkinteger(L,2);break;
        case Op::Teleport:x=luaL_checknumber(L,1);y=luaL_checknumber(L,2);z=luaL_checknumber(L,3);break;
        case Op::Spawn: {
            size_t n{};const char* value=luaL_checklstring(L,1,&n);
            if(n>128)return result(L,false,"Invalid model name/hash");
            model=parseModel(std::string_view(value,n));break;
        }
        default:break;
        }
        if(op==Op::Wanted&&(i<0||i>6))return result(L,false,"Wanted must be 0..6");
        if(op==Op::Cash&&(i<-(lua_Integer)std::numeric_limits<int>::max()||i>std::numeric_limits<int>::max()))return result(L,false,"Cash delta exceeds native range");
        if(op==Op::Health&&(i<0||static_cast<lua_Unsigned>(i)>std::numeric_limits<unsigned>::max()))return result(L,false,"Invalid health");
        if(op==Op::Weather&&(i<0||i>7))return result(L,false,"Weather index must be 0..7");
        if(op==Op::Time&&(i<0||i>23||j<0||j>59))return result(L,false,"Invalid time");
        if(op==Op::Spawn&&!model)return result(L,false,"Invalid model name/hash");
        if(op==Op::Teleport&&(!std::isfinite(x)||!std::isfinite(y)||!std::isfinite(z)||std::abs(x)>10000||std::abs(y)>10000||z< -200||z>2000))
            return result(L,false,"Invalid coordinate");
        try {
            Command c{};
            switch(op) {
            case Op::God:c={Action::God,flag};break;
            case Op::NeverWanted:c={Action::NeverWanted,flag};break;
            case Op::Heal:c={Action::RestoreHealth};break;
            case Op::Armour:c={Action::FillArmour};break;
            case Op::ClearWanted:c={Action::ClearWanted};break;
            case Op::Wanted:c={Action::Wanted,false,static_cast<unsigned>(i)};break;
            case Op::Cash:c={Action::Cash,i<0,static_cast<unsigned>(i<0?-i:i)};break;
            case Op::Health:c={Action::Health,false,static_cast<unsigned>(i)};break;
            case Op::Stamina:c={Action::Stamina,flag};break;
            case Op::Repair:c={Action::RepairCar};break;
            case Op::VehicleGod:c={Action::CarGod,flag};break;
            case Op::Spawn:c={Action::SpawnModel,false,*model,static_cast<unsigned>(ModelKind::Vehicle)};break;
            case Op::Ammo:c={Action::Ammo,flag};break;
            case Op::GiveAll:c={Action::GiveAllWeapons};break;
            case Op::Time:c={Action::SetTime,false,static_cast<unsigned>(i),static_cast<unsigned>(j)};break;
            case Op::Weather:c={Action::Weather,false,static_cast<unsigned>(i)};break;
            case Op::Teleport:c={Action::Teleport};c.position={static_cast<float>(x),static_cast<float>(y),static_cast<float>(z)};break;
            case Op::Waypoint:c={Action::Waypoint};break;
            }
            // True reports queue acceptance only, not a successful game-native outcome.
            const bool accepted=s.host->bridge.submit(std::move(c));
            return result(L,accepted,"Trainer command queue full");
        }catch(...){return result(L,false,"Could not queue command");}
    }
    static void bind(lua_State* L,Script& s,const char* name,lua_CFunction fn) {
        lua_pushlightuserdata(L,&s);lua_pushcclosure(L,fn,1);lua_setfield(L,-2,name);
    }
    static void bindCommand(lua_State* L,Script& s,const char* name,Op op) {
        lua_pushlightuserdata(L,&s);lua_pushinteger(L,static_cast<lua_Integer>(op));
        lua_pushcclosure(L,command,2);lua_setfield(L,-2,name);
    }
    void install(Script& s) {
        auto* L=s.L;
        openLibrary(L,"_G",luaopen_base);openLibrary(L,LUA_TABLIBNAME,luaopen_table);
        openLibrary(L,LUA_STRLIBNAME,luaopen_string);openLibrary(L,LUA_MATHLIBNAME,luaopen_math);
        openLibrary(L,LUA_UTF8LIBNAME,luaopen_utf8);
        // Trusted local scripts, not an OS security sandbox. Native/plugin
        // loading and blocking OS libraries are not exposed in this first API.
        for(const char* n:{"dofile","loadfile","load"})removeGlobal(L,n);
        lua_createtable(L,0,4);bind(L,s,"on_tick",registerTick);bind(L,s,"log",luaLog);
        bind(L,s,"snapshot",snapshot);lua_pushliteral(L,"0.1");lua_setfield(L,-2,"api_version");lua_setglobal(L,"aurora");
        lua_createtable(L,0,10);
        bindCommand(L,s,"god_mode",Op::God);bindCommand(L,s,"never_wanted",Op::NeverWanted);
        bindCommand(L,s,"restore_health",Op::Heal);bindCommand(L,s,"fill_armour",Op::Armour);
        bindCommand(L,s,"clear_wanted",Op::ClearWanted);bindCommand(L,s,"set_wanted",Op::Wanted);
        bindCommand(L,s,"add_cash",Op::Cash);bindCommand(L,s,"set_health",Op::Health);
        bindCommand(L,s,"unlimited_stamina",Op::Stamina);lua_setglobal(L,"player");
        lua_createtable(L,0,3);bindCommand(L,s,"repair",Op::Repair);bindCommand(L,s,"god_mode",Op::VehicleGod);
        bindCommand(L,s,"spawn",Op::Spawn);lua_setglobal(L,"vehicle");
        lua_createtable(L,0,2);bindCommand(L,s,"infinite_ammo",Op::Ammo);bindCommand(L,s,"give_all",Op::GiveAll);lua_setglobal(L,"weapons");
        lua_createtable(L,0,4);bindCommand(L,s,"set_time",Op::Time);bindCommand(L,s,"set_weather",Op::Weather);
        bindCommand(L,s,"teleport",Op::Teleport);bindCommand(L,s,"waypoint",Op::Waypoint);lua_setglobal(L,"world");
    }
    void scan() {
        std::vector<LuaEntry> next;
        std::error_code ec;std::filesystem::create_directories(directory,ec);
        if(ec){view.status="Script directory unavailable: "+ec.message();dirty=true;return;}
        for(std::filesystem::directory_iterator it(directory,ec),end;it!=end&&!ec;it.increment(ec)) {
            std::error_code typeError;
            if(!it->is_regular_file(typeError)||it->is_symlink(typeError))continue;
            const auto name=pathText(it->path().filename());
            if(!scriptName(name))continue;
            auto* old=entry(name);
            next.push_back({name,old?old->status:"Ready",running.contains(name)});
        }
        if(ec){view.status="Script scan failed: "+ec.message();dirty=true;return;}
        // Preserve active scripts whose file was moved until explicitly stopped.
        for(const auto& [name,s]:running)if(std::none_of(next.begin(),next.end(),[&](auto& e){return e.name==name;}))
            next.push_back({name,"File removed; still running",true});
        std::sort(next.begin(),next.end(),[](auto& a,auto& b){return a.name<b.name;});
        view.entries=std::move(next);view.status="Script directory scanned.";dirty=true;
    }
    void stop(const std::string& name,const std::string& reason="Stopped") {
        running.erase(name);
        if(auto* e=entry(name)){e->running=false;e->status=reason;}
        dirty=true;
    }
    void start(const std::string& name,const View& current,Clock::time_point now) {
        if(!scriptName(name)||!entry(name)){log("Unknown script filename; rescan first.");return;}
        if(running.contains(name)){log(name+" already running.");return;}
        if(!ready(&current)){log("Load a controllable story-mode character before starting scripts.");return;}
        const auto path=directory/std::filesystem::path(std::u8string(name.begin(),name.end()));
        std::error_code ec;
        if(std::filesystem::is_symlink(path,ec)||ec){log("Script symlinks are not supported.");return;}
        const auto bytes=std::filesystem::file_size(path,ec);
        if(ec||bytes>maxScriptBytes){log(name+": missing or oversized script");return;}
        std::ifstream file(path,std::ios::binary);
        std::string code(static_cast<size_t>(bytes),'\0');
        if(!file||!file.read(code.data(),static_cast<std::streamsize>(bytes))){log(name+": read failed");return;}
        auto s=std::make_unique<Script>();s->host=this;s->name=name;s->current=&current;
        s->L=lua_newstate(allocateLua,&s->memory);
        if(!s->L){log(name+": Lua state allocation failed");return;}
        install(*s);
        auto* L=s->L;
        int rc=luaL_loadbufferx(L,code.data(),code.size(),name.c_str(),"t");
        if(rc==LUA_OK){lua_sethook(L,instructionLimit,LUA_MASKCOUNT,instructionsPerExecution);rc=lua_pcall(L,0,0,0);lua_sethook(L,nullptr,0,0);}
        if(rc!=LUA_OK) {
            const char* error=lua_tostring(L,-1);std::string reason=error?error:"Unknown Lua error";
            stop(name,reason);log(name+": "+reason);return;
        }
        s->current=nullptr;s->next=now;s->last=now;
        if(s->callback==LUA_NOREF){stop(name,"Completed");log(name+": completed (no on_tick callback)");return;}
        running.emplace(name,std::move(s));auto* e=entry(name);e->running=true;e->status="Running";log(name+": started");
    }
    void tick(const View& current,Clock::time_point now) {
        if(!initialized)return;
        for(auto& r:control.drain()) {
            switch(r.action) {
            case LuaAction::Scan:scan();break;
            case LuaAction::Start:start(r.name,current,now);break;
            case LuaAction::Stop:stop(r.name);break;
            case LuaAction::Reload:stop(r.name);scan();start(r.name,current,now);break;
            case LuaAction::StopAll:
                running.clear();for(auto& e:view.entries){if(e.running)e.status="Stopped";e.running=false;}dirty=true;break;
            }
        }
        if(ready(&current)) {
            for(auto it=running.begin();it!=running.end();) {
                auto& s=*it->second;
                if(now<s.next){++it;continue;}
                auto* L=s.L;s.current=&current;
                const double dt=std::clamp(std::chrono::duration<double>(now-s.last).count(),0.0,.25);
                s.last=now;s.next=now+s.interval;
                lua_rawgeti(L,LUA_REGISTRYINDEX,s.callback);lua_pushnumber(L,dt);
                lua_sethook(L,instructionLimit,LUA_MASKCOUNT,instructionsPerExecution);
                const int rc=lua_pcall(L,1,0,0);
                lua_sethook(L,nullptr,0,0);s.current=nullptr;
                if(rc!=LUA_OK){
                    const char* err=lua_tostring(L,-1);std::string reason=err?err:"Unknown callback error";
                    if(auto* e=entry(s.name)){e->running=false;e->status=reason;}
                    log(s.name+": "+reason);it=running.erase(it);continue;
                }
                ++it;
            }
        }
        if(dirty){control.publish(view);dirty=false;}
    }
};
LuaEngine::LuaEngine(Bridge& b,LuaControl& c):impl_(std::make_unique<Impl>(b,c)){}
LuaEngine::~LuaEngine()=default;
void LuaEngine::initialize(std::filesystem::path dir) {
    shutdown();impl_->directory=std::move(dir);impl_->view.directory=pathText(impl_->directory);
    impl_->initialized=true;impl_->scan();impl_->control.publish(impl_->view);impl_->dirty=false;
}
void LuaEngine::tick(const View& v,Clock::time_point now){impl_->tick(v,now);}
void LuaEngine::shutdown(){
    impl_->running.clear();impl_->control.drain();impl_->view={};impl_->initialized=false;impl_->dirty=false;impl_->control.publish(impl_->view);
}
}

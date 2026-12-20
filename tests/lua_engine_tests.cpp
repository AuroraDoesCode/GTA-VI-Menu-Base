#include "lua/lua_engine.hpp"
#include <filesystem>
#include <fstream>
#include <cstdlib>
#include <iostream>
using namespace iv;
namespace {
int checks{};
void expect(bool ok,const char* name){if(!ok){std::cerr<<"FAIL: "<<name<<'\n';std::exit(1);}++checks;}
bool has(const LuaView& v,const std::string& name,bool running) {
    for(auto& e:v.entries)if(e.name==name&&e.running==running)return true;
    return false;
}
void write(const std::filesystem::path& path,const char* script){std::ofstream f(path);f<<script;}
}
int main() {
    const auto root=std::filesystem::temp_directory_path()/("aurora-iv-lua-"+std::to_string(Clock::now().time_since_epoch().count()));
    std::filesystem::create_directories(root);
    struct Cleanup {std::filesystem::path p;~Cleanup(){std::error_code ec;std::filesystem::remove_all(p,ec);}} cleanup{root};
    write(root/"loop.lua",R"(
        assert(_VERSION=="Lua 5.4")
        assert(os==nil and io==nil and package==nil and loadfile==nil)
        local s=aurora.snapshot()
        assert(s.health==150 and s.episode==2)
        assert(player.god_mode(true))
        assert(vehicle.spawn("sultan"))
        aurora.on_tick(function(dt)
            assert(dt>=0 and dt<=0.25)
            assert(player.restore_health())
        end,100)
        aurora.log("started")
    )");
    write(root/"error.lua","aurora.on_tick(function() error('broken callback') end)");
    write(root/"once.lua","assert(world.set_time(12,34)); assert(not player.set_wanted(7)); assert(not world.teleport(1/0,0,0))");
    write(root/"budget.lua","while true do end");
    write(root/"memory.lua","local huge=string.rep('x',64*1024*1024)");
    write(root/"ignored.txt","error('not lua')");
    Bridge bridge;LuaControl control;LuaEngine engine(bridge,control);
    engine.initialize(root);
    expect(control.view().entries.size()==5,"scans only Lua files");
    auto now=Clock::now();
    View v;v.player.ready=v.player.controllable=true;v.player.health=150;v.advanced.episode=2;
    expect(control.submit({LuaAction::Start,"loop.lua"}),"start queued");
    engine.tick(v,now);
    expect(has(control.view(),"loop.lua",true),"real Lua callback registered");
    auto cmds=bridge.drain();
    expect(cmds.size()==3,"two startup commands and immediate tick");
    expect(cmds[0].action==Action::God&&cmds[0].enabled,"typed toggles queue");
    expect(cmds[1].action==Action::SpawnModel&&cmds[1].extra==static_cast<unsigned>(ModelKind::Vehicle),"typed spawn queue");
    expect(cmds[2].action==Action::RestoreHealth,"tick command");
    engine.tick(v,now+std::chrono::milliseconds(50));expect(bridge.drain().empty(),"interval pacing");
    engine.tick(v,now+std::chrono::milliseconds(100));expect(bridge.drain().size()==1,"next tick");
    auto paused=v;paused.player.controllable=false;
    engine.tick(paused,now+std::chrono::seconds(1));expect(bridge.drain().empty(),"gameplay callback paused");
    engine.tick(v,now+std::chrono::seconds(2));expect(bridge.drain().size()==1,"resume callback");
    expect(control.submit({LuaAction::Stop,"loop.lua"}),"stop queued");engine.tick(v,now+std::chrono::seconds(3));
    expect(has(control.view(),"loop.lua",false)&&bridge.drain().empty(),"stop closes VM");
    control.submit({LuaAction::Start,"error.lua"});engine.tick(v,now);
    expect(has(control.view(),"error.lua",false),"callback failure isolated");
    expect(!control.view().messages.empty()&&control.view().messages.back().find("broken callback")!=std::string::npos,"Lua error visible");
    control.submit({LuaAction::Start,"once.lua"});engine.tick(v,now);
    cmds=bridge.drain();expect(cmds.size()==1&&cmds[0].action==Action::SetTime&&cmds[0].value==12&&cmds[0].extra==34,"one-shot typed actions and invalid input rejection");
    expect(has(control.view(),"once.lua",false),"one-shot script completes");
    control.submit({LuaAction::Start,"budget.lua"});engine.tick(v,now);
    expect(has(control.view(),"budget.lua",false),"instruction limit stops infinite loop");
    expect(control.view().messages.back().find("instruction budget")!=std::string::npos,"budget message");
    control.submit({LuaAction::Start,"memory.lua"});engine.tick(v,now);
    expect(has(control.view(),"memory.lua",false),"memory allocation budget isolates oversized script");
    expect(control.view().messages.back().find("memory")!=std::string::npos,"memory limit message");
    control.submit({LuaAction::Start,"../once.lua"});engine.tick(v,now);
    expect(bridge.drain().empty(),"unlisted path cannot start");
    control.submit({LuaAction::Start,"loop.lua"});engine.tick(paused,now);expect(has(control.view(),"loop.lua",false),"no startup while paused");
    control.submit({LuaAction::Start,"loop.lua"});engine.tick(v,now);bridge.drain();
    control.submit({LuaAction::Reload,"loop.lua"});engine.tick(v,now);
    expect(has(control.view(),"loop.lua",true)&&bridge.drain().size()==3,"reload replaces VM");
    control.submit({LuaAction::StopAll,{}});engine.tick(v,now);
    expect(has(control.view(),"loop.lua",false),"stop all");
    engine.shutdown();expect(control.view().entries.empty(),"session shutdown clears VMs");
    std::cout<<checks<<" Lua engine checks passed\n";
}

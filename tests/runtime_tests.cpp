#include "scripts.hpp"
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <algorithm>
using namespace aurora;
void require(bool b,const char* m){if(!b)throw std::runtime_error(m);}
bool has(Scripts& s,const std::string& v){return std::any_of(s.logs().begin(),s.logs().end(),[&](const auto& x){return x.find(v)!=std::string::npos;});}
struct Port:UiPort{bool clicked=true;int calls=0;void text(const char*)override{++calls;}bool button(const char*)override{return clicked;}bool checkbox(const char*,bool v)override{return !v;}float slider(const char*,float,float,float)override{return 0.75f;}bool image(const char*,float,float)override{return true;}};
struct MockGame final:GamePort {
    GameSnapshot value{"simulation tick ready (calls)",12,true,false,0};
    bool pending=false;
    GameSnapshot snapshot() const noexcept override{return value;}
    bool request_mission_hash() noexcept override{if(pending||!value.calls_enabled)return false;pending=true;return true;}
};
int main(){auto root=std::filesystem::current_path()/"aurora-test-scripts";std::filesystem::create_directories(root);auto put=[&](const char* n,const char* s){std::ofstream(root/n)<<s;};try{
    put("test.lua",R"(local n=0
script.spawn(function() for i=1,300 do local sum=0; for j=1,1000 do sum=sum+j end; n=n+1; script.wait(0) end; logger.info('300 resumes passed') end)
ui.on_draw(function() ui.text('test'); if ui.button('button') and ui.checkbox('switch',false) and ui.slider('value',0,0,1)==0.75 then logger.info('widgets passed') end end)
script.on_unload(function() logger.info('unload passed') end))");
    put("bad.lua","while true do end");put("task.lua","script.spawn(function() script.wait(0); while true do end end)");put("invalid.lua","ui.text('outside draw')");
    Scripts s(root);require(s.load("test.lua"),"load test");for(int i=0;i<301;i++)s.tick();require(has(s,"300 resumes passed"),"scheduler cumulative budget regression");Port port;s.draw("test.lua",port);require(port.calls==1&&has(s,"widgets passed"),"widgets");s.unload("test.lua");require(has(s,"unload passed")&&s.running_count()==0,"unload");require(!s.load("bad.lua")&&has(s,"instruction budget exceeded"),"runaway protection");require(s.load("task.lua"),"task load");s.tick();s.tick();require(has(s,"task: "),"task error");require(!s.load("invalid.lua"),"invalid UI call");require(!s.load("../test.lua"),"path restriction");s.unload_all();require(s.running_count()==0,"stop all");put("game_unavailable.lua",R"(assert(game.status()=='unavailable');assert(game.ticks()==0);assert(game.native_count()==0);assert(game.ambiguous_count()==0);assert(game.mission_hash()==nil);assert(not game.request_mission_hash()))");
    require(s.load("game_unavailable.lua"),"standalone game API unavailable");
    MockGame mock;Scripts connected(root,&mock);
    put("game_test.lua",R"(assert(game.ticks()==12);assert(game.mission_hash()==nil);assert(game.request_mission_hash());assert(not game.request_mission_hash());script.spawn(function() script.wait(0); assert(game.mission_hash()==0); logger.info('zero mission result passed'); script.wait(0); assert(game.mission_hash()==0xDEADBEEF);logger.info('nonzero mission result passed') end))");
    require(connected.load("game_test.lua")&&mock.pending,"game request and coalescing");connected.tick();mock.value.result_valid=true;mock.value.mission_hash=0;connected.tick();require(has(connected,"zero mission result passed"),"zero mission result");mock.value.mission_hash=0xDEADBEEF;connected.tick();require(has(connected,"nonzero mission result passed"),"nonzero mission result");
    std::cout<<"All runtime tests passed\n";
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}std::filesystem::remove_all(root);return 0;}

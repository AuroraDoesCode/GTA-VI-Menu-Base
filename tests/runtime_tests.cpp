#include "scripts.hpp"
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <algorithm>
using namespace aurora;
void require(bool b,const char* m){if(!b)throw std::runtime_error(m);}
bool has(Scripts& s,const std::string& v){return std::any_of(s.logs().begin(),s.logs().end(),[&](const auto& x){return x.find(v)!=std::string::npos;});}
struct Port:UiPort{bool clicked=true;int calls=0;void text(const char*)override{++calls;}bool button(const char*)override{return clicked;}bool checkbox(const char*,bool v)override{return !v;}float slider(const char*,float,float,float)override{return 0.75f;}bool image(const char*,float,float)override{return true;}};
int main(){auto root=std::filesystem::current_path()/"aurora-test-scripts";std::filesystem::create_directories(root);auto put=[&](const char* n,const char* s){std::ofstream(root/n)<<s;};try{
    put("test.lua",R"(local n=0
script.spawn(function() for i=1,300 do local sum=0; for j=1,1000 do sum=sum+j end; n=n+1; script.wait(0) end; logger.info('300 resumes passed') end)
ui.on_draw(function() ui.text('test'); if ui.button('button') and ui.checkbox('switch',false) and ui.slider('value',0,0,1)==0.75 then logger.info('widgets passed') end end)
script.on_unload(function() logger.info('unload passed') end))");
    put("bad.lua","while true do end");put("task.lua","script.spawn(function() script.wait(0); while true do end end)");put("invalid.lua","ui.text('outside draw')");
    Scripts s(root);require(s.load("test.lua"),"load test");for(int i=0;i<301;i++)s.tick();require(has(s,"300 resumes passed"),"scheduler cumulative budget regression");Port port;s.draw("test.lua",port);require(port.calls==1&&has(s,"widgets passed"),"widgets");s.unload("test.lua");require(has(s,"unload passed")&&s.running_count()==0,"unload");require(!s.load("bad.lua")&&has(s,"instruction budget exceeded"),"runaway protection");require(s.load("task.lua"),"task load");s.tick();s.tick();require(has(s,"task: "),"task error");require(!s.load("invalid.lua"),"invalid UI call");require(!s.load("../test.lua"),"path restriction");s.unload_all();require(s.running_count()==0,"stop all");std::cout<<"All runtime tests passed\n";
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}std::filesystem::remove_all(root);return 0;}

#include "core/auto_drive.hpp"
#include "games/common/gta_v_auto_drive.hpp"
#include "games/gta_vi/natives/auto_drive.hpp"
#include "games/gta_v_legacy/native_invoker.hpp"
#include "games/gta_v_enhanced/native_invoker.hpp"
#include <cassert>
#include <iostream>
using namespace aurora;
using namespace aurora::auto_drive;
using namespace std::chrono_literals;
struct Fake {
 int starts=0,stops=0,adjusts=0; bool input=false,driving=true;float last=0;
 std::optional<Point> wp=Point{200,0,0};
 bool driver(Sample){return driving;} bool stop(Sample){++stops;return true;}
 bool start(Sample,Request,Point){++starts;return true;} bool speed(Sample,float v){last=v;++adjusts;return true;}
 bool manual(){return input;} std::optional<Point> waypoint(){return wp;} std::optional<Point> route(Sample,Request,Point p){return p;}
};
int main(){
 auto v=v_auto_drive::capabilities([](uint64_t h){return bool(legacy::native_index(h))&&bool(enhanced::native_index(h));});assert(v.cruise&&v.destination&&v.waypoint);
 auto c=vi_auto_drive::capabilities(~0u,~0u);assert(c.cruise&&c.destination&&c.waypoint);assert(!vi_auto_drive::capabilities(0,0).cruise);
 Fake f;Controller d; Sample s{true,true,1,2,3,4,5,{0,0,0},0};auto t=Clock::now();
 d.tick(f,s,c,t);assert(d.request({true,Mode::Waypoint,Style::Calm,90,{}},s,true,t));
 d.tick(f,s,c,t+1s);assert(d.status().active&&f.starts==1);s.position={150,0,0};d.tick(f,s,c,t+2s);assert(f.adjusts==1&&f.last<12);
 s.position={195,0,0};d.tick(f,s,c,t+3s);assert(!d.status().active&&f.stops==1);
 assert(d.request({},s,true,t+4s));d.tick(f,s,c,t+7s);assert(f.starts==1&&!d.status().active);
 assert(d.request({},s,true,t+8s));d.tick(f,s,c,t+8s);f.input=true;d.tick(f,s,c,t+10s);assert(!d.status().active&&f.stops==2);f.input=false;
 assert(d.request({},s,true,t+11s));d.tick(f,s,c,t+11s);d.suspend();assert(d.status().pending);d.tick(f,s,c,t+12s);assert(!d.status().active&&f.stops==3);
 assert(d.request({},s,true,t+13s));++s.car_hi;d.tick(f,s,c,t+13s);assert(!d.status().active&&f.starts==3);
 std::cout<<"Auto Drive controller, capability masks, both GTA V crossmaps, arrival, manual cancellation, expiry and ownership passed\n";
}

#include "games/gta_vi/natives/vehicle_actions.hpp"
#include "games/gta_vi/natives/teleport.hpp"
#include <cstdlib>
#include <iostream>
using namespace aurora;using namespace aurora::vi_teleport;
void check(bool b,const char* m){if(!b){std::cerr<<m<<'\n';std::abort();}}
struct Mock {
 Vec3 pos{1,2,3,0};bool held=false,collision=true,has_ground=true,has_water=false;unsigned probes=0,moves=0;
 Guid car{44,55},driver_id{1,2},last_moved{},last_frozen{}; bool entity_exists=true;
 native::Result<Guid> vehicle(Guid){return {native::Error::ok,car};}
 native::Result<Guid> driver(Guid){return {native::Error::ok,driver_id};}
 native::Result<bool> exists(Guid){return {native::Error::ok,entity_exists};}
 native::Result<bool> frozen(Guid){return {native::Error::ok,held};}
 bool freeze(Guid e,bool b){last_frozen=e;held=b;return true;}
 bool move(Guid e,Vec3 p){last_moved=e;pos=p;++moves;return true;}
 bool request(Vec3){return true;}
 native::Result<bool> loaded(Guid){return {native::Error::ok,collision};}
 native::Result<Vec3> position(Guid){return {native::Error::ok,pos};}
 bool ground(Vec3,float& z){++probes;z=20;return has_ground;}
 bool water(Vec3,float,float& z){z=25;return has_water;}
 bool stop(Guid){return true;}
};
constexpr Guid ped{1,2};
int main(){
 for(float z:{-25.f,0.f,250.f}){Controller c;Mock m;auto home=m.pos;Vec3 to{10,20,z,0};check(c.begin(m,ped,home,to,Mode::Exact,false,0),"begin exact");check(m.held,"held");check(!c.tick(m,ped,true,0).done,"first step");check(near(m.pos,to),"exact preserved");auto r=c.tick(m,ped,true,250);check(r.done&&r.ok&&!m.held&&!m.probes&&near(m.pos,to),"exact readback");check(near(c.origin(),home),"undo origin");}
 {Controller c;Mock m;m.collision=false;m.held=true;check(c.begin(m,ped,m.pos,{3,4,0,0},Mode::Exact,true,100),"begin unloaded");auto r=c.tick(m,ped,true,3100);check(r.done&&r.ok&&m.held&&c.undo()&&m.pos.z==0,"exact timeout retains Z and original freeze");}
 for(bool water:{false,true}){Controller c;Mock m;m.has_water=water;check(c.begin(m,ped,m.pos,{10,20,0,0},Mode::Ground,false,0),"begin ground");check(!c.tick(m,ped,true,0).done&&m.pos.z==40,"search low");c.tick(m,ped,true,250);c.tick(m,ped,true,500);c.tick(m,ped,true,750);check(m.pos.z==(water?25.5f:21.f)&&!m.held,"land");check(c.tick(m,ped,true,3250).ok,"watch finished");}
 {Controller c;Mock m;m.has_ground=false;auto home=m.pos;check(c.begin(m,ped,home,{10,20,0,0},Mode::Ground,false,0),"begin missing ground");c.tick(m,ped,true,0);check(!c.tick(m,ped,true,10000).done&&near(m.pos,home),"return started");auto r=c.tick(m,ped,true,10250);check(r.done&&!r.ok&&!m.held&&near(m.pos,home),"return verified");}
 {Controller c;Mock m;auto home=m.pos;check(c.begin(m,ped,home,{10,20,0,0},Mode::Ground,false,0),"begin rescue");for(auto t:{0,250,500,750})c.tick(m,ped,true,t);for(unsigned i=0;i<2;++i){m.pos.z=0;check(!c.tick(m,ped,true,1000+500*i).done&&m.held,"rescue starts");check(!c.tick(m,ped,true,1250+500*i).done&&m.pos.z==21&&!m.held,"rescue lands");}m.pos.z=0;c.tick(m,ped,true,2000);check(c.tick(m,ped,true,2250).done&&near(m.pos,home)&&!m.held,"rescue limit returns home");}
 {Controller c;Mock m;check(!c.begin(m,ped,m.pos,{0,0,INFINITY,0},Mode::Exact,false,0),"reject invalid");check(c.begin(m,ped,m.pos,{0,0,0,0},Mode::Exact,false,0),"begin");check(!c.begin(m,ped,m.pos,{0,0,0,0},Mode::Exact,false,0),"busy rejects");auto n=m.moves;auto r=c.tick(m,{9,9},true,250);check(r.done&&!r.ok&&m.moves==n,"owner changed");}
 {Mock m;auto foot=select_mover(m,ped,false);auto car=select_mover(m,ped,true);check(foot&&!foot.vehicle&&same_guid(foot.entity,ped),"on foot mover");check(car&&car.vehicle&&same_guid(car.entity,m.car),"driver mover");check(!same_mover(foot,car),"undo cannot switch mover");m.driver_id={2,3};check(!select_mover(m,ped,true),"passenger rejected");m.driver_id=ped;m.entity_exists=false;check(!select_mover(m,ped,true),"missing vehicle rejected");}
 for(float z:{-10.f,0.f,125.f}){Controller c;Mock m;auto mover=select_mover(m,ped,true);auto home=m.pos;Vec3 to{10,20,z,0};check(c.begin(m,mover.entity,home,to,Mode::Exact,false,0,true),"vehicle begin");c.tick(m,mover.entity,true,0);check(c.tick(m,mover.entity,true,250).ok&&same_guid(m.last_moved,m.car)&&near(m.pos,to)&&!m.held,"vehicle exact Z");check(c.begin(m,mover.entity,m.pos,c.origin(),Mode::Exact,true,500,true),"vehicle undo");c.tick(m,mover.entity,true,500);check(c.tick(m,mover.entity,true,750).ok&&near(m.pos,home)&&c.undo(),"vehicle undo returns original entity coords");}
 {Controller c;Mock m;auto home=m.pos;check(c.begin(m,m.car,home,{10,20,0,0},Mode::Ground,false,0,true),"vehicle ground");for(auto t:{0,250,500,750})c.tick(m,m.car,true,t);check(m.pos.z==21.5f&&!m.held&&same_guid(m.last_moved,m.car),"vehicle ground clearance");check(c.tick(m,m.car,true,3250).ok,"vehicle ground verified");}
 {Controller c;Mock m;m.has_water=true;auto home=m.pos;check(c.begin(m,m.car,home,{10,20,0,0},Mode::Ground,false,0,true),"vehicle wet ground");for(auto t:{0,250})c.tick(m,m.car,true,t);auto r=c.tick(m,m.car,true,500);check(r.done&&!r.ok&&near(m.pos,home)&&!m.held,"road vehicle water rejected and restored");}
 {Controller c;Mock m;check(c.begin(m,m.car,m.pos,{0,0,0,0},Mode::Exact,false,0,true),"vehicle exit test");c.tick(m,m.car,true,0);auto n=m.moves;auto r=c.tick(m,ped,true,250);check(r.done&&!r.ok&&!m.held&&same_guid(m.last_frozen,m.car)&&m.moves==n,"exit restores freeze only");}
 {Controller c;Mock m;check(c.begin(m,m.car,m.pos,{0,0,0,0},Mode::Exact,false,0,true),"vehicle disappeared test");m.entity_exists=false;auto n=m.moves;auto r=c.cancel(m);check(r.done&&!r.ok&&m.moves==n&&m.held,"no writes to missing handle");}
 std::cout<<"Teleport landing tests passed\n";
}

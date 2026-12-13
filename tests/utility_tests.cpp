#include "games/gta_vi/natives/vehicle_actions.hpp"
#include <cstdlib>
#include <iostream>
using namespace aurora;using namespace aurora::native;
void check(bool b){if(!b)std::abort();}
struct Mock{Hash hash{};std::array<std::uint64_t,16> args{};unsigned slots{},calls{};};
Error backend(void* p,Hash h,Context& c) noexcept {auto& m=*static_cast<Mock*>(p);m.hash=h;m.slots=c.slots;++m.calls;for(unsigned i=0;i<c.slots;++i)m.args[i]=c.args[i];return Error::ok;}
float as_float(std::uint64_t a){float v{};std::memcpy(&v,&a,4);return v;}
int main(){Mock m;Invoker inv(backend,&m,4);Guid g{123,456};GameSnapshot s{};s.player_valid=s.extras_valid=true;s.max_health=170;s.health=150;
 check(!execute_action(inv,g,{ActionKind::Ragdoll,false},s)&&m.calls==0);s.ragdoll_available=true;
 check(execute_action(inv,g,{ActionKind::Ragdoll,false},s)&&m.hash==ragdoll_anchor.hash&&m.slots==3&&m.args[0]==123&&m.args[1]==456&&m.args[2]==0);
 check(execute_action(inv,g,{ActionKind::Ragdoll,true},s)&&m.args[2]==1);
 check(execute_action(inv,g,{ActionKind::HealthPercent,false,50},s)&&m.hash==player_anchors[1].hash&&m.slots==7&&m.args[2]==85);
 auto n=m.calls;check(!execute_action(inv,g,{ActionKind::HealthPercent,false,0},s));check(!execute_action(inv,g,{ActionKind::HealthPercent,false,NAN},s));check(m.calls==n);
 check(modify_vehicle(inv,g,{VehicleKind::Dirt,false,.75f})&&m.hash==vh(VWash)&&m.slots==3&&as_float(m.args[2])==.75f);
 check(modify_vehicle(inv,g,{VehicleKind::Door,true,5})&&m.hash==vehicle_extra_anchors[0].hash&&m.slots==5&&m.args[2]==5&&m.args[3]==0&&m.args[4]==0);
 check(modify_vehicle(inv,g,{VehicleKind::Door,false,0})&&m.hash==vehicle_extra_anchors[1].hash&&m.slots==4&&m.args[2]==0&&m.args[3]==0);
 check(modify_vehicle(inv,g,{VehicleKind::RestoreEngine})&&m.hash==vehicle_extra_anchors[2].hash&&m.slots==3&&as_float(m.args[2])==1000);
 n=m.calls;check(!modify_vehicle(inv,g,{VehicleKind::Dirt,false,1.1f}));check(!modify_vehicle(inv,g,{VehicleKind::Door,true,6}));check(!modify_vehicle(inv,g,{VehicleKind::Door,true,.5f}));check(!modify_vehicle(inv,{}, {VehicleKind::RestoreEngine}));check(m.calls==n);
 std::cout<<"Utility native ABI and range checks passed\n";}

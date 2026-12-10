#include "natives/vehicle_actions.hpp"
#include "vehicle_catalog.hpp"
#include <cstdlib>
#include <iostream>
using namespace aurora;using namespace aurora::native;
void check(bool v){if(!v)std::abort();}
struct Mock{int calls=0;bool exists=true,ground=true,unfreeze_fault=false;int ownership_calls=0,ownership_fault=0;};
constexpr Guid ped{1,2},vehicle{3,4};constexpr std::uint64_t model=0xA0123456789ABCDEULL;
Error mock(void* user,Hash h,Context& c) noexcept {
 auto& m=*static_cast<Mock*>(user);++m.calls;check(c.tail==4);
 auto set=[&](auto value){std::memcpy(c.result,&value,sizeof(value));};
 if(h==vh(VCurrent)){check(c.slots==3&&c.args[0]==ped.low&&c.args[1]==ped.high&&c.args[2]==0);set(vehicle);return Error::ok;}
 if(h==vh(VCreate)){check(c.slots==14&&c.args[0]==model&&c.args[3]==0xFFFFFFFF00000000ULL&&c.args[7]==0x10100&&c.args[10]==0xBF80000000000000ULL&&c.args[13]==2810);float p[4]{};std::memcpy(p,c.args+4,12);std::memcpy(p+3,c.args+6,4);check(p[0]==1&&p[1]==2&&p[2]==3&&p[3]==90);set(std::uint64_t{0x123456789});return Error::ok;}
 check(c.args[0]==vehicle.low&&c.args[1]==vehicle.high);
 if(h==vh(VExists)){check(c.slots==2);set(m.exists);}
 else if(h==anchors[7].hash){check(c.slots==2);set(model);}
 else if(h==vh(VSpeed)||h==vh(VEngineHealth)||h==vh(VBodyHealth)){check(c.slots==2);set(1.0f);}
 else if(h==vehicle_extra_anchors[3].hash||h==vehicle_extra_anchors[4].hash){++m.ownership_calls;check(c.slots==3);check(h==vehicle_extra_anchors[3].hash?c.args[2]==1:c.args[2]==0);check((m.ownership_calls%2==1)==(h==vehicle_extra_anchors[3].hash));if(m.ownership_fault==m.ownership_calls)return Error::backend_fault;}
 else if(h==vh(VRepair)){check(c.slots==2);}
 else if(h==vh(VWash)||h==vh(VPower)||h==vh(VTopSpeed)){check(c.slots==3);float f=0;std::memcpy(&f,c.args+2,4);check(f==(h==vh(VWash)?0.f:h==vh(VPower)?3.f:40.f));}
 else if(h==vh(VEngine)){check(c.slots==5&&c.args[2]==1&&c.args[3]==1&&c.args[4]==0);}
 else if(h==vh(VLights)){check(c.slots==3&&c.args[2]==2);}
 else if(h==vh(VForward)){check(c.slots==4&&c.args[3]==0);float f=0;std::memcpy(&f,c.args+2,4);check(f==25.f);}
 else if(h==vh(VGround)){check(c.slots==5&&c.args[2]==1&&c.args[3]==0&&c.args[4]==0);set(m.ground);}
 else if(h==vh(VUnfreeze)){check(c.slots==3&&c.args[2]==0);if(m.unfreeze_fault)return Error::backend_fault;}
 else if(h==player_anchors[2].hash||h==vh(VStrong)||h==vh(VTyres)||h==vh(VDamage)){check(c.slots==3);check(c.args[2]==(h==vh(VTyres)||h==vh(VDamage)?0:1));}
 else if(h==vh(VGravity)||h==vh(VHandbrake)||h==vh(VCloseDoors)){check(c.slots==3&&c.args[2]==1);}
 else return Error::unknown_hash;
 return Error::ok;
}
int main(){Mock m;Invoker inv(mock,&m,4);GameSnapshot s{};s.in_vehicle=true;check(read_vehicle(inv,ped,s)&&s.vehicle_valid&&s.vehicle_model==model&&s.vehicle_low==3&&s.vehicle_high==4);check(s.engine_health==1&&s.body_health==1&&s.vehicle_speed==1);
 check(modify_vehicle(inv,vehicle,{VehicleKind::Repair}));check(modify_vehicle(inv,vehicle,{VehicleKind::Wash}));check(modify_vehicle(inv,vehicle,{VehicleKind::Engine,true}));check(modify_vehicle(inv,vehicle,{VehicleKind::Lights,false,2}));check(modify_vehicle(inv,vehicle,{VehicleKind::Speed,false,25}));check(modify_vehicle(inv,vehicle,{VehicleKind::Ground}));check(modify_vehicle(inv,vehicle,{VehicleKind::Protection,true}));check(modify_vehicle(inv,vehicle,{VehicleKind::Power,false,3}));check(modify_vehicle(inv,vehicle,{VehicleKind::TopSpeed,false,40}));check(modify_vehicle(inv,vehicle,{VehicleKind::Gravity,true}));check(modify_vehicle(inv,vehicle,{VehicleKind::Handbrake,true}));check(modify_vehicle(inv,vehicle,{VehicleKind::CloseDoors}));
 check(modify_vehicle(inv,vehicle,{VehicleKind::MarkOwned})&&m.ownership_calls==2);
 m.ownership_calls=0;m.ownership_fault=1;check(!modify_vehicle(inv,vehicle,{VehicleKind::MarkOwned})&&m.ownership_calls==1);
 m.ownership_calls=0;m.ownership_fault=2;check(!modify_vehicle(inv,vehicle,{VehicleKind::MarkOwned})&&m.ownership_calls==2);
 m.ownership_calls=0;m.ownership_fault=0;check(!modify_vehicle(inv,{}, {VehicleKind::MarkOwned})&&m.ownership_calls==0);
 // Spawn ownership: validated model first; never touch the flags on an invalid
 // entity, a skipped claim, or before the async result is accepted.
 check(claim_spawn(inv,vehicle,model,true)==SpawnClaim::Sent&&m.ownership_calls==2);
 m.ownership_calls=0;check(claim_spawn(inv,vehicle,model,false)==SpawnClaim::Skipped&&m.ownership_calls==0);
 check(claim_spawn(inv,vehicle,model+1,true)==SpawnClaim::Invalid&&m.ownership_calls==0);
 check(claim_spawn(inv,{},model,true)==SpawnClaim::Invalid&&m.ownership_calls==0);
 m.exists=false;check(claim_spawn(inv,vehicle,model,true)==SpawnClaim::Invalid&&m.ownership_calls==0);m.exists=true;
 m.ownership_fault=1;check(claim_spawn(inv,vehicle,model,true)==SpawnClaim::Failed&&m.ownership_calls==1);
 m.ownership_calls=0;m.ownership_fault=2;check(claim_spawn(inv,vehicle,model,true)==SpawnClaim::Failed&&m.ownership_calls==2);
 m.ownership_calls=0;m.ownership_fault=0;
 auto calls=m.calls;check(!modify_vehicle(inv,vehicle,{VehicleKind::Speed,false,81}));check(!modify_vehicle(inv,vehicle,{VehicleKind::Power,false,NAN}));check(!modify_vehicle(inv,vehicle,{VehicleKind::Lights,false,1.5f}));check(!modify_vehicle(inv,{}, {VehicleKind::Repair}));check(m.calls==calls);
 check(parse_model("0xA0123456789ABCDE")==model);check(parse_model("a0123456789abcde")==model);check(!parse_model("0x"));check(!parse_model("12345678901234567"));check(!parse_model("0000000000000000"));check(!parse_model("123z"));check(!parse_model(std::string_view("1\0a",3)));check(!valid_vehicle_action({VehicleKind::Spawn}));check(valid_vehicle_action({VehicleKind::Spawn,false,0,model}));
 std::uint64_t task_words[8]{};task_words[2]=3ULL<<16;check(!terminal_vehicle_task(task_words));task_words[2]=5ULL<<16;check(terminal_vehicle_task(task_words));task_words[2]=6ULL<<16;check(!terminal_vehicle_task(task_words));auto task=create_vehicle(inv,model,{1,2,3,0},90,2810);check(task&&task.value==0x123456789);check(!create_vehicle(inv,model,{1,2,3,0},90,0));Vec3 out{};check(spawn_position({1,2,3,0},{0,1,0,0},out)&&out.x==1&&out.y==10&&out.z==3.5);check(!spawn_position({1,2,3,0},{0,0,0,0},out));
 auto start=m.calls;check(settle_spawn(inv,vehicle,model,true)==GroundResult::Placed&&m.calls==start+4&&m.ownership_calls==0);
 m.ground=false;start=m.calls;check(settle_spawn(inv,vehicle,model,false)==GroundResult::Retry&&m.calls==start+3&&m.ownership_calls==0);
 m.unfreeze_fault=true;start=m.calls;check(settle_spawn(inv,vehicle,model,true)==GroundResult::Fault&&m.calls==start+3&&m.ownership_calls==0);
 m.unfreeze_fault=false;start=m.calls;check(settle_spawn(inv,vehicle,model+1,true)==GroundResult::Invalid&&m.calls==start+2);
 m.exists=false;start=m.calls;check(settle_spawn(inv,vehicle,model,true)==GroundResult::Invalid&&m.calls==start+1);
 GameSnapshot absent{};absent.in_vehicle=true;check(read_vehicle(inv,ped,absent)&&!absent.vehicle_valid);check(std::size(vehicle_catalog)==327);for(const auto& item:vehicle_catalog)check(item.key&&item.name&&*item.name);
 std::cout<<"Vehicle snapshot, modifiers, 64-bit key parser, async descriptor and position tests passed\n";
}

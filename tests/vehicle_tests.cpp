#include "games/gta_vi/natives/vehicle_actions.hpp"
#include "games/gta_vi/natives/tracker_presets.hpp"
#include "games/gta_vi/catalogues/vehicle_models.hpp"
#include <algorithm>
#include <cstdlib>
#include <iostream>
#include <limits>
using namespace aurora;using namespace aurora::native;
void check_impl(bool v, int line){if(!v){std::cerr<<"FAIL line "<<line<<'\n';std::abort();}}
#define check(value) check_impl((value), __LINE__)
struct Mock{int calls=0;bool exists=true,ground=true,unfreeze_fault=false;int ownership_calls=0,ownership_fault=0,door_calls=0,tyre_calls=0;};
constexpr Guid ped{1,2},vehicle{3,4};constexpr std::uint64_t model=0xA0123456789ABCDEULL;
Error mock(void* user,Hash h,Context& c) noexcept {
 auto& m=*static_cast<Mock*>(user);++m.calls;check(c.tail==4);
 auto set=[&](auto value){std::memcpy(c.result,&value,sizeof(value));};
 if(h==vh(VCurrent)){check(c.slots==3&&c.args[0]==ped.low&&c.args[1]==ped.high&&c.args[2]==0);set(vehicle);return Error::ok;}
 if(h==vh(VCreate)){check(c.slots==14&&c.args[0]==model&&c.args[3]==0xFFFFFFFF00000000ULL&&c.args[7]==0x10100&&c.args[10]==0xBF80000000000000ULL&&c.args[13]==2810);float p[4]{};std::memcpy(p,c.args+4,12);std::memcpy(p+3,c.args+6,4);check(p[0]==1&&p[1]==2&&p[2]==3&&p[3]==90);set(std::uint64_t{0x123456789});return Error::ok;}
 if(h==vehicle_optional_action_anchors[VWander].hash){check(c.slots==7&&c.args[0]==ped.low&&c.args[1]==ped.high&&c.args[2]==vehicle.low&&c.args[3]==vehicle.high&&c.args[5]==786603&&c.args[6]==0);return Error::ok;}
 if(h==vehicle_optional_action_anchors[VClearPedTasks].hash||h==vehicle_optional_action_anchors[VCruiseSpeed].hash||h==vehicle_optional_action_anchors[VDriverAbility].hash||h==vehicle_optional_action_anchors[VDriverAggressiveness].hash){check(c.args[0]==ped.low&&c.args[1]==ped.high);return Error::ok;}
 check(c.args[0]==vehicle.low&&c.args[1]==vehicle.high);
 if(h==vh(VExists)){check(c.slots==2);set(m.exists);}
 else if(h==anchors[7].hash){check(c.slots==2);set(model);}
 else if(h==vh(VSpeed)||h==vh(VEngineHealth)||h==vh(VBodyHealth)){check(c.slots==2);set(1.0f);}
 else if(h==vehicle_extra_anchors[0].hash){check(c.slots==5&&c.args[2]<6&&c.args[3]==0&&c.args[4]==0);++m.door_calls;}
 else if(h==vehicle_extra_anchors[3].hash||h==vehicle_extra_anchors[4].hash){++m.ownership_calls;check(c.slots==3);check(h==vehicle_extra_anchors[3].hash?c.args[2]==1:c.args[2]==0);check((m.ownership_calls%2==1)==(h==vehicle_extra_anchors[3].hash));if(m.ownership_fault==m.ownership_calls)return Error::backend_fault;}
 else if(h==vehicle_extra_anchors[5].hash){check(c.slots==3&&c.args[2]==1);}
 else if(h==vehicle_feature_anchors[VImmobilizerA].hash||h==vehicle_feature_anchors[VImmobilizerB].hash){check(c.slots==3&&c.args[2]==0);}
 else if(h==vehicle_feature_anchors[VFuelSet].hash||h==vehicle_feature_anchors[VFuelMinimum].hash){check(c.slots==3);float f=0;std::memcpy(&f,c.args+2,4);check(f==1.0f || f==0.0f);}
 else if(h==vehicle_feature_anchors[VRemovePart].hash){check(c.slots==3);check(c.args[2] == tracker_slot || std::find(std::begin(tracker_items),std::end(tracker_items),static_cast<std::uint32_t>(c.args[2])) != std::end(tracker_items));}
 else if(h==vh(VRepair)){check(c.slots==2);}
 else if(h==vh(VWash)||h==vh(VPower)||h==vh(VTopSpeed)){check(c.slots==3);float f=0;std::memcpy(&f,c.args+2,4);check(f==(h==vh(VWash)?0.f:h==vh(VPower)?3.f:40.f));}
 else if(h==vh(VEngine)){check(c.slots==5&&c.args[2]==1&&c.args[3]==1&&c.args[4]==0);}
 else if(h==vh(VLights)){check(c.slots==3&&c.args[2]==2);}
 else if(h==vh(VForward)){check(c.slots==4&&c.args[3]==0);float f=0;std::memcpy(&f,c.args+2,4);check(f==25.f || f==16.f);}
 else if(h==vh(VGround)){check(c.slots==5&&c.args[2]==1&&c.args[3]==0&&c.args[4]==0);set(m.ground);}
 else if(h==vh(VUnfreeze)){check(c.slots==3&&c.args[2]==0);if(m.unfreeze_fault)return Error::backend_fault;}
 else if(h==vehicle_physics_anchors[VGetDriver].hash){check(c.slots==3&&c.args[2]==0xFFFFFFFFULL);set(ped);}
 else if(h==vehicle_optional_action_anchors[VGetRotation].hash){check(c.slots==3&&c.args[2]==2);set(Vec3{24.f,12.f,90.f,0.f});}
 else if(h==vehicle_optional_action_anchors[VSetRotation].hash){check(c.slots==6&&c.args[4]==2&&c.args[5]==1);float r[4]{};std::memcpy(r,c.args+2,sizeof(r));check(r[0]==0.f&&r[1]==0.f&&r[2]==90.f);}
 else if(h==vehicle_optional_action_anchors[VFixTyre].hash){check(c.slots==3&&c.args[2]<8);++m.tyre_calls;}
  else if(h==vehicle_physics_anchors[VIsInAir].hash||h==vehicle_physics_anchors[VIsInWater].hash){check(c.slots==2);set(false);}
 else if(h==vehicle_physics_anchors[VApplyForce].hash){check(c.slots==9&&c.args[2]==1&&c.args[5]==0&&c.args[6]==0&&c.args[7]==1&&c.args[8]==0);float force[4]{};std::memcpy(force,c.args+3,sizeof(force));check(force[0]==0&&force[1]==0&&std::abs(force[2]-vehicle_jump_impulse(3.f))<.001f);}
 else if(h==player_anchors[2].hash||h==vh(VStrong)||h==vh(VTyres)||h==vh(VDamage)){check(c.slots==3);check(c.args[2]==(h==vh(VTyres)||h==vh(VDamage)?0:1));}
 else if(h==vh(VGravity)||h==vh(VHandbrake)||h==vh(VCloseDoors)){check(c.slots==3&&c.args[2]==1);}
 else return Error::unknown_hash;
 return Error::ok;
}
struct SpeedMock { int calls=0; bool in=true, exists=true, fault=false; float speed=17.f; };
Error speed_mock(void* user,Hash h,Context& c) noexcept {
    auto& m=*static_cast<SpeedMock*>(user); ++m.calls;
    auto set=[&](auto value){std::memcpy(c.result,&value,sizeof(value));};
    if(h==anchors[8].hash) { set(m.in); return Error::ok; }
    if(h==vh(VCurrent)) { set(vehicle); return Error::ok; }
    if(h==vh(VExists)) { set(m.exists); return Error::ok; }
    if(h==vh(VSpeed)) { if(m.fault)return Error::backend_fault;set(m.speed);return Error::ok; }
    return Error::backend_fault;
}
struct FuelMock {float cap=50.f, level=25.f;bool touch=true, fail=false;unsigned calls=0;};
Error fuel_mock(void* user,Hash h,Context& c) noexcept {
    auto& m=*static_cast<FuelMock*>(user);++m.calls;
    check(h==0x9D3825FF88C2ACF0ULL&&c.slots==4&&c.args[0]==vehicle.low&&c.args[1]==vehicle.high);
    check(c.args[2]%16==0&&c.args[3]%16==0&&c.args[2]!=c.args[3]);
    if(m.fail)return Error::backend_fault;
    auto* cap=reinterpret_cast<float*>(c.args[2]);auto* level=reinterpret_cast<float*>(c.args[3]);
    if(m.touch){cap[0]=m.cap;level[0]=m.level;cap[3]=level[3]=0.f;}
    return Error::ok;
}
int main(){
    FuelMock fuel;Invoker fuel_inv(fuel_mock,&fuel,4);
    check(read_fuel_fraction(fuel_inv,vehicle)==.5f);
    fuel.level=0.f;check(read_fuel_fraction(fuel_inv,vehicle)==0.f);
    fuel.level=50.f;check(read_fuel_fraction(fuel_inv,vehicle)==1.f);
    fuel.level=50.1f;check(read_fuel_fraction(fuel_inv,vehicle)==1.f);
    fuel.level=60.f;check(!read_fuel_fraction(fuel_inv,vehicle));
    fuel.level=25.f;fuel.cap=0;check(!read_fuel_fraction(fuel_inv,vehicle));
    fuel.cap=50;fuel.level=-1;check(!read_fuel_fraction(fuel_inv,vehicle));
    fuel.level=std::numeric_limits<float>::quiet_NaN();check(!read_fuel_fraction(fuel_inv,vehicle));
    fuel.level=25;fuel.touch=false;check(!read_fuel_fraction(fuel_inv,vehicle));
    fuel.touch=true;fuel.fail=true;check(!read_fuel_fraction(fuel_inv,vehicle));
    const auto fuel_calls=fuel.calls;check(!read_fuel_fraction(fuel_inv,{})&&fuel.calls==fuel_calls);
    SpeedMock speed; Invoker speed_inv(speed_mock,&speed,4);
    auto reading=read_speedometer(speed_inv,ped);
    check(reading.player_valid&&reading.in_vehicle&&reading.vehicle_valid&&reading.vehicle_speed==17.f&&reading.ped_low==ped.low&&reading.ped_high==ped.high&&speed.calls==4);
    speed.in=false; speed.calls=0; reading=read_speedometer(speed_inv,ped);
    check(reading.player_valid&&!reading.in_vehicle&&!reading.vehicle_valid&&speed.calls==1);
    speed.in=true; speed.exists=false; speed.calls=0; reading=read_speedometer(speed_inv,ped);
    check(reading.in_vehicle&&!reading.vehicle_valid&&speed.calls==3);
    speed.exists=true; speed.fault=true; reading=read_speedometer(speed_inv,ped);
    check(!reading.vehicle_valid);
    speed.fault=false; speed.speed=-1.f; reading=read_speedometer(speed_inv,ped);
    check(!reading.vehicle_valid);
    speed.speed=0.f; reading=read_speedometer(speed_inv,ped);
    check(reading.vehicle_valid&&reading.vehicle_speed==0.f);
 check(std::size(tracker_data::kTrackerPresets)==584);
 check(std::size(tracker_data::kCleanPresets)==2701);
 check(vehicle_physics_anchors[VApplyForce].hash==0xACCB24C8CE258313ULL&&vehicle_physics_anchors[VApplyForce].rva==0x03C057C0);
 check(vehicle_physics_anchors[VIsInAir].hash==0xB68DFF497791C813ULL&&vehicle_physics_anchors[VIsInAir].rva==0x03C0DED0);
 check(vehicle_physics_anchors[VIsInWater].hash==0x53BB98DC221A3EDAULL&&vehicle_physics_anchors[VIsInWater].rva==0x03C0E0A0);
 check(vehicle_physics_anchors[VGetUpright].hash==0xAE9F3C41A9C67419ULL&&vehicle_physics_anchors[VGetUpright].rva==0x03C0AA40);
 check(vehicle_physics_anchors[VGetDriver].hash==0x8F49AC9944BF22DDULL&&vehicle_physics_anchors[VGetDriver].rva==0x04A85110);
 check(vehicle_optional_action_anchors[VGetRotation].hash==0x3CD34B701F635079ULL&&vehicle_optional_action_anchors[VGetRotation].rva==0x03C0A7B0);
 check(vehicle_optional_action_anchors[VSetRotation].hash==0x0121BBE16337CEB2ULL&&vehicle_optional_action_anchors[VSetRotation].rva==0x03C14D00);
 check(vehicle_optional_action_anchors[VFixTyre].hash==0xE96DF8FD94B93678ULL&&vehicle_optional_action_anchors[VFixTyre].rva==0x04A94CE0);
 check(vehicle_optional_action_anchors[VWander].hash==0x62CC82FFB7FEBD6AULL&&vehicle_optional_action_anchors[VWander].rva==0x044C9430);
 check(std::is_sorted(std::begin(tracker_data::kTrackerPresets),std::end(tracker_data::kTrackerPresets)));
 check(std::is_sorted(std::begin(tracker_data::kCleanPresets),std::end(tracker_data::kCleanPresets)));
 for(auto preset:tracker_data::kTrackerPresets) check(!std::binary_search(std::begin(tracker_data::kCleanPresets),std::end(tracker_data::kCleanPresets),preset));
 Mock m;Invoker inv(mock,&m,4);GameSnapshot s{};s.in_vehicle=true;check(read_vehicle(inv,ped,s)&&s.vehicle_valid&&s.vehicle_model==model&&s.vehicle_low==3&&s.vehicle_high==4);check(s.engine_health==1&&s.body_health==1&&s.vehicle_speed==1);
 check(modify_vehicle(inv,vehicle,{VehicleKind::Repair}));check(modify_vehicle(inv,vehicle,{VehicleKind::Wash}));check(modify_vehicle(inv,vehicle,{VehicleKind::Engine,true}));check(modify_vehicle(inv,vehicle,{VehicleKind::Lights,false,2}));check(modify_vehicle(inv,vehicle,{VehicleKind::Speed,false,25}));check(modify_vehicle(inv,vehicle,{VehicleKind::SpeedBoost}));check(modify_vehicle(inv,vehicle,{VehicleKind::Ground}));check(modify_vehicle(inv,vehicle,{VehicleKind::Protection,true}));check(modify_vehicle(inv,vehicle,{VehicleKind::Power,false,3}));check(modify_vehicle(inv,vehicle,{VehicleKind::TopSpeed,false,40}));check(modify_vehicle(inv,vehicle,{VehicleKind::Gravity,true}));check(modify_vehicle(inv,vehicle,{VehicleKind::Handbrake,true}));check(modify_vehicle(inv,vehicle,{VehicleKind::CloseDoors}));check(modify_vehicle(inv,vehicle,{VehicleKind::OpenAllDoors})&&m.door_calls==6);check(modify_vehicle(inv,vehicle,{VehicleKind::FlipUpright}));check(modify_vehicle(inv,vehicle,{VehicleKind::FixTyres})&&m.tyre_calls==8);
 check(modify_vehicle(inv,vehicle,{VehicleKind::MarkOwned})&&m.ownership_calls==2);
 check(modify_vehicle(inv,vehicle,{VehicleKind::UnlockNoKey}));
 check(modify_vehicle(inv,vehicle,{VehicleKind::Refuel}));
 check(modify_vehicle(inv,vehicle,{VehicleKind::RemoveTracker}));
 check(apply_vehicle_jump(inv,ped,vehicle,vehicle_catalog[0].key,3.f));
 check(set_vehicle_cruise(inv,ped,vehicle,25.f,true));
 check(set_vehicle_cruise(inv,ped,vehicle,25.f,false));
 check(!set_vehicle_cruise(inv,Guid{5,6},vehicle,25.f,true));
 check(valid_vehicle_action({VehicleKind::InfiniteFuel,true}));
 check(valid_vehicle_action({VehicleKind::NoKeyOnSpawn,true}));
 check(valid_vehicle_action({VehicleKind::NoTrackerOnSpawn,true}));
 check(valid_vehicle_action({VehicleKind::Grip,true,2.f}));
 check(valid_vehicle_action({VehicleKind::Jump,false,3.f}));
 check(valid_vehicle_action({VehicleKind::PresetNext}));
 check(valid_vehicle_action({VehicleKind::PresetPrevious}));
 check(valid_vehicle_action({VehicleKind::FlipUpright}));
 check(valid_vehicle_action({VehicleKind::FixTyres}));
 check(valid_vehicle_action({VehicleKind::OpenAllDoors}));
 check(valid_vehicle_action({VehicleKind::SpeedBoost}));
 check(valid_vehicle_action({VehicleKind::Cruise,true,25.f}));
 check(valid_vehicle_action({VehicleKind::NeonChannels,false,0.f,0x0f}));
 check(valid_vehicle_action({VehicleKind::NeonColour,false,0.f,0x00ff80a0}));
 check(!valid_vehicle_action({VehicleKind::NeonChannels,false,0.f,0x10}));
 check(!valid_vehicle_action({VehicleKind::NeonColour,false,0.f,0x01000000}));
 check(!valid_vehicle_action({VehicleKind::Cruise,true,60.f}));
 check(!valid_vehicle_action({VehicleKind::Grip,true,5.1f}));
 check(!valid_vehicle_action({VehicleKind::Jump,false,0.f}));
 check(std::abs(vehicle_jump_impulse(3.f)-std::sqrt(2.f*9.81f*3.f))<.001f);
 check(vehicle_jump_impulse(11.f)==0.f);
 check(std::abs(vehicle_grip_delta(3.f,20.f,.05f)-.981f)<.001f);
 check(vehicle_grip_delta(3.f,20.f,.2f)==0.f);
 std::uint32_t picked=0;
 const std::vector<std::uint32_t> presets{0x526BC3A0u,0x100u,0x200u,0x6459677Bu,0x300u};
 check(select_vehicle_preset(presets,0x200u));
 check(!select_vehicle_preset(presets,0x526BC3A0u));
 check(!select_vehicle_preset(presets,0x999u));
 check(!select_vehicle_preset(presets,0));
 check(valid_vehicle_action({VehicleKind::InspectPresets}));
 VehicleAction select{VehicleKind::PresetSelect};select.model=0x200;check(valid_vehicle_action(select));select.model=0x100000000ULL;check(!valid_vehicle_action(select));
 check(cycle_vehicle_preset(presets,0,true,picked)&&picked==0x100u);
 check(cycle_vehicle_preset(presets,0x100u,true,picked)&&picked==0x200u);
 check(cycle_vehicle_preset(presets,0x200u,true,picked)&&picked==0x300u);
 check(cycle_vehicle_preset(presets,0x100u,false,picked)&&picked==0x300u);
 check(cycle_vehicle_preset(presets,0,false,picked)&&picked==0x300u);
 check(!cycle_vehicle_preset({0x526BC3A0u,0x6459677Bu,0x691E2C3Bu},0,true,picked));
 check(road_vehicle_model(vehicle_catalog[0].key));
 for(const auto& model_item:vehicle_catalog) {
   if(model_item.category==VehicleClass::Boats || model_item.category==VehicleClass::Helicopters ||
      model_item.category==VehicleClass::Planes || model_item.category==VehicleClass::Trailers ||
      model_item.category==VehicleClass::Trains) check(!road_vehicle_model(model_item.key));
 }
 m.ownership_calls=0;m.ownership_fault=1;check(!modify_vehicle(inv,vehicle,{VehicleKind::MarkOwned})&&m.ownership_calls==1);
 m.ownership_calls=0;m.ownership_fault=2;check(!modify_vehicle(inv,vehicle,{VehicleKind::MarkOwned})&&m.ownership_calls==2);
 m.ownership_calls=0;m.ownership_fault=0;check(!modify_vehicle(inv,{}, {VehicleKind::MarkOwned})&&m.ownership_calls==0);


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
 std::cout<<"Vehicle snapshot, modifiers, physics, tyre, recovery, AI cruise and model guards, 64-bit key parser, async descriptor and position tests passed\n";
}

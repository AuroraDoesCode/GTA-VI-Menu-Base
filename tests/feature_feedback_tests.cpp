#include "games/gta_vi/natives/player_actions.hpp"
#include "games/gta_vi/natives/vehicle_actions.hpp"
#include <cassert>
using namespace aurora;
using namespace aurora::native;
using feedback::Verification;
struct Readback {bool unavailable=false,visible=true;int hp=100,hour=12,minute=30;float heading=359,engine=1000,body=1000;};
Error dispatch(void* p,Hash h,Context& c) noexcept {
    auto& m=*static_cast<Readback*>(p);
    if(m.unavailable)return Error::unknown_hash;
    auto ret=[&](auto v){std::memcpy(c.result,&v,sizeof(v));};
    if(h==anchors[5].hash)ret(m.hp);
    else if(h==player_anchors[4].hash)ret(m.visible);
    else if(h==anchors[6].hash)ret(m.heading);
    else if(h==extra_player_anchors[14].hash)ret(m.hour);
    else if(h==extra_player_anchors[15].hash)ret(m.minute);
    else if(h==vh(VEngineHealth))ret(m.engine);
    else if(h==vh(VBodyHealth))ret(m.body);
    else return Error::unknown_hash;
    return Error::ok;
}
int main(){
    Readback m;Invoker inv(dispatch,&m,4);Guid ped{1,2};GameSnapshot s{};s.max_health=100;
    assert(feedback::success(feedback::player_success(ActionKind::Heal)));
    assert(!feedback::success(feedback::vi_dispatched(ActionKind::God)));
    assert(!feedback::success("Action dispatched; effect not read back"));
    assert(verify_player_apply(inv,ped,{ActionKind::Heal},s)==Verification::Match);
    m.hp=80;assert(verify_player_apply(inv,ped,{ActionKind::Heal},s)==Verification::Mismatch);
    m.unavailable=true;assert(verify_player_apply(inv,ped,{ActionKind::Heal},s)==Verification::Unavailable);m.unavailable=false;
    assert(verify_player_apply(inv,ped,{ActionKind::God,true},s)==Verification::Unavailable);
    assert(verify_player_apply(inv,ped,{ActionKind::Visible,true},s)==Verification::Match);
    assert(verify_player_apply(inv,ped,{ActionKind::Visible,false},s)==Verification::Mismatch);
    assert(verify_player_apply(inv,ped,{ActionKind::Heading,false,0},s)==Verification::Match);
    assert(verify_player_apply(inv,ped,{ActionKind::SetClock,false,12,30},s)==Verification::Match);
    assert(verify_vehicle_apply(inv,ped,{VehicleKind::Repair})==Verification::Match);
    m.body=800;assert(verify_vehicle_apply(inv,ped,{VehicleKind::Repair})==Verification::Mismatch);
    assert(verify_vehicle_apply(inv,ped,{VehicleKind::RestoreEngine})==Verification::Match);
    m.unavailable=true;assert(verify_vehicle_apply(inv,ped,{VehicleKind::Repair})==Verification::Unavailable);
    assert(verify_vehicle_apply(inv,ped,{VehicleKind::NeonColour})==Verification::Unavailable);
}

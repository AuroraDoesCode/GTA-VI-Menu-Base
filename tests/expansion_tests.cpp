#include "games/gta_vi/natives/vehicle_actions.hpp"
#include <cassert>
#include <iostream>
using namespace aurora; using namespace aurora::native;
struct Mock { unsigned count=0; Hash hash[3]{}; unsigned slots=0; std::uint64_t value=0; bool fail=false; };
Error mock(void* u, Hash h, Context& c) noexcept {
    auto& m=*static_cast<Mock*>(u); m.hash[m.count++ % 3]=h; m.slots=c.slots; m.value=c.args[2];
    return m.fail ? Error::backend_fault : Error::ok;
}
int main() {
    Mock m; Invoker inv(mock,&m,4); Guid g{123,456}; GameSnapshot s{};
    s.player_valid=s.extras_valid=true; s.health=100;s.max_health=170;
    s.player_extra_mask=1u<<16;
    assert(!execute_action(inv,g,{ActionKind::CleanPlayer},s) && m.count==0);
    s.player_extra_mask=3u<<16;
    assert(execute_action(inv,g,{ActionKind::CleanPlayer},s) && m.count==2 && m.slots==2);
    assert(m.hash[0]==extra_player_anchors[16].hash && m.hash[1]==extra_player_anchors[17].hash);
    m.count=0; m.fail=true; assert(!execute_action(inv,g,{ActionKind::CleanPlayer},s) && m.count==1);
    m.fail=false; m.count=0;
    assert(modify_vehicle(inv,g,{VehicleKind::DoorLock,true}) && m.slots==3 && m.value==2);
    assert(modify_vehicle(inv,g,{VehicleKind::DoorLock,false}) && m.value==1);
    assert(valid_action({ActionKind::AutoHeal,true}));
    assert(valid_action({ActionKind::UndoTeleport}));
    assert(valid_action({ActionKind::HoldWeather,true,10}));
    assert(!valid_action({ActionKind::HoldWeather,true,11}));
    assert(!extra_available(1u<<7,ActionKind::HoldWeather));
    assert(extra_available(3u<<7,ActionKind::HoldWeather));
    assert(!valid_action({ActionKind::HoldSpeed,true,0}));
    assert(valid_action({ActionKind::HoldSpeed,false,0}));
    assert(valid_vehicle_action({VehicleKind::AutoProtection,true}));
    std::cout << "Expansion anchor arguments and policy validation passed\n";
}

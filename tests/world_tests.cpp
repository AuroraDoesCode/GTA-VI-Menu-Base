#include "games/gta_vi/natives/vehicle_actions.hpp"
#include <cstdlib>
#include <iostream>
using namespace aurora;
using namespace aurora::native;
void check(bool ok) { if (!ok) std::abort(); }
struct Mock {
    int count = 0, fail_at = 0;
    Hash last{};
    int slots = 0;
    std::array<std::uint64_t, 8> args{};
};
Error backend(void* ptr, Hash hash, Context& ctx) noexcept {
    auto& m = *static_cast<Mock*>(ptr);
    ++m.count; m.last = hash; m.slots = ctx.slots;
    for (int i = 0; i < ctx.slots; ++i) m.args[i] = ctx.args[i];
    if (m.count == m.fail_at) return Error::backend_fault;
    if (hash == extra_player_anchors[11].hash) {
        check(ctx.slots == 3 && ctx.args[2] < 6);
        float maximum = ctx.args[2] == 0 ? 50.f : 0.f;
        std::memcpy(ctx.result, &maximum, sizeof(maximum));
    }
    if (hash == extra_player_anchors[12].hash) {
        float value; std::memcpy(&value, ctx.args + 2, 4);
        check(ctx.slots == 4 && value == 50.f && ctx.args[3] == 0);
    }
    return Error::ok;
}
int main() {
    Mock m; Invoker inv(backend, &m, 4); Guid ped{123,456};
    GameSnapshot s{}; s.player_valid = s.extras_valid = true; s.health = 100; s.max_health = 170;
    check(!execute_action(inv,ped,{ActionKind::SetClock,false,12,30},s) && m.count == 0);
    s.player_extra_mask = 0xffff;
    check(execute_action(inv,ped,{ActionKind::SetClock,false,12,30},s));
    check(m.last == extra_player_anchors[5].hash && m.slots == 4 && m.args[0] == 12 && m.args[1] == 30 && m.args[2] == 0 && m.args[3] == 0);
    check(execute_action(inv,ped,{ActionKind::PauseClock,true},s) && m.slots == 2 && m.args[0] == 1 && m.args[1] == 0);
    check(execute_action(inv,ped,{ActionKind::SetWeather,false,10},s) && m.slots == 7 && m.args[0] == joaat("hurricane") && m.args[1] == 1 && m.args[2] == 0 && m.args[3] == 1 && m.args[4] == 0 && m.args[5] == 0 && m.args[6] == 0);
    check(execute_action(inv,ped,{ActionKind::ResetWeather},s) && m.slots == 0);
    check(execute_action(inv,ped,{ActionKind::SetRain,false,.5f},s) && m.slots == 1);
    check(execute_action(inv,ped,{ActionKind::TimeScale,false,.25f},s) && m.slots == 1);
    int start = m.count;
    for (auto a : {PlayerAction{ActionKind::SetClock,false,24,0}, {ActionKind::SetClock,false,12,60}, {ActionKind::SetWeather,false,11}, {ActionKind::SetWeather,false,1.5f}, {ActionKind::TimeScale,false,NAN}, {ActionKind::SetRain,false,1.1f}})
        check(!execute_action(inv,ped,a,s));
    check(m.count == start);
    s.in_vehicle = true; check(!execute_action(inv,ped,{ActionKind::FreezePlayer,true},s)); s.in_vehicle = false;
    check(execute_action(inv,ped,{ActionKind::FreezePlayer,false},s) && m.slots == 3 && m.args[2] == 0);
    start = m.count; check(execute_action(inv,ped,{ActionKind::RestoreVitals},s) && m.count == start + 8);
    s.player_extra_mask &= ~(1u << 12); start = m.count;
    check(!execute_action(inv,ped,{ActionKind::RestoreVitals},s) && m.count == start);
    s.player_extra_mask = 0xffff; m.fail_at = m.count + 3; start = m.count;
    check(!execute_action(inv,ped,{ActionKind::RestoreVitals},s) && m.count == start + 3);
    m.fail_at = 0; start = m.count;
    check(modify_vehicle(inv,ped,{VehicleKind::MaxPerformance}) && m.count == start + 7);
    m.fail_at = m.count + 2; start = m.count;
    check(!modify_vehicle(inv,ped,{VehicleKind::MaxPerformance}) && m.count == start + 2);
    std::cout << "World actions, vitals, freeze and performance preset tests passed\n";
}

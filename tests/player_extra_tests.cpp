#include "games/gta_vi/natives/player_actions.hpp"
#include <iostream>
#include <cstdlib>
using namespace aurora;
using namespace aurora::native;
void check(bool v) { if (!v) std::abort(); }
struct Mock { Hash h{}; std::array<std::uint64_t, 8> a{}; unsigned calls{}, slots{}; bool fail = false; };
Error backend(void* data, Hash h, Context& c) noexcept {
    auto& m = *static_cast<Mock*>(data);
    m.h = h;
    ++m.calls;
    m.slots = c.slots;
    for (int i = 0; i < c.slots; ++i) m.a[i] = c.args[i];
    return m.fail ? Error::backend_fault : Error::ok;
}
int main() {
    Mock m;
    Invoker inv(backend, &m, 4);
    Guid g{123, 456};
    GameSnapshot s{};
    s.player_valid = s.extras_valid = true;
    s.health = s.max_health = 170;
    check(!execute_action(inv, g, {ActionKind::InfiniteAmmo, true}, s) && m.calls == 0);
    s.player_extra_mask = 31;
    check(execute_action(inv, g, {ActionKind::InfiniteAmmo, true}, s) &&
          m.h == extra_player_anchors[2].hash && m.slots == 3 &&
          m.a[0] == 123 && m.a[1] == 456 && m.a[2] == 1);
    check(execute_action(inv, g, {ActionKind::InfiniteAmmo, false}, s) && m.a[2] == 0);
    check(execute_action(inv, g, {ActionKind::RefillAmmo}, s) && m.slots == 2);
    check(execute_action(inv, g, {ActionKind::Seatbelt, true}, s) && m.a[2] == 1);
    check(execute_action(inv, g, {ActionKind::Heading, false, 180}, s) && m.slots == 3);
    s.in_vehicle = true;
    auto n = m.calls;
    check(!execute_action(inv, g, {ActionKind::Heading, false, 180}, s) && m.calls == n);
    s.in_vehicle = false;
    check(!execute_action(inv, g, {ActionKind::Heading, false, NAN}, s));
    check(extra_index(ActionKind::PerfectAccuracy) == 19);
    check(extra_index(ActionKind::RefillAmmo) == 3);
    m.fail = true;
    check(!execute_action(inv, g, {ActionKind::RefillAmmo}, s));
    std::cout << "Extra player native ABI and validation checks passed\n";
}

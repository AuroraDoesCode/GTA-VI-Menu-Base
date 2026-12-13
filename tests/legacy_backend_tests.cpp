#include "games/gta_v_legacy/backend.hpp"
#include <cstdlib>
#include <iostream>
#include <string_view>
#include <thread>

using namespace aurora;
namespace {
unsigned checks = 0;
void check(bool value, const char* description) {
    ++checks;
    if (!value) { std::cerr << description << '\n'; std::abort(); }
}
void unavailable(const GamePort& port) {
    const auto s = port.snapshot();
    check(!s.calls_enabled && !s.writes_enabled && !s.result_valid, "call and write readiness");
    check(!s.player_valid && !s.extras_valid && !s.clock_valid, "sample validity");
    check(!s.vehicle_valid && !s.vehicle_controls && !s.spawn_available && !s.spawn_busy, "vehicle readiness");
    check(!s.wanted_cap_available && !s.wanted_score_available && !s.police_reports_available && !s.ragdoll_available, "player extras unavailable");
    check(!s.vehicle_doors_available && !s.vehicle_engine_restore_available && !s.vehicle_ownership_available && !s.vehicle_lock_available, "vehicle extras unavailable");
    check(!s.action_completed && !s.action_failed && !s.vehicle_completed && !s.vehicle_failed, "no fabricated action counters");
    check(!s.ticks && !s.sample_age_ms, "no fabricated gameplay samples");
    const auto stats = port.stats_snapshot();
    check(!stats.available && !stats.busy && !stats.valid && !stats.partial && !stats.count, "stats unavailable");
    check(port.identity().target == GameTarget::GtaVLegacy && port.identity().backend == BackendKind::Preview, "preview identity");
    for (auto key : {"player.read", "player.health", "player.write", "vehicle.read", "vehicle.write", "vehicle.spawn", "vehicle.ownership", "world.clock", "stats.editor"})
        check(!supports(&port, key), key);
    for (auto key : {"ui", "g_imgui", "g_draw", "menu", "scheduler", "config", "g_natives"})
        check(supports(&port, key), key);
}
void rejected(GamePort& port) {
    check(!port.request_mission_hash(), "mission request unavailable");
    for (int i = 0; i <= static_cast<int>(ActionKind::HoldSpeed); ++i)
        check(!port.request_player_action({static_cast<ActionKind>(i)}), "player request unavailable");
    for (int i = 0; i <= static_cast<int>(VehicleKind::NoTrackerOnSpawn); ++i)
        check(!port.request_vehicle_action({static_cast<VehicleKind>(i)}), "vehicle request unavailable");
    for (auto op : {StatOperation::Find, StatOperation::Read, StatOperation::Write})
        check(!port.request_stat({op}), "stat request unavailable");
}
}
int main() {
    legacy::Backend backend;
    GamePort& port = backend;
    unavailable(port);
    rejected(port);
    backend.publish("Test diagnostic publication", 6593);
    check(port.snapshot().native_count == 6593, "preserve diagnostic count");
    check(std::string_view(port.snapshot().status) == "Test diagnostic publication", "preserve diagnostic message");
    check(std::string_view(port.stats_snapshot().status) == "Stats backend unavailable on Legacy", "edition-specific stats status");
    unavailable(port);
    rejected(port);
    backend.publish(nullptr, 0);
    check(std::string_view(port.snapshot().status) == "Legacy diagnostic status unavailable", "null status fallback");
    backend.publish("Second diagnostic publication", 17);
    backend.stop();
    backend.publish("Late diagnostic publication", 6593);
    backend.stop();
    check(std::string_view(port.snapshot().status) == "Legacy backend stopped by host", "stop is terminal and idempotent");
    check(!port.snapshot().native_count, "clear diagnostic count on stop");
    check(std::string_view(port.stats_snapshot().status) == "Legacy backend stopped", "stopped stats status");
    unavailable(port);
    rejected(port);

    legacy::Backend concurrent;
    std::thread publisher([&] { for (int i = 0; i < 1000; ++i) concurrent.publish("Concurrent diagnostic", 7); });
    std::thread stopper([&] { concurrent.stop(); });
    publisher.join();
    stopper.join();
    check(std::string_view(concurrent.snapshot().status) == "Legacy backend stopped by host", "concurrent publication cannot revive stopped backend");
    unavailable(concurrent);
    std::cout << "Legacy application backend: " << checks << " checks passed\n";
}

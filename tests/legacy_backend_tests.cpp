#include "games/gta_v_legacy/backend.hpp"
#include <array>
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
    for (int i = 0; i <= static_cast<int>(VehicleKind::AutoProtection); ++i)
        check(!port.request_vehicle_action({static_cast<VehicleKind>(i)}), "vehicle request unavailable");
    for (auto op : {StatOperation::Find, StatOperation::Read, StatOperation::Write})
        check(!port.request_stat({op}), "stat request unavailable");
}

class MockLegacyNatives final : public enhanced::NativePort {
  public:
    bool online = false, unknown_session = false, switching = false, in_vehicle = false, driver = true, refuse_writes = false;
    std::int32_t ped = 100, health = 150, wanted = 2, hour = 12, minute = 30;
    bool god = false, visible = true;
    float heading = 90.f, engine = 500.f, body = 600.f, dirt = 5.f;
    unsigned writes = 0;

    std::uint64_t registered_count() const noexcept override { return 6593; }
    std::optional<enhanced::Cells> invoke(std::uint64_t native_hash,
        std::initializer_list<std::uint64_t> args, unsigned result_cells) noexcept override {
        using namespace enhanced;
        const auto arg = args.begin();
        const auto integer_result = [](std::int32_t value) { return Cells{int_cell(value), 0, 0}; };
        const auto float_result = [](float value) { return Cells{float_cell(value), 0, 0}; };
        if (native_hash == hash::network_game || native_hash == hash::network_session || native_hash == hash::network_in_session || native_hash == hash::network_started) {
            if (unknown_session) return {};
            return integer_result(online ? 1 : 0);
        }
        if (native_hash == hash::switching) return integer_result(switching ? 1 : 0);
        if (native_hash == hash::player_id) return integer_result(0);
        if (native_hash == hash::ped_id) return integer_result(ped);
        if (native_hash == hash::playing || native_hash == hash::exists || native_hash == hash::is_player || native_hash == hash::is_vehicle)
            return integer_result(1);
        if (native_hash == hash::dead) return integer_result(0);
        if (native_hash == hash::health) return integer_result(health);
        if (native_hash == hash::max_health) return integer_result(200);
        if (native_hash == hash::model) return integer_result(1234);
        if (native_hash == hash::wanted) return integer_result(wanted);
        if (native_hash == hash::frame || native_hash == hash::timer) return integer_result(1000);
        if (native_hash == hash::visible) return integer_result(visible ? 1 : 0);
        if (native_hash == hash::invincible) return integer_result(god ? 1 : 0);
        if (native_hash == hash::in_vehicle) return integer_result(in_vehicle ? 1 : 0);
        if (native_hash == hash::coords) {
            if (result_cells != 3) return {};
            return Cells{float_cell(1.f), float_cell(2.f), float_cell(3.f)};
        }
        if (native_hash == hash::heading) return float_result(heading);
        if (native_hash == hash::hour) return integer_result(hour);
        if (native_hash == hash::minute) return integer_result(minute);
        if (native_hash == hash::vehicle) return integer_result(20);
        if (native_hash == hash::driver) return integer_result(driver ? ped : 11);
        if (native_hash == hash::speed) return float_result(12.f);
        if (native_hash == hash::engine) return float_result(engine);
        if (native_hash == hash::body) return float_result(body);
        if (native_hash == hash::dirt) return float_result(dirt);

        ++writes;
        if (refuse_writes) return {};
        if (native_hash == hash::set_health) {
            if (args.size() != 4) return {};
            health = as_int(arg[1]);
        } else if (native_hash == hash::set_invincible) {
            god = arg[1] != 0;
        } else if (native_hash == hash::set_visible) {
            visible = arg[1] != 0;
        } else if (native_hash == hash::clear_wanted) {
            wanted = 0;
        } else if (native_hash == hash::set_heading) {
            heading = as_float(arg[1]);
        } else if (native_hash == hash::set_clock) {
            hour = as_int(arg[0]); minute = as_int(arg[1]);
        } else if (native_hash == hash::fix) {
            engine = 1000.f; body = 1000.f;
        } else if (native_hash == hash::set_dirt) {
            dirt = as_float(arg[1]);
        } else {
            return {};
        }
        return integer_result(0);
    }
};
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

    // Exercise the complete Legacy bridge contract against a deterministic native provider.
    MockLegacyNatives natives;
    legacy::Backend live;
    check(live.identity().backend == BackendKind::Preview, "Legacy starts in preview mode");
    live.start(true, legacy::Mode::ReadOnly);
    check(live.identity().backend == BackendKind::Native, "attached Legacy backend identifies as native");
    live.tick(natives);
    auto read_only = live.snapshot();
    check(read_only.player_valid && read_only.calls_enabled && !read_only.writes_enabled, "read-only mode samples player");
    check(read_only.native_count == 6593 && read_only.health == 150 && read_only.x == 1 && read_only.y == 2 && read_only.z == 3,
          "Legacy bridge publishes native-backed player sample");
    check(!live.request_player_action({ActionKind::Heal}) && natives.writes == 0, "read-only mode refuses writes");

    live.start(true, legacy::Mode::Player);
    live.tick(natives);
    check(live.snapshot().writes_enabled, "player mode enables supported offline actions");
    check(live.request_player_action({ActionKind::Heal}), "player action accepted from fresh Legacy sample");
    live.tick(natives);
    check(natives.health == 200 && live.snapshot().action_completed == 1, "heal dispatches and verifies readback through Legacy port");
    check(live.request_player_action({ActionKind::God, true}), "god action queued");
    live.tick(natives);
    check(natives.god, "god action reaches native port");
    check(live.request_player_action({ActionKind::Visible, false}), "visibility action queued");
    live.tick(natives);
    check(!natives.visible, "visibility action reaches native port");
    check(live.request_player_action({ActionKind::ClearWanted}), "wanted action queued");
    live.tick(natives);
    check(natives.wanted == 0, "wanted action reaches native port");
    check(live.request_player_action({ActionKind::SetClock, false, 17, 22}), "clock action queued");
    live.tick(natives);
    check(natives.hour == 17 && natives.minute == 22, "clock action reaches native port");

    live.start(true, legacy::Mode::Vehicle);
    natives.in_vehicle = true;
    live.tick(natives);
    check(live.snapshot().vehicle_valid && live.snapshot().vehicle_controls,
          "Legacy vehicle sample validates the local driver");
    check(live.request_vehicle_action({VehicleKind::Repair}), "driver repair action queued");
    live.tick(natives);
    check(natives.engine == 1000.f && natives.body == 1000.f && live.snapshot().vehicle_completed == 1,
          "driver repair dispatches and verifies readback");
    check(live.request_vehicle_action({VehicleKind::Wash}), "driver wash action queued");
    live.tick(natives);
    check(natives.dirt == 0.f, "driver wash dispatches through Legacy port");
    check(live.request_vehicle_action({VehicleKind::Dirt, 0, 7.5f}), "driver dirt action queued");
    live.tick(natives);
    check(natives.dirt == 7.5f, "driver dirt setting dispatches through Legacy port");
    natives.in_vehicle = false;
    live.start(true, legacy::Mode::Player);
    live.tick(natives);

    check(live.request_player_action({ActionKind::Heal}), "action queued before online transition");
    natives.online = true;
    const auto writes_before_online = natives.writes;
    live.tick(natives);
    check(!live.snapshot().player_valid && natives.writes == writes_before_online, "Legacy bridge blocks writes when session becomes active");
    check(!live.request_player_action({ActionKind::Heal}), "invalid online sample rejects new actions");
    natives.online = false;
    natives.unknown_session = true;
    live.tick(natives);
    check(!live.snapshot().player_valid, "unknown session state blocks gameplay");
    natives.unknown_session = false;
    live.tick(natives);
    check(live.snapshot().player_valid, "Legacy backend resumes after offline session is confirmed");

    check(live.request_player_action({ActionKind::Heal}), "queue action before player identity change");
    natives.ped = 101;
    const auto writes_before_identity_change = natives.writes;
    live.tick(natives);
    check(natives.writes == writes_before_identity_change, "player identity change invalidates queued action");
    live.stop("Test stop");
    check(!live.snapshot().player_valid && !live.request_player_action({ActionKind::Heal}), "stop disables Legacy native bridge");

    std::cout << "Legacy application backend: " << checks << " checks passed\n";
}

#include "games/rdr2/backend.hpp"
#include "games/rdr2/entry.hpp"
#include "core/host_profile.hpp"
#include <cstdlib>
#include <iostream>
#include <string_view>
using namespace aurora;
void check(bool ok) { if (!ok) std::abort(); }
int main() {
    rdr2::Backend b;
    check(!b.started());
    check(b.identity().target == GameTarget::Rdr2 && b.identity().backend == BackendKind::Preview && !b.identity().build);
    b.start(); b.start(); check(b.started());
    check(std::string_view(b.snapshot().status).find("ready") != std::string_view::npos);
    auto s = b.snapshot();
    check(!s.calls_enabled && !s.player_valid && !s.writes_enabled && !s.vehicle_controls && !s.vehicle_valid && !s.spawn_available && !s.clock_valid && !s.scenario_playback_available && !s.native_count);
    for (auto key : {"player.read", "player.write", "vehicle.read", "vehicle.write", "vehicle.spawn", "world.clock", "stats.editor", "g_natives"}) check(!supports(&b,key));
    for (auto key : {"ui", "menu", "scheduler", "config"}) check(supports(&b,key));
    check(!b.request_player_action({ActionKind::Heal}));
    check(!b.request_vehicle_action({VehicleKind::Spawn}));
    check(!b.request_animation_action({}));
    check(!b.request_weapon_grant(1));
    check(!b.request_mission_hash());
    check(!b.request_stat({StatOperation::Write}));
    b.stop(); b.stop(); check(!b.started());
    check(std::string_view(b.snapshot().status).find("stopped") != std::string_view::npos);
    check(std::wstring_view(host_profile::profile(GameTarget::Rdr2).directory) == L"AuroraRDR2");
    initialise_rdr2_game_bridge("preview", nullptr);
    check(rdr2_game_bridge().identity().target == GameTarget::Rdr2);
    check(std::string_view(rdr2_game_bridge().snapshot().status).find("ready") != std::string_view::npos);
    stop_rdr2_game_bridge();
    check(std::string_view(rdr2_game_bridge().snapshot().status).find("stopped") != std::string_view::npos);
    initialise_rdr2_game_bridge("composition-ui", nullptr);
    auto& port = rdr2_game_bridge();
    check(&rdr2_backend() == &port);
    check(std::string_view(port.snapshot().status).find("composition") != std::string_view::npos);
    check(port.identity().backend == BackendKind::Preview);
    check(supports(&port, "g_imgui") && supports(&port, "g_draw"));
    check(!supports(&port, "g_natives") && !supports(&port, "player.write"));
    check(!port.request_player_action({ActionKind::Heal}));
    check(!port.request_vehicle_action({VehicleKind::Spawn}));
    check(!port.snapshot().calls_enabled && !port.snapshot().writes_enabled);
    check(host_profile::profile(GameTarget::Rdr2).composition_only);
    check(std::wstring_view(host_profile::profile(GameTarget::Rdr2).window_class) == L"AuroraRDR2.Composition");
    stop_rdr2_game_bridge();
    check(std::string_view(port.snapshot().status).find("stopped") != std::string_view::npos);
    std::cout << "RDR2 backend isolation, lifecycle and capability tests passed\n";
}

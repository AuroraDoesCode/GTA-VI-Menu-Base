#include "core/host_profile.hpp"
#include "games/preview_backend.hpp"
#include <cstdlib>
#include <iostream>
using namespace aurora;
using namespace aurora::host_profile;
void check(bool ok) { if (!ok) std::abort(); }
int main() {
    using T = GameTarget;
    check(matches_host(T::GtaVI, L"darner.exe", L"Americas | Darner"));
    check(matches_host(T::GtaVI, L"another.exe", L"americas | custom"));
    check(!matches_host(T::GtaVI, L"GTA5.exe", L"Americas | Fake"));
    check(!matches_host(T::GtaVI, L"GTA5_Enhanced.exe", L"Americas | Fake"));
    check(matches_host(T::GtaVLegacy, L"GTA5.EXE", L"Grand Theft Auto V"));
    check(matches_host(T::GtaVEnhanced, L"GTA5_Enhanced.exe", L"Grand Theft Auto V Enhanced"));
    check(!matches_host(T::GtaVLegacy, L"GTA5_Enhanced.exe", L"Grand Theft Auto V"));
    check(!matches_host(T::GtaVEnhanced, L"GTA5.exe", L"Grand Theft Auto V"));
    check(!matches_host(T::GtaVLegacy, L"GTA5.exe", L"Grand Theft Auto VI"));
    check(!matches_host(T::GtaVEnhanced, L"GTA5_Enhanced.exe", L"Americas | Darner"));
    check(!matches_host(T::Unknown, L"GTA5.exe", L"Grand Theft Auto V"));
    check(!matches_host(T::GtaVI, L"", L"Americas |"));
    check(detect_host(L"RDR2.exe", L"Red Dead Redemption 2") == T::Rdr2);
    check(detect_host(L"rdr2.EXE", L"RED DEAD REDEMPTION 2") == T::Rdr2);
    check(detect_host(L"RDR2.exe", L"Americas | Fake") == T::Unknown);
    check(detect_host(L"RDR2.exe", L"Grand Theft Auto V") == T::Unknown);
    check(detect_host(L"PlayRDR2.exe", L"Red Dead Redemption 2") == T::Unknown);
    check(detect_host(L"not-game.exe", L"Red Dead Redemption 2") == T::Unknown);
    check(detect_host(L"RDR2.exe", L"") == T::Unknown);
    check(std::string_view(game_title(T::Rdr2)) == "rdr2");
    check(std::string_view(game_display_name(T::Rdr2)) == "Red Dead Redemption 2");
    check(!is_gta_v(T::Rdr2));
    check(profile(T::GtaVLegacy).composition_only && profile(T::GtaVEnhanced).composition_only);
    check(!profile(T::GtaVI).composition_only);
    check(std::wstring_view(profile(T::GtaVI).directory) == L"AuroraVI");
    check(std::wstring_view(profile(T::GtaVLegacy).directory) != profile(T::GtaVEnhanced).directory);
    for (auto target : {T::GtaVLegacy, T::GtaVEnhanced}) {
        PreviewBackend backend(target);
        auto id = backend.identity();
        check(id.target == target && id.backend == BackendKind::Preview && !id.build);
        auto s = backend.snapshot();
        check(!s.calls_enabled && !s.player_valid && !s.writes_enabled && !s.vehicle_valid && !s.spawn_available);
        check(!backend.request_mission_hash() && !backend.request_player_action({ActionKind::Heal}));
        check(!backend.request_vehicle_action({VehicleKind::Spawn}) && !backend.request_stat({StatOperation::Write}));
        for (auto key : {"ui", "menu", "scheduler", "config"}) check(supports(&backend, key));
        for (auto key : {"player.read", "player.health", "player.write", "vehicle.read", "vehicle.write", "vehicle.spawn", "vehicle.ownership", "world.clock", "stats.editor", "unknown"}) check(!supports(&backend, key));
        check(!backend.stats_snapshot().available);
    }
    check(supports(nullptr, "menu") && !supports(nullptr, "player.read"));
    std::cout << "Four game identities, isolated GTA profiles and fail-closed previews passed\n";
}

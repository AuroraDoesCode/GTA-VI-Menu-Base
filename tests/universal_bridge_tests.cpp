#include "core/game_bridge.hpp"
#include "games/universal_bridge.hpp"
#include "games/gta_vi/entry.hpp"
#include "games/gta_v_enhanced/entry.hpp"
#include "games/gta_v_legacy/entry.hpp"
#include "games/preview_backend.hpp"
#include "games/gta_v_legacy/backend.hpp"
#include "core/host_profile.hpp"
#include <cstdlib>
#include <iostream>
using namespace aurora;
namespace {
int init_calls = 0, stop_calls = 0, access_calls = 0;
int enhanced_init=0, enhanced_stop=0, enhanced_access=0;
PreviewBackend enhanced_mock{GameTarget::GtaVEnhanced};
int legacy_init=0, legacy_stop=0, legacy_access=0;
legacy::Backend legacy_backend;
struct FakeVI final : GamePort {
    GameIdentity identity() const noexcept override { return {GameTarget::GtaVI, BackendKind::Native}; }
    GameSnapshot snapshot() const noexcept override { GameSnapshot s; s.player_valid = true; return s; }
    bool request_mission_hash() noexcept override { return true; }
} fake;
void check(bool ok) { if (!ok) std::abort(); }
void log(const char*) noexcept {}
}
namespace aurora {
GamePort& enhanced_game_bridge() noexcept { ++enhanced_access; return enhanced_mock; }
void initialise_enhanced_game_bridge(const char*, void (*)(const char*) noexcept) noexcept { ++enhanced_init; }
void stop_enhanced_game_bridge() noexcept { ++enhanced_stop; }
GamePort& legacy_game_bridge() noexcept { ++legacy_access; return legacy_backend; }
void initialise_legacy_game_bridge(const char*, void (*)(const char*) noexcept) noexcept { ++legacy_init; }
void stop_legacy_game_bridge() noexcept { ++legacy_stop; legacy_backend.stop(); }
GamePort& vi_game_bridge() noexcept { ++access_calls; return fake; }
void initialise_vi_game_bridge(const char*, void (*)(const char*) noexcept) noexcept { ++init_calls; }
void stop_vi_game_bridge() noexcept { ++stop_calls; }
}
int main(int argc, char** argv) {
    check(argc == 2);
    using T = GameTarget;
    using host_profile::detect_host;
    check(detect_host(L"GTA5.exe", L"Grand Theft Auto V") == T::GtaVLegacy);
    check(detect_host(L"GTA5_Enhanced.EXE", L"Grand Theft Auto V") == T::GtaVEnhanced);
    check(detect_host(L"GTA5.exe", L"Americas | Fake") == T::Unknown);
    check(detect_host(L"GTA5_Enhanced.exe", L"Americas | Fake") == T::Unknown);
    check(detect_host(L"darner.exe", L"Americas | Darner") == T::GtaVI);
    check(detect_host(L"another.exe", L"Americas | custom") == T::GtaVI);
    check(detect_host(L"not-game.exe", L"Grand Theft Auto V") == T::Unknown);
    check(detect_host(L"GTA5.exe", L"Grand Theft Auto V Enhanced") == T::Unknown);
    check(detect_host(L"", L"Americas | Darner") == T::Unknown);
    check(game_bridge().identity().target == T::Unknown);
    check(game_bridge().identity().backend == BackendKind::None);
    check(!game_bridge().request_mission_hash());
    check(!select_game_backend(T::Unknown));
    check(detect_host(L"RDR2.exe", L"Red Dead Redemption 2") == T::Rdr2);
    check(game_bridge().identity().target == T::Unknown);
    initialise_game_bridge("native-vehicle", log); stop_game_bridge();
    check(!init_calls && !stop_calls && !access_calls);
    std::string_view arg = argv[1];
    T target = arg == "legacy" ? T::GtaVLegacy : arg == "enhanced" ? T::GtaVEnhanced : arg == "rdr2" ? T::Rdr2 : T::GtaVI;
    check(select_game_backend(target)); check(select_game_backend(target));
    auto& port = game_bridge();
    check(port.identity().target == target);
    for (T other : {T::GtaVLegacy, T::GtaVEnhanced, T::GtaVI, T::Rdr2})
        if (other != target) check(!select_game_backend(other));
    check(&game_bridge() == &port);
    initialise_game_bridge("native-vehicle", log);
    if (target == T::Rdr2) {
        check(std::string_view(port.snapshot().status).find("ready") != std::string_view::npos);
        check(!supports(&port, "g_natives"));
    }
    stop_game_bridge();
    if (target == T::Rdr2) check(std::string_view(port.snapshot().status).find("stopped") != std::string_view::npos);
    if(target == T::GtaVEnhanced) check(enhanced_init==1 && enhanced_stop==1 && enhanced_access>0);
    else check(!enhanced_init && !enhanced_stop && !enhanced_access);
    if(target == T::GtaVLegacy) check(legacy_init==1 && legacy_stop==1 && legacy_access>0);
    else check(!legacy_init && !legacy_stop && !legacy_access);
    if (target == T::GtaVI) {
        check(init_calls == 1 && stop_calls == 1 && access_calls > 0);
        check(supports(&port, "player.health") && port.request_mission_hash());
    } else {
        check(!init_calls && !stop_calls && !access_calls);
        check(port.identity().backend == BackendKind::Preview);
        check(!supports(&port, "player.health") && !port.request_mission_hash());
        check(!port.request_player_action({ActionKind::Heal}));
        check(!port.request_vehicle_action({VehicleKind::Spawn}));
        check(!port.request_stat({StatOperation::Write}));
    }
    std::cout << "Universal selection and dispatch: " << arg << " passed\n";
}

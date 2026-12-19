#include "core/game_bridge.hpp"
#include "games/universal_bridge.hpp"
#include "games/preview_backend.hpp"
#include "games/gta_vi/entry.hpp"
#include "games/gta_v_enhanced/entry.hpp"
#include "games/gta_v_legacy/entry.hpp"
#include "games/rdr2/entry.hpp"
#include <atomic>
#include <string_view>
#ifdef AURORA_RDR2_LIVE
#include "games/rdr2/live/host.hpp"
#endif
namespace aurora {
namespace {
std::atomic<GameTarget> chosen{GameTarget::Unknown};
class UnknownBackend final : public GamePort {
public:
    GameSnapshot snapshot() const noexcept override { return {}; }
    bool request_mission_hash() noexcept override { return false; }
} unknown;
}
bool select_game_backend(GameTarget target) noexcept {
    if (target != GameTarget::GtaVLegacy && target != GameTarget::GtaVEnhanced && target != GameTarget::GtaVI && target != GameTarget::Rdr2) return false;
    auto expected = GameTarget::Unknown;
    return chosen.compare_exchange_strong(expected, target) || expected == target;
}
GamePort& game_bridge() noexcept {
    switch (chosen.load()) {
    case GameTarget::GtaVLegacy: return legacy_game_bridge();
    case GameTarget::GtaVEnhanced: return enhanced_game_bridge();
    case GameTarget::GtaVI: return vi_game_bridge();
    case GameTarget::Rdr2: return rdr2_game_bridge();
    default: return unknown;
    }
}
void initialise_game_bridge(const char* mode, void (*log)(const char*) noexcept) noexcept {
    const auto target = chosen.load();
    if (target == GameTarget::GtaVI) initialise_vi_game_bridge(mode, log);
    else if (target == GameTarget::GtaVEnhanced) initialise_enhanced_game_bridge(mode, log);
    else if (target == GameTarget::GtaVLegacy) initialise_legacy_game_bridge(mode, log);
    else if (target == GameTarget::Rdr2) {
        initialise_rdr2_game_bridge(mode, log);

        if (mode && std::string_view(mode) == "composition-ui-native") {
#ifdef AURORA_RDR2_LIVE
            set_rdr2_stop_hook(&stop_rdr2_live_provider);
            if (!start_rdr2_live_provider(log) && log) log("RDR2 native-player requested but the live provider could not start; UI only");
#else
            if (log) log("RDR2 native-player requested but this build has no live provider; UI only");
#endif
        }
    }
}
void stop_game_bridge() noexcept {
    if (chosen.load() == GameTarget::GtaVI) stop_vi_game_bridge();
    else if (chosen.load() == GameTarget::GtaVEnhanced) stop_enhanced_game_bridge();
    else if (chosen.load() == GameTarget::GtaVLegacy) stop_legacy_game_bridge();
    else if (chosen.load() == GameTarget::Rdr2) stop_rdr2_game_bridge();
}
}

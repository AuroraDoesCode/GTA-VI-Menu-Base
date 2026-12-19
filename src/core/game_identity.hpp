#pragma once
#include <string_view>

namespace aurora {
enum class GameTarget { Unknown, GtaVLegacy, GtaVEnhanced, GtaVI, Rdr2 };
enum class BackendKind { None, Preview, Native };
struct GameIdentity {
    GameTarget target = GameTarget::Unknown;
    BackendKind backend = BackendKind::None;

    const char* build = nullptr;
};
constexpr const char* game_title(GameTarget target) noexcept {
    switch (target) {
    case GameTarget::GtaVLegacy: case GameTarget::GtaVEnhanced: return "gta_v";
    case GameTarget::GtaVI: return "gta_vi";
    case GameTarget::Rdr2: return "rdr2";
    default: return "unknown";
    }
}
constexpr const char* game_edition(GameTarget target) noexcept {
    switch (target) {
    case GameTarget::GtaVLegacy: return "legacy";
    case GameTarget::GtaVEnhanced: return "enhanced";
    case GameTarget::GtaVI: return "development";
    case GameTarget::Rdr2: return "pc";
    default: return "unknown";
    }
}
constexpr const char* game_display_name(GameTarget target) noexcept {
    switch (target) {
    case GameTarget::GtaVLegacy: return "GTA V Legacy";
    case GameTarget::GtaVEnhanced: return "GTA V Enhanced";
    case GameTarget::GtaVI: return "GTA VI";
    case GameTarget::Rdr2: return "Red Dead Redemption 2";
    default: return "Standalone / unknown";
    }
}
constexpr const char* backend_name(BackendKind kind) noexcept {
    switch (kind) {
    case BackendKind::Preview: return "preview";
    case BackendKind::Native: return "native";
    default: return "unavailable";
    }
}
constexpr bool is_gta_v(GameTarget target) noexcept {
    return target == GameTarget::GtaVLegacy || target == GameTarget::GtaVEnhanced;
}
}

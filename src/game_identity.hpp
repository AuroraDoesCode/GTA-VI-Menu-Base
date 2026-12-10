#pragma once
#include <string_view>

namespace aurora {
enum class GameTarget { Unknown, GtaVLegacy, GtaVEnhanced, GtaVI };
enum class BackendKind { None, Preview, Native };
struct GameIdentity {
    GameTarget target = GameTarget::Unknown;
    BackendKind backend = BackendKind::None;
    // Only a verified backend may publish a build identifier. Static lifetime.
    const char* build = nullptr;
};
constexpr const char* game_title(GameTarget target) noexcept {
    switch (target) {
    case GameTarget::GtaVLegacy: case GameTarget::GtaVEnhanced: return "gta_v";
    case GameTarget::GtaVI: return "gta_vi";
    default: return "unknown";
    }
}
constexpr const char* game_edition(GameTarget target) noexcept {
    switch (target) {
    case GameTarget::GtaVLegacy: return "legacy";
    case GameTarget::GtaVEnhanced: return "enhanced";
    case GameTarget::GtaVI: return "development";
    default: return "unknown";
    }
}
constexpr const char* game_display_name(GameTarget target) noexcept {
    switch (target) {
    case GameTarget::GtaVLegacy: return "GTA V Legacy";
    case GameTarget::GtaVEnhanced: return "GTA V Enhanced";
    case GameTarget::GtaVI: return "GTA VI";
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
} // namespace aurora

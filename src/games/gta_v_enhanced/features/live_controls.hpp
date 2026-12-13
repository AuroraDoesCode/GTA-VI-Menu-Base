#pragma once
#include "core/game_api.hpp"
#include "games/gta_v_enhanced/features/player/campaign_profile.hpp"
#include "games/gta_v_enhanced/features/vehicle/campaign_profile.hpp"
#include "games/gta_v_enhanced/features/world/world_presets.hpp"
#include <cmath>
#include <optional>

namespace aurora::enhanced::features {
// Translate individual supported fields only. The existing GamePort retains
// final authority over request acceptance, freshness, execution and readback.
inline std::optional<PlayerAction> health_action(const GameSnapshot& s, int percent) noexcept {
    if (!s.player_valid || !s.writes_enabled || percent < 1 || percent > 100) return {};
    return PlayerAction{ActionKind::HealthPercent, false, float(percent)};
}
inline std::optional<PlayerAction> heading_action(const GameSnapshot& s, float degrees) noexcept {
    if (!s.player_valid || !s.writes_enabled || s.in_vehicle || !std::isfinite(degrees) || degrees < 0 || degrees > 360) return {};
    return PlayerAction{ActionKind::Heading, false, degrees};
}
inline std::optional<VehicleAction> dirt_action(const GameSnapshot& s, int percent) noexcept {
    if (!s.player_valid || !s.vehicle_valid || !s.vehicle_controls || percent < 0 || percent > 100) return {};
    return VehicleAction{VehicleKind::Dirt, false, 15.f * float(percent) / 100.f};
}
inline std::optional<PlayerAction> clock_action(const GameSnapshot& s, const world::WorldPreset& v) noexcept {
    if (!s.player_valid || !s.writes_enabled || !s.clock_valid || v.hour < 0 || v.hour > 23 || v.minute < 0 || v.minute > 59) return {};
    return PlayerAction{ActionKind::SetClock, false, float(v.hour), float(v.minute)};
}
}

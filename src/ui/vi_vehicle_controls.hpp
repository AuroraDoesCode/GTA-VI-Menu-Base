#pragma once
#include "core/game_api.hpp"
#include <cmath>

namespace aurora::ui {
inline bool performance_ready(const GameSnapshot& s) noexcept {
    return s.player_valid && s.in_vehicle && s.vehicle_valid && s.vehicle_controls && s.writes_enabled;
}
inline bool same_vehicle_target(const GameSnapshot& a, const GameSnapshot& b) noexcept {
    return performance_ready(a) && performance_ready(b) && a.ped_low == b.ped_low &&
        a.ped_high == b.ped_high && a.vehicle_low == b.vehicle_low && a.vehicle_high == b.vehicle_high;
}
enum class PerformanceRequest { Rejected, PowerQueued, BothQueued };
inline PerformanceRequest apply_performance(GamePort& port, const GameSnapshot& displayed,
                                           float power, float top_speed) noexcept {
    if (!std::isfinite(power) || !std::isfinite(top_speed) || power < 1.f || power > 5.f ||
        top_speed < 0.f || top_speed > 100.f || !same_vehicle_target(displayed, port.snapshot()))
        return PerformanceRequest::Rejected;
    if (!port.request_vehicle_action({VehicleKind::Power, false, power}))
        return PerformanceRequest::Rejected;
    if (!same_vehicle_target(displayed, port.snapshot()) ||
        !port.request_vehicle_action({VehicleKind::TopSpeed, false, top_speed}))
        return PerformanceRequest::PowerQueued;
    return PerformanceRequest::BothQueued;
}
inline const char* performance_message(PerformanceRequest result) noexcept {
    switch (result) {
    case PerformanceRequest::BothQueued: return "Power and top speed requests queued";
    case PerformanceRequest::PowerQueued: return "Power queued; top speed not queued";
    default: return "Performance request rejected";
    }
}
inline bool garage_spawn_ready(const GameSnapshot& s) noexcept {
    return s.player_valid && s.vehicle_controls && s.writes_enabled && s.spawn_available &&
        !s.spawn_busy && !s.in_vehicle;
}
inline bool spawn_saved_model(GamePort& port, std::uint64_t model, bool warp, bool ground) noexcept {
    return model && garage_spawn_ready(port.snapshot()) &&
        port.request_vehicle_action({VehicleKind::Spawn, warp, 0, model, ground});
}
}

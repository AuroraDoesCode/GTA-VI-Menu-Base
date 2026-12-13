#pragma once
#include "core/game_api.hpp"
#include <array>

namespace aurora::ui {
// Presentation only. Do not use these labels as authorization or action gates.
enum class ReportState { Reported, NoData, NotReported, Busy, LocalOnly, NotImplemented };
struct CapabilityRow { const char* label; ReportState state; };
constexpr const char* report_state_label(ReportState state) noexcept {
    switch (state) {
    case ReportState::Reported: return "Reported available";
    case ReportState::NoData: return "No current data";
    case ReportState::NotReported: return "Not reported available";
    case ReportState::Busy: return "Busy";
    case ReportState::LocalOnly: return "Local only";
    case ReportState::NotImplemented: return "Not implemented";
    }
    return "Unknown";
}
constexpr ReportState reported(bool value) noexcept {
    return value ? ReportState::Reported : ReportState::NotReported;
}
constexpr ReportState sampled(bool value) noexcept {
    return value ? ReportState::Reported : ReportState::NoData;
}
constexpr ReportState operation(bool available, bool busy) noexcept {
    return !available ? ReportState::NotReported : busy ? ReportState::Busy : ReportState::Reported;
}
constexpr auto capability_report(const GameSnapshot& s, const StatsSnapshot& stats) noexcept {
    return std::array{
        CapabilityRow{"Player snapshot", sampled(s.player_valid)},
        CapabilityRow{"Additional player information", sampled(s.extras_valid)},
        CapabilityRow{"Player/world controls", reported(s.writes_enabled)},
        CapabilityRow{"Vehicle controls", reported(s.vehicle_controls)},
        CapabilityRow{"Current vehicle", sampled(s.vehicle_valid)},
        CapabilityRow{"Vehicle spawning", operation(s.spawn_available, s.spawn_busy)},
        CapabilityRow{"Weapon catalogue", sampled(s.weapon_catalog_ready)},
        CapabilityRow{"Clock snapshot", sampled(s.clock_valid)},
        CapabilityRow{"Stats editor", operation(stats.available, stats.busy)},
        CapabilityRow{"Scenario playback", reported(s.scenario_playback_available)},
        CapabilityRow{"Animation stop", reported(s.animation_stop_available)}
    };
}
// Applies specifically to the current GTA VI catalogue pages, not other editions.
inline constexpr std::array vi_catalogue_scope{
    CapabilityRow{"Saved garage appearance profiles", ReportState::LocalOnly},
    CapabilityRow{"Wardrobe catalogue", ReportState::LocalOnly},
    CapabilityRow{"Character catalogue", ReportState::LocalOnly},
    CapabilityRow{"Animation catalogue", ReportState::LocalOnly},
    CapabilityRow{"Apply vehicle appearance", ReportState::NotImplemented},
    CapabilityRow{"Apply wardrobe items", ReportState::NotImplemented},
    CapabilityRow{"Change character model", ReportState::NotImplemented},
    CapabilityRow{"Play hashed scenario entries", ReportState::Reported},
    CapabilityRow{"Play dictionary/clip animation entries", ReportState::NotImplemented}
};
}

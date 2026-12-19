#pragma once
#include "core/game_api.hpp"
namespace aurora::ui {


inline const char* session_stop_blocker(GamePort* game) noexcept {
    if (!game) return nullptr;
    const auto s = game->snapshot();
    if (s.teleport_busy) return "Wait for teleportation to finish.";
    if (s.spawn_busy || s.player_stream_busy) return "Wait for entity or character streaming to finish.";
    if (s.mod_restore_remaining || s.weapon_queue_remaining || s.inventory_task_busy) return "Wait for queued modifications to finish.";
    if (game->vi_wardrobe_status().busy) return "Wait for wardrobe streaming to finish.";
    const auto drive = game->auto_drive_status();
    if (drive.active || drive.pending || s.vehicle_cruise_active) return "Stop Auto Drive and cruise control first.";
    const auto field = game->black_hole_status();
    if (field.active || field.pending || field.request_pending || field.cleanup_pending)
        return "Stop sandbox fields and wait for cleanup first.";
    return nullptr;
}
class SessionStop {
    bool allowed_ = false, requested_ = false;
public:
    void enable() noexcept { allowed_ = true; }
    bool available() const noexcept { return allowed_ && !requested_; }
    bool request(GamePort* game) noexcept {
        if (!available() || session_stop_blocker(game)) return false;
        requested_ = true;
        return true;
    }
    bool requested() const noexcept { return requested_; }
};
}

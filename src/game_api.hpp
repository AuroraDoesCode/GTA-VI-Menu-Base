#pragma once
#include <cstdint>
#include "stats_api.hpp"
#include "game_identity.hpp"
namespace aurora {
// Render-side API: requests and snapshots only. Never executes engine code here.
enum class ActionKind {
    Heal,
    God,
    Visible,
    ClearWanted,
    NeverWanted,
    Teleport,
    Ragdoll,
    HealthPercent,
    Seatbelt,
    Heading,
    InfiniteAmmo,
    RefillAmmo,
    GiveWeaponSet,
    GiveAllWeapons,
    SetClock, PauseClock, SetWeather, ResetWeather, SetRain, TimeScale, RestoreVitals, FreezePlayer, CleanPlayer, AutoHeal, UndoTeleport, HoldWeather, HoldSpeed
};
struct PlayerAction {
    ActionKind kind{};
    bool on = false;
    float x = 0, y = 0, z = 0;
};
enum class VehicleKind {
    Repair,
    Wash,
    Engine,
    Lights,
    Speed,
    Ground,
    Protection,
    Power,
    TopSpeed,
    Gravity,
    Handbrake,
    CloseDoors,
    Spawn,
    Dirt,
    Door,
    RestoreEngine,
    MarkOwned, AutoRepair, MaxPerformance, DoorLock, AutoProtection
};
struct VehicleAction {
    VehicleKind kind{};
    bool on = false;
    float value = 0;
    std::uint64_t model = 0;
    bool ground = true;
};
struct GameSnapshot {
    const char* status = "unavailable";
    std::uint64_t ticks = 0;
    bool calls_enabled = false;
    bool result_valid = false;
    std::uint32_t mission_hash = 0;
    std::uint64_t native_count = 0;
    std::uint64_t ambiguous_count = 0;
    bool player_valid = false;
    std::uint64_t ped_low = 0, ped_high = 0;
    std::int32_t frame = 0, timer_ms = 0, script_thread = 0, health = 0;
    float x = 0, y = 0, z = 0, heading = 0;
    std::uint32_t model = 0;
    bool in_vehicle = false;
    bool writes_enabled = false, extras_valid = false, visible = true, god_requested = false,
         never_wanted = false;
    int max_health = 0, wanted = 0, wanted_cap = -1;
    int wanted_score = -1;
    bool wanted_score_available = false, police_reports_available = false;
    bool wanted_cap_available = false, ragdoll_available = false, vehicle_doors_available = false,
         vehicle_engine_restore_available = false, vehicle_ownership_available = false;
    std::uint32_t player_extra_mask = 0;
    bool infinite_ammo_requested = false;
    bool clock_valid = false, auto_repair = false, auto_heal = false, vehicle_lock_available = false;
    bool undo_teleport = false, hold_weather = false, hold_speed = false, auto_protection = false;
    int clock_hour = 0, clock_minute = 0;
    std::uint64_t action_completed = 0, action_failed = 0;
    const char* action_status = "no action";
    bool vehicle_controls = false, vehicle_valid = false, spawn_available = false, spawn_busy = false;
    std::uint64_t vehicle_low = 0, vehicle_high = 0, vehicle_model = 0, spawned_model = 0;
    float vehicle_speed = 0, engine_health = 0, body_health = 0;
    std::uint64_t vehicle_completed = 0, vehicle_failed = 0;
    const char* vehicle_status = "vehicle mode disabled";
    std::uint64_t sample_age_ms = 0;
};
class GamePort {
  public:
    virtual ~GamePort() = default;
    virtual GameIdentity identity() const noexcept { return {}; }
    virtual GameSnapshot snapshot() const noexcept = 0;
    virtual StatsSnapshot stats_snapshot() const noexcept {
        return {};
    }
    virtual bool request_stat(StatRequest) noexcept {
        return false;
    }
    virtual bool request_mission_hash() noexcept = 0;
    virtual bool request_player_action(PlayerAction) noexcept {
        return false;
    }
    virtual bool request_vehicle_action(VehicleAction) noexcept {
        return false;
    }
};
// Readiness, not a promise that a particular action will succeed. No native calls.
inline bool supports(const GamePort* game, std::string_view key) noexcept {
    if (key == "ui" || key == "g_imgui" || key == "g_draw" || key == "menu" || key == "scheduler" || key == "config") return true;
    if (!game) return false;
    if (key == "g_natives") return game->identity().target != GameTarget::Unknown;
    const auto s = game->snapshot();
    if (key == "player.read" || key == "player.health") return s.player_valid;
    if (key == "player.write") return s.writes_enabled;
    if (key == "vehicle.read") return s.vehicle_valid;
    if (key == "vehicle.write") return s.vehicle_controls && s.vehicle_valid;
    if (key == "vehicle.spawn") return s.spawn_available && !s.spawn_busy;
    if (key == "vehicle.ownership") return s.vehicle_ownership_available && s.vehicle_valid;
    if (key == "world.clock") return s.clock_valid;
    if (key == "stats.editor") return game->stats_snapshot().available;
    return false;
}
} // namespace aurora

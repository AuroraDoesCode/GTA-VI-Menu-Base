#pragma once
#include <cstdint>
#include <cstddef>
#include "core/stats_api.hpp"
#include "core/game_identity.hpp"
namespace aurora {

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
    PerfectAccuracy,
    SetClock, PauseClock, SetWeather, ResetWeather, SetRain, TimeScale, RestoreVitals, FreezePlayer, CleanPlayer, AutoHeal, UndoTeleport, HoldWeather, HoldSpeed, TeleportWaypoint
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
    MarkOwned, AutoRepair, MaxPerformance, DoorLock, AutoProtection, UnlockNoKey, Refuel, InfiniteFuel,
    RemoveTracker, NoKeyOnSpawn, NoTrackerOnSpawn, Grip, Jump, PresetNext, PresetPrevious,
    FlipUpright, FixTyres, OpenAllDoors, SpeedBoost, Cruise, NeonChannels, NeonColour
};
enum class AnimationActionKind { PlayScenario, Stop };
struct AnimationAction {
    AnimationActionKind kind = AnimationActionKind::PlayScenario;
    std::uint32_t scenario_hash = 0;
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
    bool perfect_accuracy_requested = false;
    bool clock_valid = false, auto_repair = false, auto_heal = false, vehicle_lock_available = false;
    bool undo_teleport = false, hold_weather = false, hold_speed = false, auto_protection = false;
    int clock_hour = 0, clock_minute = 0;
    std::uint64_t action_completed = 0, action_failed = 0;
    const char* action_status = "no action";
    bool vehicle_controls = false, vehicle_valid = false, spawn_available = false, spawn_busy = false;
    bool vehicle_no_key_available = false, vehicle_fuel_available = false, vehicle_tracker_available = false;
    bool vehicle_no_key_on_spawn = true, vehicle_no_tracker_on_spawn = true, infinite_fuel = false;
    std::uint64_t vehicle_low = 0, vehicle_high = 0, vehicle_model = 0, spawned_model = 0;
    float vehicle_speed = 0, engine_health = 0, body_health = 0;
    bool vehicle_physics_available = false, vehicle_grip_enabled = false;
    bool vehicle_presets_available = false, vehicle_flip_available = false, vehicle_tyres_available = false;
    bool vehicle_cruise_available = false, vehicle_cruise_stop_available = false, vehicle_cruise_active = false;
    bool vehicle_neon_channels_available = false, vehicle_neon_colour_available = false;
    float vehicle_grip_multiplier = 1.f;
    std::uint64_t vehicle_completed = 0, vehicle_failed = 0;
    const char* vehicle_status = "vehicle mode disabled";
    std::uint64_t sample_age_ms = 0;
    bool scenario_playback_available = false, animation_stop_available = false;
    bool weapon_catalog_ready = false;
    std::uint32_t weapon_catalog_count = 0;
    std::uint32_t weapon_queue_remaining = 0;
    std::uint64_t weapon_granted = 0, weapon_skipped = 0, weapon_failed = 0;
    const char* weapon_status = "weapon armory unavailable";
};
class GamePort {
  public:
    virtual ~GamePort() = default;
    virtual GameIdentity identity() const noexcept { return {}; }
    virtual GameSnapshot snapshot() const noexcept = 0;
    // Optional dedicated, read-only HUD telemetry; never used for gameplay requests.
    virtual void set_speedometer_sampling(bool) noexcept {}
    virtual GameSnapshot speedometer_snapshot() const noexcept { return snapshot(); }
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


    virtual bool request_weapon_catalog_scan() noexcept { return false; }
    virtual std::size_t weapon_catalog_size() const noexcept { return 0; }
    virtual bool weapon_catalog_entry(std::size_t, std::uint32_t&) const noexcept { return false; }
    virtual bool request_weapon_grant(std::uint32_t) noexcept { return false; }
    virtual bool request_weapon_grant_all() noexcept { return false; }
    virtual bool request_animation_action(AnimationAction) noexcept {
        return false;
    }
    virtual bool request_vehicle_action(VehicleAction) noexcept {
        return false;
    }
};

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
}

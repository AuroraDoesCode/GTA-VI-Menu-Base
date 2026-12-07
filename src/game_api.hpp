#pragma once
#include <cstdint>
#include "stats_api.hpp"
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
    GiveAllWeapons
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
    RestoreEngine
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
    bool wanted_cap_available = false, ragdoll_available = false, vehicle_doors_available = false,
         vehicle_engine_restore_available = false;
    std::uint32_t player_extra_mask = 0;
    bool infinite_ammo_requested = false;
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
} // namespace aurora

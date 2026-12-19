#pragma once
#include <cstdint>
#include <cstddef>
#include <array>
#include "core/stats_api.hpp"
#include "core/game_identity.hpp"
#include "core/black_hole.hpp"
#include "core/auto_drive.hpp"
#include "core/custom_underglow.hpp"
#include "core/vehicle_tuning.hpp"
#include "core/player_appearance.hpp"
#include "games/gta_vi/features/player/live_wardrobe.hpp"
#include "games/gta_vi/features/inventory/banking.hpp"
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
    SetClock, PauseClock, SetWeather, ResetWeather, SetRain, TimeScale, RestoreVitals, FreezePlayer, CleanPlayer, AutoHeal, UndoTeleport, HoldWeather, HoldSpeed, TeleportWaypoint, SetArmour, RestoreStamina, SetWantedLevel, SetClothingComponent, InspectClothing, RestoreHealthCore, RestoreStaminaCore, RestoreDeadEyeCore, SetRunMultiplier, SetSwimMultiplier, PlayScenario, StopScenario, SetPedCamera, SetVehicleCamera, SetCurrentAmmo, CaptureOutfit, ApplyOutfit, ChangeModel, PlayClip, ApplyWalkingStyle, ResetWalkingStyle, StopClip, CancelPlayerStream, SetHairTint, SetHeadOverlay, SetFaceFeature, SetEyeColour, SetStoryCash, SetAttributeRank, SetHeritage, SetOverlayTint, ApplyTattoo, ClearTattoos, InspectWeapon, GrantWeapon, RemoveWeapon, RefillSelectedWeapon, ApplyTattooSet, RdrOutfitPreset, RdrCharacterScale, InspectWeaponComponent, SetWeaponComponent, SetWeaponTint, ApplyLoadout, LaunchPlayer, TeleportGround
};
struct PlayerAction {
    ActionKind kind{};
    bool on = false;
    float x = 0, y = 0, z = 0;
    uint32_t target_hash=0;
    appearance::Outfit outfit{};
    int amount=0;
    appearance::ClipPlayback playback{};
    appearance::Heritage heritage{};
    appearance::TattooSet tattoo_set{};
    appearance::Loadout loadout{};
    std::uint32_t component_hash=0;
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
    FlipUpright, FixTyres, OpenAllDoors, SpeedBoost, Cruise, NeonChannels, NeonColour, ModSlot, Turbo, WindowTint, WheelType, Livery, InspectMods, SpawnPed, SpawnObject, InspectPresets, PresetSelect, PlateStyle, VehicleExtra, PaintColours, ExtraColours, ToggleVehicleMod, NeonApply, MarkOwnedRemoveTracker, TuningSlots, TuningParts, TuningFit, TuningRestore, TuningUpgrade, TuningRestoreAll, TuningPaint
};
enum class AnimationActionKind { PlayScenario, Stop };
struct AnimationAction {
    AnimationActionKind kind = AnimationActionKind::PlayScenario;
    std::uint32_t scenario_hash = 0;
};
enum class SpawnPlacement : unsigned { Nearby, Launch, Rain, SceneObject };
struct VehicleAction {
    VehicleKind kind{};
    bool on = false;
    float value = 0;
    std::uint64_t model = 0;
    bool ground = true;
    int slot = 0, selection = 0;
    SpawnPlacement placement=SpawnPlacement::Nearby;
    unsigned spawn_count=1;
    std::array<float,3> position{};
};
struct ModReadback {
    uint64_t vehicle=0, model=0;
    std::array<int,50> counts{}, selections{};
    int wheels=-1,tint=-1,livery=-2,turbo=-1;
    int plate=-1, primary=-1, secondary=-1, pearl=-1, wheel_colour=-1, tyre_smoke=-1, xenon=-1;
    std::array<int,2> wheel_variation{{-1,-1}};
    std::array<int,21> extras = []{std::array<int,21> a{};a.fill(-1);return a;}();
    bool valid=false;
};
struct VehicleVariants {
    uint64_t low=0,high=0;
    std::array<uint32_t,1024> hashes{};
    std::size_t count=0;
    bool valid=false;
};
struct ClothingSlot { int drawable=-1, texture=-1, count=0, palette=-1; };
struct WeaponReadback {uint32_t hash=0; bool owned=false; int ammo=-1,capacity=-1,tint=-1,tint_count=-1;};
struct WeaponComponentReadback {uint32_t weapon=0,component=0;bool compatible=false,installed=false;};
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
    int armour=-1,max_armour=-1;
    float stamina_percent=-1.f;
    bool armour_write=false,stamina_write=false,wanted_write=false,ragdoll_allowed=true,clean_available=false,clothing_write=false;
    std::array<ClothingSlot,12> clothing{};
    appearance::Outfit captured_outfit{};
    bool outfit_available=false, model_change_available=false, clip_available=false, walk_available=false, player_stream_busy=false, hair_tint_available=false, head_overlay_available=false, face_feature_available=false, eye_colour_available=false;
    int hair_tint_count=0, eye_colour=-1, makeup_tint_count=0;
    bool heritage_available=false,overlay_tint_available=false,tattoo_available=false,tattoo_clear_available=false;
    const char* player_stream_status="No player streaming request";
    std::array<int,3> attribute_cores{{-1,-1,-1}};
    bool core_write=false,run_multiplier_write=false,swim_multiplier_write=false;
    int ped_camera=-1,vehicle_camera=-1,current_ammo=-1;
    uint32_t current_weapon=0;
    bool ped_camera_write=false,vehicle_camera_write=false,current_ammo_write=false;
    bool weapon_inventory_available=false,weapon_customization_available=false,launch_player_available=false; WeaponReadback inspected_weapon{};
    WeaponComponentReadback inspected_component{};
    std::array<int,3> attribute_ranks{{-1,-1,-1}};
    int story_cash_cents=-1, story_cash_dollars=-1;
    bool story_cash_write=false,attribute_rank_write=false;
    std::array<int,3> base_attribute_ranks{{-1,-1,-1}},max_attribute_ranks{{-1,-1,-1}};
    int wanted_score = -1;
    bool wanted_score_available = false, police_reports_available = false;
    bool wanted_cap_available = false, ragdoll_available = false, vehicle_doors_available = false,
         vehicle_engine_restore_available = false, vehicle_ownership_available = false;
    std::uint32_t player_extra_mask = 0;
    bool infinite_ammo_requested = false;
    bool perfect_accuracy_requested = false;
    bool clock_valid = false, auto_repair = false, auto_heal = false, vehicle_lock_available = false;
    bool teleport_exact_available = false, teleport_ground_available = false, teleport_waypoint_available = false, teleport_busy = false;
    bool teleport_vehicle_available = false, teleport_vehicle_ground_available = false;
    bool teleport_position_valid = false;
    float teleport_x = 0, teleport_y = 0, teleport_z = 0;
    std::uint64_t teleport_vehicle_low = 0, teleport_vehicle_high = 0;
    bool undo_teleport = false, hold_weather = false, hold_speed = false, auto_protection = false;
    int clock_hour = 0, clock_minute = 0;
    std::uint64_t action_completed = 0, action_failed = 0;
    const char* action_status = "no action";
    ModReadback mods{};
    unsigned mod_restore_remaining=0;
    bool vehicle_controls = false, vehicle_valid = false, spawn_available = false, spawn_busy = false;
    bool ped_spawn_available = false;
    unsigned ped_spawned_count = 0;
    std::uint64_t ped_spawn_completed=0,ped_spawn_failed=0;
    const char* ped_spawn_status = "ped spawner unavailable";
    bool vehicle_no_key_available = false, vehicle_fuel_available = false, vehicle_tracker_available = false;

    int vehicle_tracker_state = -1;
    std::uint32_t vehicle_tracker_item = 0;
    bool vehicle_tracker_working = false;
    const char* vehicle_tracker_status = "";
    bool vehicle_no_key_on_spawn = true, vehicle_no_tracker_on_spawn = true, infinite_fuel = false;
    std::uint64_t vehicle_low = 0, vehicle_high = 0, vehicle_model = 0, spawned_model = 0;
    float vehicle_speed = 0, engine_health = 0, body_health = 0;

    float vehicle_fuel_fraction=-1.f;
    bool vehicle_physics_available = false, vehicle_grip_enabled = false;
    bool vehicle_presets_available = false, vehicle_flip_available = false, vehicle_tyres_available = false;
    bool vehicle_cruise_available = false, vehicle_cruise_stop_available = false, vehicle_cruise_active = false;
    bool vehicle_neon_channels_available = false, vehicle_neon_colour_available = false;
    bool vehicle_neon_integrated_available = false, vehicle_neon_readback_valid = false;
    bool vehicle_tuning_available=false, vehicle_tuning_write_available=false,vehicle_tuning_rgb_available=false;
    bool vehicle_neon_follow=true,vehicle_neon_profile_valid=false;
    bool vehicle_custom_neon_follow=true,vehicle_custom_neon_armed=false;
    std::uint64_t vehicle_neon_profile=0;
    std::uint8_t vehicle_neon_live_mask = 0;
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
    bool item_grant_available = false, inventory_task_busy = false;
    const char* item_grant_status = "Inventory grant unavailable";
    std::uint32_t item_grant_hash=0;
    unsigned item_grant_quantity=0;
    int item_grant_before=-1,item_grant_after=-1;
    std::uint64_t item_grant_completion=0;

    std::uint64_t vi_model_key = 0;
};
inline auto_drive::Sample drive_sample(const GameSnapshot& s) noexcept {
    return {s.player_valid&&s.writes_enabled&&s.health>0,s.vehicle_valid&&s.vehicle_controls,s.ped_low,s.ped_high,s.vehicle_low,s.vehicle_high,s.vehicle_model,{s.x,s.y,s.z},s.vehicle_speed};
}
class GamePort {
  public:
    virtual ~GamePort() = default;
    virtual GameIdentity identity() const noexcept { return {}; }
    virtual GameSnapshot snapshot() const noexcept = 0;

    virtual void set_speedometer_sampling(bool) noexcept {}
    virtual GameSnapshot speedometer_snapshot() const noexcept { return snapshot(); }
    virtual StatsSnapshot stats_snapshot() const noexcept {
        return {};
    }
    virtual bool request_stat(StatRequest) noexcept {
        return false;
    }
    virtual bool request_mission_hash() noexcept = 0;
    virtual black_hole::Status black_hole_status() const noexcept { return {}; }
    virtual bool request_black_hole(black_hole::Request) noexcept { return false; }
    virtual custom_underglow::Status custom_underglow_status() const noexcept { return {}; }
    virtual bool request_custom_underglow(bool, custom_underglow::Settings) noexcept { return false; }
    virtual auto_drive::Status auto_drive_status() const noexcept { return {}; }
    virtual bool request_auto_drive(auto_drive::Request) noexcept { return false; }
    virtual bool request_player_action(PlayerAction) noexcept {
        return false;
    }


    virtual vi::wardrobe::Status vi_wardrobe_status() const noexcept { return {}; }
    virtual bool request_vi_wardrobe(vi::wardrobe::Request) noexcept { return false; }
    virtual bool request_weapon_catalog_scan() noexcept { return false; }
    virtual std::size_t weapon_catalog_size() const noexcept { return 0; }
    virtual bool weapon_catalog_entry(std::size_t, std::uint32_t&) const noexcept { return false; }
    virtual bool request_weapon_grant(std::uint32_t) noexcept { return false; }
    virtual bool request_weapon_grant_all() noexcept { return false; }
    virtual bool request_item_grant(std::uint32_t, unsigned) noexcept { return false; }
    virtual vi::banking::Status vi_banking_status() const noexcept { return {}; }
    virtual bool request_vi_banking(vi::banking::Request) noexcept { return false; }
    virtual bool request_animation_action(AnimationAction) noexcept {
        return false;
    }
    virtual VehicleVariants vehicle_variants() const noexcept {return {};}
    virtual vehicle_tuning::View vehicle_tuning_view() const noexcept {return {};}
    virtual bool set_vehicle_neon_follow(bool) noexcept {return false;}
    virtual bool set_custom_neon_follow(bool) noexcept {return false;}
    virtual bool request_mod_restore(const ModReadback&) noexcept {return false;}
    virtual bool cancel_mod_restore() noexcept {return false;}
    virtual bool request_vehicle_action(VehicleAction) noexcept {
        return false;
    }
};

inline bool supports(const GamePort* game, std::string_view key) noexcept {
    if (key == "ui" || key == "g_imgui" || key == "g_draw" || key == "menu" || key == "scheduler" || key == "config") return true;
    if (!game) return false;
    if (key == "g_natives") return game->identity().target != GameTarget::Unknown &&
                                   game->identity().target != GameTarget::Rdr2;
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

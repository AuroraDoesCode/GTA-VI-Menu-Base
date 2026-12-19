#include "games/gta_vi/entry.hpp"
#include "core/feature_feedback.hpp"
#include "games/gta_vi/natives/black_hole.hpp"
#include "games/gta_vi/natives/custom_underglow.hpp"
#include "games/gta_vi/natives/sample_cadence.hpp"
#include "games/gta_vi/natives/auto_drive.hpp"
#include "games/gta_vi/natives/teleport.hpp"
#include "games/gta_vi/natives/live_wardrobe_win.hpp"
#include "games/gta_vi/catalogues/appearance_reference.hpp"
#include <mutex>
#include "core/speedometer_feed.hpp"
#include "games/gta_vi/natives/resolver.hpp"
#include "games/gta_vi/natives/module_selection.hpp"
#include "games/gta_vi/natives/vehicle_actions.hpp"
#include "games/gta_vi/natives/vehicle_tracker_readback.hpp"
#include "games/gta_vi/natives/vehicle_tracker_watch.hpp"
#include "games/gta_vi/natives/vehicle_neon.hpp"
#include "games/gta_vi/features/vehicle/neon_follow.hpp"
#include "games/gta_vi/features/vehicle/tuning.hpp"
#include "games/gta_vi/natives/tracker_presets.hpp"
#include "games/gta_vi/catalogues/vehicle_models.hpp"
#include "games/gta_vi/natives/stat_actions.hpp"
#include "games/gta_vi/features/weapons/live_inventory.hpp"
#include "games/gta_vi/features/inventory/item_transaction.hpp"
#ifdef AURORA_INDEPENDENT_DLL
#include "games/gta_vi/features/inventory/item_transaction_win.hpp"
#include "games/gta_vi/features/inventory/banking_win.hpp"
#include "games/gta_vi/catalogues/character_models.hpp"
#endif
#ifdef AURORA_INDEPENDENT_DLL
#include "games/gta_vi/natives/entity_spawn_win.hpp"
#endif
#ifdef AURORA_INDEPENDENT_DLL
#include <MinHook.h>
#endif
#include <Windows.h>
#include <Xinput.h>
#ifdef _WIN32
#include <intrin.h>
#endif
#include <TlHelp32.h>
#include <atomic>
#include <cstdio>
#include <cctype>
#include <cwchar>
#include <cstring>
#include <vector>
#include <limits>
#include <array>
#include <algorithm>
#include <iterator>
#include <string_view>
namespace aurora {
namespace {
std::atomic<const char*> status{"disabled"};
std::atomic<std::uint64_t> count{0}, ambiguous{0};
SRWLOCK sample_lock = SRWLOCK_INIT;
GameSnapshot last_sample{};
ULONGLONG sample_time = 0;

SpeedometerFeed speedometer_feed{};
std::atomic_bool speedometer_requested{false};
std::atomic_bool enabled{false}, writes{false};
std::atomic_bool stats_ready{false};
SRWLOCK stats_lock = SRWLOCK_INIT;
StatsSnapshot stats_state{};
struct StatJob {
    StatRequest request;
    std::uint64_t lo, hi;
    ULONGLONG stamp;
};
StatJob stat_job{};
bool stat_pending = false;
std::uint64_t stat_owner_lo = 0, stat_owner_hi = 0;


namespace LiveWeapon = ::aurora::vi::weapons::live_inventory;
using Handler = void (*)(native::Context*);
std::mutex wardrobe_mutex;
vi::wardrobe::Controller wardrobe_controller;
vi::wardrobe::Engine wardrobe_engine;
Handler wardrobe_wear_handler=nullptr;
std::mutex black_hole_mutex;
vi_black_hole::Controller black_hole_controller;
std::atomic_bool black_hole_ready{false};
std::array<Handler,vi_black_hole::required.size()> black_hole_handlers{};
std::mutex custom_underglow_mutex;
vi_custom_underglow::Controller custom_underglow_controller;
struct CustomNeonCarry {
    vehicle_tuning::Target target{};
    custom_underglow::Settings settings{};
    std::uint64_t since=0;
    bool attempted=false;
} custom_neon_carry;
std::atomic_bool custom_neon_follow_enabled{true},custom_neon_armed{false};
std::atomic_bool custom_underglow_ready{false}, custom_dimensions_ready{false};
std::mutex custom_underglow_status_mutex;
custom_underglow::Status custom_underglow_published{false,false,false,0,0,"Custom underglow off",{}};
void publish_custom_underglow() noexcept {
    std::lock_guard guard(custom_underglow_status_mutex);
    custom_underglow_published=custom_underglow_controller.status(custom_underglow_ready.load());
}
std::array<Handler,vi_custom_underglow::hashes.size()> custom_underglow_handlers{};
constexpr std::uintptr_t kGiveItemNativeRva = LiveWeapon::give_native_rva;
constexpr std::uintptr_t kPinTaskRva = LiveWeapon::pin_task_rva;
constexpr std::uintptr_t kUnpinTaskRva = LiveWeapon::unpin_task_rva;
constexpr std::uint64_t kWeaponGiveTaskType = LiveWeapon::give_task_type;
Handler give_item_handler = nullptr;
std::uintptr_t weapon_image_size = 0;
int weapon_tls_slot = -1;
struct ActiveWeaponGive {
    std::uint32_t handle = 0;
    std::uint32_t hash = 0;
    std::uint64_t ped_low = 0, ped_high = 0;
    std::uint32_t frames = 0;
    std::array<std::uint64_t, 4> holder{};
    bool active = false;
};
ActiveWeaponGive active_weapon_give{};
bool guarded(Handler handler, native::Context* c) noexcept;
struct WeaponGrantJob {
    std::uint32_t hash = 0;
    std::uint64_t ped_low = 0, ped_high = 0;
    std::uint64_t landing = 0;
};
struct ItemGrantJob {
    std::uint32_t hash = 0;
    std::uint64_t ped_low = 0, ped_high = 0;
    unsigned quantity = 1;
    ULONGLONG queued_at = 0;
};
SRWLOCK weapon_lock = SRWLOCK_INIT;
std::array<std::uint32_t, LiveWeapon::max_catalogue_items> weapon_catalog{};
std::size_t weapon_catalog_size_value = 0;
std::array<WeaponGrantJob, LiveWeapon::max_queue_items> weapon_queue{};
std::size_t weapon_queue_head = 0, weapon_queue_size = 0;
std::atomic_bool weapon_scan_requested{false}, weapon_give_all_after_scan{false};
std::atomic<std::uint64_t> weapon_give_all_owner_low{0}, weapon_give_all_owner_high{0};
std::atomic_bool weapon_backend_ready{false};
std::atomic<std::uintptr_t> weapon_image_base{0};
std::atomic<std::uint32_t> weapon_catalog_count{0}, weapon_queue_remaining{0};
std::atomic<std::uint64_t> weapon_granted{0}, weapon_skipped{0}, weapon_failed{0};
std::atomic<const char*> weapon_status{"weapon armory not scanned"};
std::atomic_bool inventory_task_busy{false}, item_grant_pending{false}, item_tx_ready{false}, bank_pending{false};
ItemGrantJob item_job{};
std::atomic<int> item_before{-1},item_after{-1};
std::atomic<std::uint64_t> item_completion{0};
#ifdef AURORA_INDEPENDENT_DLL
std::mutex bank_mutex;
vi::banking::Controller bank_controller;
vi::banking::Engine bank_engine;
vi::inventory::TransactionEngine item_engine;
vi::inventory::Readback item_readback;
int item_preflight_id=-1;
std::array<Handler,vi::inventory::count_hashes.size()> item_count_handlers{};
bool bank_story_player(const GameSnapshot& s) noexcept {
    using vi::character::model_key;
    return s.player_valid&&s.extras_valid&&s.health>0&&enabled.load()&&writes.load()&&
        (s.vi_model_key==model_key("player_story000_00")||s.vi_model_key==model_key("player_story000_01"));
}
void cancel_banking() noexcept {
    std::lock_guard lock(bank_mutex);bank_controller.cancel();bank_pending.store(false);
}
#endif
std::atomic<const char*> item_grant_status{"Select a consumable"};
std::atomic<std::uint32_t> last_item_hash{0};
std::atomic<unsigned> last_item_quantity{0};

struct Pending {
    PlayerAction action;
    std::uint64_t lo, hi;
    ULONGLONG stamp;
    vi_teleport::Mover teleport_mover{};
};
SRWLOCK action_lock = SRWLOCK_INIT;
std::array<Pending, 16> pending{};
std::size_t pending_size = 0;
struct AnimationPending {
    AnimationAction action{};
    std::uint64_t lo = 0, hi = 0;
    ULONGLONG stamp = 0;
};
SRWLOCK animation_lock = SRWLOCK_INIT;
std::array<AnimationPending, 8> animation_pending{};
std::size_t animation_pending_size = 0;
struct VehiclePending {
    VehicleAction action;
    std::uint64_t ped_lo, ped_hi, vehicle_lo, vehicle_hi;
    ULONGLONG stamp;
    std::uint64_t model=0;
};
std::array<VehiclePending, 8> vehicle_pending{};
std::size_t vehicle_pending_size = 0;
std::atomic_bool vehicle_ready{false}, spawn_ready{false}, spawn_busy{false}, vehicle_physics_ready{false};
std::atomic_bool ped_spawn_ready{false}, ped_spawn_request{false};
std::atomic<unsigned> ped_spawned_count{0};
std::atomic<std::uint64_t> ped_spawn_completed{0},ped_spawn_failed{0};
std::atomic<const char*> ped_spawn_status{"ped spawner unavailable"};
std::atomic<std::uint32_t> vehicle_physics_native_ready{0};
std::atomic<std::uint32_t> vehicle_optional_action_ready{0};
std::mutex auto_drive_mutex;
auto_drive::Controller auto_drive_controller;
std::atomic_bool vehicle_grip_requested{false};
std::atomic<float> vehicle_grip_multiplier{1.f};
native::Guid vehicle_grip_ped{}, vehicle_grip_vehicle{};
std::int32_t vehicle_grip_last_timer = -1, vehicle_grip_last_frame = -1;
ULONGLONG vehicle_jump_next = 0;
struct VehiclePresetMemory { native::Guid vehicle{}; std::uint32_t preset = 0; bool valid = false; };
std::array<VehiclePresetMemory, 32> vehicle_preset_memory{};
std::size_t vehicle_preset_memory_next = 0;
VehicleVariants variant_cache{};
std::atomic<std::uint64_t> vehicle_completed{0}, vehicle_failed{0}, spawned_model{0};
std::atomic<const char*> vehicle_status{"vehicle mode disabled"};
std::atomic<std::uint32_t> vehicle_feature_ready{0};
std::atomic<std::uint32_t> vehicle_tracker_native_ready{0};
std::atomic_bool no_key_on_spawn{true}, no_tracker_on_spawn{true}, infinite_fuel_requested{false};
native::Guid infinite_fuel_vehicle{};
ULONGLONG next_infinite_fuel_refresh = 0;
std::atomic_bool ragdoll_ready{false}, doors_ready{false}, engine_restore_ready{false}, ownership_ready{false}, lock_ready{false};
std::atomic<std::uint32_t> extra_player_ready{0};
std::atomic_bool ammo_requested{false}, accuracy_requested{false}, auto_repair_requested{false}, auto_heal_requested{false};
native::AccuracyOverride accuracy_override{};
native::Guid repair_ped{}, repair_vehicle{}, protect_ped{}, protect_vehicle{};
std::atomic_bool auto_protect_requested{false}, undo_available{false}, hold_weather_requested{false}, hold_speed_requested{false};
native::Vec3 undo_origin{};
vi_teleport::Mover undo_mover{}, active_teleport_mover{};
vi_teleport::Controller teleport_controller;
std::atomic_bool teleport_busy{false};
std::atomic_uint teleport_mask{0};
std::array<Handler,vi_teleport::required.size()> teleport_handlers{};
constexpr unsigned tp_exact=(1u<<0)|(1u<<1)|(1u<<2)|(1u<<3)|(1u<<4)|(1u<<7);
constexpr unsigned tp_ground=tp_exact|(1u<<5)|(1u<<6);
constexpr unsigned tp_waypoint=tp_ground|(1u<<8)|(1u<<9);
constexpr unsigned tp_vehicle=(1u<<10)|(1u<<11)|(1u<<12);
constexpr bool teleport_action(ActionKind k) {return k==ActionKind::Teleport||k==ActionKind::TeleportGround||k==ActionKind::UndoTeleport||k==ActionKind::TeleportWaypoint;}
constexpr unsigned teleport_required(ActionKind k){return k==ActionKind::TeleportWaypoint?tp_waypoint:k==ActionKind::TeleportGround?tp_ground:tp_exact;}

float held_weather = 0, held_speed = 1;
ULONGLONG last_protect = 0, last_world_refresh = 0;
ULONGLONG last_repair = 0;
std::atomic_bool god_requested{false}, never_wanted{false}, wanted_cap_ready{false};
std::atomic<std::uint32_t> heat_ready{0};
std::atomic<std::uint64_t> completed{0}, failed{0};
std::atomic<const char*> action_status{"no action"};
Handler scenario_handler = nullptr;
Handler clear_tasks_handler = nullptr;
std::atomic_bool scenario_ready{false}, clear_tasks_ready{false};
inline constexpr native::Hash kTaskStartScenarioInPlaceHash = 0xEDD6EAB0ADB4ABC9ULL;
inline constexpr native::Hash kClearPedTasks = 0xE9500D321E10C3EDULL;
native::vehicle_tracker_readback::Reader vehicle_tracker_reader;
native::vehicle_neon::Controller vehicle_neon_controller;
vi_neon::Follow neon_follow;
std::atomic_bool neon_follow_enabled{true};
vi::tuning::Controller tuning_controller;
std::mutex tuning_view_mutex;
vehicle_tuning::View tuning_published{};
vehicle_tuning::Target tuning_target(const GameSnapshot& s) noexcept {
    return s.vehicle_valid&&s.health>0?vehicle_tuning::Target{s.ped_low,s.ped_high,s.vehicle_low,s.vehicle_high,s.vehicle_model}:vehicle_tuning::Target{};
}
bool tuning_action(VehicleKind kind) noexcept {
    return kind==VehicleKind::TuningSlots||kind==VehicleKind::TuningParts||kind==VehicleKind::TuningFit||
           kind==VehicleKind::TuningRestore||kind==VehicleKind::TuningUpgrade||kind==VehicleKind::TuningRestoreAll||kind==VehicleKind::TuningPaint;
}
bool tuning_mutation(VehicleKind kind) noexcept {return tuning_action(kind)&&kind!=VehicleKind::TuningSlots&&kind!=VehicleKind::TuningParts;}
void publish(GameSnapshot s) noexcept {
    AcquireSRWLockExclusive(&sample_lock);
    if(!s.vehicle_valid||last_sample.ped_low!=s.ped_low||last_sample.ped_high!=s.ped_high||variant_cache.low!=s.vehicle_low||variant_cache.high!=s.vehicle_high)variant_cache={};
    last_sample = s;
    sample_time = GetTickCount64();
    ReleaseSRWLockExclusive(&sample_lock);
}
class Bridge final : public GamePort {
  public:
    GameIdentity identity() const noexcept override { return {GameTarget::GtaVI, BackendKind::Native}; }
    GameSnapshot snapshot() const noexcept override {
        AcquireSRWLockShared(&sample_lock);
        auto s = last_sample;
        auto stamp = sample_time;
        ReleaseSRWLockShared(&sample_lock);
        s.status = status.load();
        s.native_count = count.load();
        s.ambiguous_count = ambiguous.load();
        s.calls_enabled = enabled.load();
        s.sample_age_ms = stamp ? GetTickCount64() - stamp : 0;
        if (!s.calls_enabled || !stamp || s.sample_age_ms > 2000)
            s.player_valid = false;
        s.writes_enabled = writes.load() && s.player_valid && s.extras_valid && s.health > 0;
        s.scenario_playback_available = s.writes_enabled && scenario_ready.load();
        s.animation_stop_available = s.writes_enabled && clear_tasks_ready.load();
        s.clock_valid = s.clock_valid && s.writes_enabled;
        s.ragdoll_available = s.writes_enabled && ragdoll_ready.load();
        s.player_extra_mask = s.writes_enabled ? extra_player_ready.load() : 0;
        s.infinite_ammo_requested = ammo_requested.load();
        s.perfect_accuracy_requested = accuracy_requested.load();
        s.god_requested = god_requested.load();
        s.never_wanted = never_wanted.load();
        s.wanted_score_available = s.writes_enabled && s.wanted_score_available && (heat_ready.load() & 1u);
        s.police_reports_available = s.writes_enabled && (heat_ready.load() & 2u);
        s.action_completed = completed.load();
        s.action_failed = failed.load();
        s.action_status = action_status.load();
        s.weapon_catalog_ready = weapon_backend_ready.load() && weapon_catalog_count.load() > 0;
        s.weapon_catalog_count = weapon_catalog_count.load();
        s.weapon_queue_remaining = weapon_queue_remaining.load();
        s.weapon_granted = weapon_granted.load();
        s.weapon_skipped = weapon_skipped.load();
        s.weapon_failed = weapon_failed.load();
        s.weapon_status = weapon_status.load();
        s.inventory_task_busy = inventory_task_busy.load() || item_grant_pending.load() || bank_pending.load();
#ifdef AURORA_INDEPENDENT_DLL
        s.item_grant_available = s.player_valid && s.writes_enabled && s.sample_age_ms <= 500 && item_tx_ready.load() &&
            !s.inventory_task_busy && !s.weapon_queue_remaining && !weapon_scan_requested.load() && !weapon_give_all_after_scan.load();
#endif
        s.item_grant_status = item_grant_status.load();
        s.item_grant_hash=last_item_hash.load();
        s.item_grant_quantity=last_item_quantity.load();
        s.item_grant_before=item_before.load();s.item_grant_after=item_after.load();s.item_grant_completion=item_completion.load();
        s.vehicle_controls = s.writes_enabled && vehicle_ready.load();
        s.vehicle_physics_available = s.vehicle_controls && vehicle_physics_ready.load();
        const auto optional_action_mask = vehicle_optional_action_ready.load();
        const auto physics_native_mask = vehicle_physics_native_ready.load();
        s.vehicle_flip_available = s.vehicle_controls &&
            (optional_action_mask & native::vehicle_flip_ready_mask) == native::vehicle_flip_ready_mask;
        s.vehicle_tyres_available = s.vehicle_controls && (optional_action_mask & (1u << native::VFixTyre));
        {std::lock_guard lock(auto_drive_mutex);const auto driving=auto_drive_controller.status(s.vehicle_controls&&s.sample_age_ms<=500);
        s.vehicle_cruise_active=driving.active;s.vehicle_cruise_stop_available=driving.active;s.vehicle_cruise_available=driving.caps.cruise;}
        s.vehicle_neon_channels_available = s.vehicle_controls && vehicle_tracker_reader.vehicle_resolver_available() &&
            vehicle_neon_controller.channels_available();
        s.vehicle_neon_colour_available = s.vehicle_controls && vehicle_tracker_reader.vehicle_resolver_available() &&
            vehicle_neon_controller.colour_available();
        s.vehicle_neon_integrated_available = s.vehicle_neon_channels_available && s.vehicle_neon_colour_available &&
            vehicle_neon_controller.integrated_available();
        s.vehicle_neon_follow=neon_follow_enabled.load();
        s.vehicle_custom_neon_follow=custom_neon_follow_enabled.load();s.vehicle_custom_neon_armed=custom_neon_armed.load();
        s.vehicle_tuning_available=s.vehicle_controls&&vehicle_tracker_reader.lists_available();
        s.vehicle_tuning_write_available=s.vehicle_tuning_available&&
            (vehicle_optional_action_ready.load()&(1u<<native::VFitVehiclePart))&&
            (vehicle_feature_ready.load()&(1u<<native::VRemovePart));
        s.vehicle_tuning_rgb_available=s.vehicle_tuning_write_available&&(optional_action_mask&(1u<<native::VVehiclePaintRgb));
        s.vehicle_grip_enabled = s.vehicle_controls && vehicle_grip_requested.load();
        s.vehicle_grip_multiplier = vehicle_grip_multiplier.load();
        s.vehicle_presets_available = s.vehicle_controls &&
            (vehicle_tracker_native_ready.load() & (1u << native::VTrackerPossible)) &&
            (vehicle_tracker_native_ready.load() & (1u << native::VTrackerApplyPreset));
        const auto feature_mask = vehicle_feature_ready.load();
        s.vehicle_no_key_available = s.vehicle_controls && lock_ready.load() &&
            (feature_mask & (1u << native::VImmobilizerA)) && (feature_mask & (1u << native::VImmobilizerB));
        s.vehicle_fuel_available = s.vehicle_controls &&
            (feature_mask & (1u << native::VFuelSet)) && (feature_mask & (1u << native::VFuelMinimum));
        s.vehicle_tracker_available = s.vehicle_controls && (feature_mask & (1u << native::VRemovePart));
        s.vehicle_no_key_on_spawn = no_key_on_spawn.load();
        s.vehicle_no_tracker_on_spawn = no_tracker_on_spawn.load();
        s.infinite_fuel = infinite_fuel_requested.load();
        s.vehicle_valid = s.vehicle_controls && s.vehicle_valid;
        if (!s.vehicle_valid || s.sample_age_ms > 500) {
            s.vehicle_tracker_state = -1;
            s.vehicle_tracker_item = 0;
            s.vehicle_tracker_working = false;
            s.vehicle_tracker_status = "";
        }
        s.vehicle_neon_readback_valid = s.vehicle_valid && s.sample_age_ms<=500 && s.vehicle_neon_readback_valid;
        s.auto_repair = s.vehicle_valid && auto_repair_requested.load();
        s.auto_heal = s.writes_enabled && auto_heal_requested.load();
        s.vehicle_lock_available = s.vehicle_controls && lock_ready.load();
        s.auto_protection = s.vehicle_valid && auto_protect_requested.load();
        const auto tm=teleport_mask.load();
        s.teleport_vehicle_available=s.teleport_vehicle_available&&s.writes_enabled&&(tm&tp_vehicle)==tp_vehicle;
        s.teleport_vehicle_ground_available=s.teleport_vehicle_ground_available&&s.teleport_vehicle_available;
        s.teleport_exact_available=s.writes_enabled&&(tm&tp_exact)==tp_exact&&(!s.in_vehicle||s.teleport_vehicle_available);
        s.teleport_ground_available=s.writes_enabled&&(tm&tp_ground)==tp_ground&&(!s.in_vehicle||s.teleport_vehicle_ground_available);
        s.teleport_waypoint_available=s.writes_enabled&&(tm&tp_waypoint)==tp_waypoint&&(!s.in_vehicle||s.teleport_vehicle_ground_available);
        s.teleport_busy=teleport_busy.load();
        s.undo_teleport = s.undo_teleport && s.teleport_exact_available && undo_available.load() && !s.teleport_busy;
        s.hold_weather = s.writes_enabled && hold_weather_requested.load();
        s.hold_speed = s.writes_enabled && hold_speed_requested.load();
        s.vehicle_doors_available = s.vehicle_controls && doors_ready.load();
        s.vehicle_engine_restore_available = s.vehicle_controls && engine_restore_ready.load();
        s.vehicle_ownership_available = s.vehicle_controls && ownership_ready.load();
        s.spawn_available = s.vehicle_controls && spawn_ready.load();
        s.spawn_busy = spawn_busy.load();
        s.ped_spawn_available=s.spawn_available&&ped_spawn_ready.load()&&ped_spawned_count.load()<32;
        s.ped_spawned_count=ped_spawned_count.load();s.ped_spawn_completed=ped_spawn_completed.load();s.ped_spawn_failed=ped_spawn_failed.load();s.ped_spawn_status=ped_spawn_status.load();
        s.spawned_model = spawned_model.load();
        s.vehicle_completed = vehicle_completed.load();
        s.vehicle_failed = vehicle_failed.load();
        s.vehicle_status = vehicle_status.load();
        return s;
    }
    black_hole::Status black_hole_status() const noexcept override {
        auto s=snapshot();std::lock_guard lock(black_hole_mutex);
        return black_hole_controller.status(s.writes_enabled&&s.sample_age_ms<=500&&black_hole_ready.load());
    }
    bool request_black_hole(black_hole::Request r) noexcept override {
        auto s=snapshot();std::lock_guard lock(black_hole_mutex);
        return black_hole_controller.request(r,s,s.writes_enabled&&s.sample_age_ms<=500&&black_hole_ready.load());
    }
    custom_underglow::Status custom_underglow_status() const noexcept override {
        AcquireSRWLockShared(&sample_lock);
        const bool player_ready=last_sample.player_valid&&last_sample.extras_valid&&last_sample.health>0;
        const auto stamp=sample_time;
        ReleaseSRWLockShared(&sample_lock);
        const auto now=GetTickCount64();
        const bool available=custom_underglow_ready.load()&&enabled.load()&&writes.load()&&player_ready&&stamp&&now>=stamp&&now-stamp<=2000;
        std::lock_guard lock(custom_underglow_status_mutex);
        auto s=custom_underglow_published;s.available=available;
        if(!available){s.active=false;s.lights=0;s.requested_lights=0;s.message="Custom underglow native contracts unavailable";}
        return s;
    }
    bool request_custom_underglow(bool on,custom_underglow::Settings settings) noexcept override {
        const auto s=snapshot();std::lock_guard lock(custom_underglow_mutex);
        if(!on){custom_neon_armed.store(false);custom_neon_carry={};custom_underglow_controller.stop();publish_custom_underglow();return true;}
        if(!custom_underglow_ready.load()||!enabled.load()||!writes.load()||!s.writes_enabled||!s.player_valid||!s.extras_valid||s.health<=0||!s.in_vehicle||!s.vehicle_valid||s.sample_age_ms>500||s.teleport_busy)return false;
        const bool accepted=custom_underglow_controller.start(settings,{s.ped_low,s.ped_high},{s.vehicle_low,s.vehicle_high},s.vehicle_model,GetTickCount64());
        if(accepted){custom_neon_carry={tuning_target(s),settings,0,true};custom_neon_armed.store(true);}
        publish_custom_underglow();return accepted;
    }
    void set_speedometer_sampling(bool on) noexcept override {
        if (speedometer_requested.load() == on) return;
        AcquireSRWLockExclusive(&sample_lock);
        speedometer_requested.store(on);
        speedometer_feed.clear();
        ReleaseSRWLockExclusive(&sample_lock);
    }
    GameSnapshot speedometer_snapshot() const noexcept override {
        if (!speedometer_requested.load() || !enabled.load() || !writes.load() || !vehicle_ready.load())
            return {};
        AcquireSRWLockShared(&sample_lock);
        auto s = speedometer_feed.read(GetTickCount64());
        ReleaseSRWLockShared(&sample_lock);
        return s;
    }
    StatsSnapshot stats_snapshot() const noexcept override {
        auto g = snapshot();
        AcquireSRWLockShared(&stats_lock);
        auto out = stats_state;
        if (stat_owner_lo != g.ped_low || stat_owner_hi != g.ped_high) {
            out.valid = false;
            out.count = 0;
            out.base = 0;
        }
        ReleaseSRWLockShared(&stats_lock);
        out.available = g.writes_enabled && stats_ready.load();
        return out;
    }
    bool request_stat(StatRequest r) noexcept override {
        auto g = snapshot();
        if (!g.writes_enabled || !stats_ready.load() || !r.id.base || !native::stat_type_valid(r.type) ||
            !native::stat_value_valid(r.type, r.value))
            return false;
        AcquireSRWLockExclusive(&stats_lock);
        bool ok =
            !stats_state.busy && stats_ready.load() && writes.load() && enabled.load() &&
            (r.op == StatOperation::Find || r.op == StatOperation::Read || r.op == StatOperation::Write);
        if (r.op != StatOperation::Find)
            ok = ok && native::stat_member(stats_state, r.id) && stat_owner_lo == g.ped_low &&
                 stat_owner_hi == g.ped_high;
        if (r.op == StatOperation::Write)
            ok = ok && stats_state.valid && stats_state.id == r.id && stats_state.type == r.type &&
                 stats_state.token == r.token;
        if (ok) {
            stat_job = {r, g.ped_low, g.ped_high, GetTickCount64()};
            stat_pending = true;
            stats_state.busy = true;
            stats_state.status = "Queued for script callback";
        }
        ReleaseSRWLockExclusive(&stats_lock);
        return ok;
    }
    bool request_mission_hash() noexcept override {
        return false;
    }
    vi::wardrobe::Status vi_wardrobe_status() const noexcept override {
        const auto s=snapshot();
        std::lock_guard lock(wardrobe_mutex);
        return wardrobe_controller.status(wardrobe_engine.ready()&&wardrobe_wear_handler&&s.writes_enabled&&!s.in_vehicle);
    }
    bool request_vi_wardrobe(vi::wardrobe::Request r) noexcept override {
        const auto s=snapshot();
        if(!s.writes_enabled||s.in_vehicle||!s.vi_model_key||!vi::appearance_reference::live_clothing(r.item))return false;
        std::lock_guard lock(wardrobe_mutex);
        return wardrobe_engine.ready()&&wardrobe_wear_handler&&writes.load()&&enabled.load()&&
            wardrobe_controller.submit(r,{s.ped_low,s.ped_high,s.vi_model_key},GetTickCount64());
    }
    bool request_player_action(PlayerAction a) noexcept override {
        auto s = snapshot();
        if (!s.writes_enabled || !native::valid_action(a) ||
            !native::extra_available(s.player_extra_mask, a.kind) ||
            ((a.kind == ActionKind::Heading || a.kind == ActionKind::FreezePlayer) && s.in_vehicle) ||
            (teleport_action(a.kind) && (s.teleport_busy || s.spawn_busy || s.sample_age_ms>500 || !s.teleport_position_valid ||
                (a.kind==ActionKind::TeleportWaypoint ? !s.teleport_waypoint_available :
                 a.kind==ActionKind::TeleportGround ? !s.teleport_ground_available : !s.teleport_exact_available))) || (a.kind==ActionKind::FreezePlayer&&s.teleport_busy) ||
            (a.kind == ActionKind::UndoTeleport && !s.undo_teleport) ||
            (a.kind == ActionKind::NeverWanted && !s.wanted_cap_available) ||
            (a.kind == ActionKind::Ragdoll && !s.ragdoll_available))
            return false;
        AcquireSRWLockExclusive(&action_lock);
        bool ok = writes.load() && enabled.load() && pending_size < pending.size();
        if (ok) {
            const native::Guid p{s.ped_low,s.ped_high};
            const native::Guid e=s.in_vehicle?native::Guid{s.teleport_vehicle_low,s.teleport_vehicle_high}:p;
            pending[pending_size++] = {a, s.ped_low, s.ped_high, GetTickCount64(), {p,e,s.in_vehicle}};
            action_status.store("queued");
        }
        ReleaseSRWLockExclusive(&action_lock);
        return ok;
    }
    bool request_animation_action(AnimationAction action) noexcept override {
        const auto s = snapshot();
        if (!s.writes_enabled || !s.player_valid || s.in_vehicle ||
            (action.kind == AnimationActionKind::PlayScenario && !action.scenario_hash) ||
            (action.kind == AnimationActionKind::PlayScenario && !scenario_ready.load()) ||
            (action.kind == AnimationActionKind::Stop && !clear_tasks_ready.load()))
            return false;
        AcquireSRWLockExclusive(&animation_lock);
        const bool ok = enabled.load() && writes.load() && animation_pending_size < animation_pending.size();
        if (ok) animation_pending[animation_pending_size++] = {action, s.ped_low, s.ped_high, GetTickCount64()};
        ReleaseSRWLockExclusive(&animation_lock);
        return ok;
    }
    bool request_weapon_catalog_scan() noexcept override {
        const auto s = snapshot();
        if (!s.player_valid || !enabled.load() || !weapon_backend_ready.load() || item_grant_pending.load() || bank_pending.load())
            return false;
        AcquireSRWLockExclusive(&weapon_lock);
        const bool ok=!item_grant_pending.load()&&!bank_pending.load()&&weapon_backend_ready.load();
        if(ok){weapon_scan_requested.store(true);weapon_status.store("live weapon scan queued");}
        ReleaseSRWLockExclusive(&weapon_lock);
        return ok;
    }
    std::size_t weapon_catalog_size() const noexcept override {
        AcquireSRWLockShared(&weapon_lock);
        const auto n = weapon_catalog_size_value;
        ReleaseSRWLockShared(&weapon_lock);
        return n;
    }
    bool weapon_catalog_entry(std::size_t index, std::uint32_t& hash) const noexcept override {
        AcquireSRWLockShared(&weapon_lock);
        const bool ok = index < weapon_catalog_size_value;
        if (ok) hash = weapon_catalog[index];
        ReleaseSRWLockShared(&weapon_lock);
        return ok;
    }
    bool request_item_grant(std::uint32_t hash, unsigned quantity) noexcept override {
        const auto s=snapshot();
        if(!s.item_grant_available || !vi::inventory::allowed(hash,quantity))return false;
        AcquireSRWLockExclusive(&weapon_lock);
        const bool ok=enabled.load() && writes.load() && item_tx_ready.load() && !inventory_task_busy.load() &&
            !item_grant_pending.load() && !bank_pending.load() && !weapon_queue_size && !weapon_scan_requested.load() && !weapon_give_all_after_scan.load();
        if(ok){
            item_job={hash,s.ped_low,s.ped_high,quantity,GetTickCount64()};
            item_before.store(-1);item_after.store(-1);
            last_item_hash.store(hash);last_item_quantity.store(quantity);
            item_grant_status.store("Item grant queued");
            item_grant_pending.store(true);
        }
        ReleaseSRWLockExclusive(&weapon_lock);
        return ok;
    }
    vi::banking::Status vi_banking_status() const noexcept override {
#ifdef AURORA_INDEPENDENT_DLL
        const auto s=snapshot();
        std::lock_guard lock(bank_mutex);
        auto b=bank_controller.status(bank_engine.capabilities(),s.ped_low,s.ped_high,GetTickCount64(),
            bank_story_player(s)&&s.sample_age_ms<=500);
        if(s.inventory_task_busy||s.weapon_queue_remaining||weapon_scan_requested.load()||weapon_give_all_after_scan.load())
            b.wallet_available=b.bank_available=false;
        return b;
#else
        return {};
#endif
    }
    bool request_vi_banking(vi::banking::Request r) noexcept override {
#ifdef AURORA_INDEPENDENT_DLL
        const auto s=snapshot();
        if(!bank_story_player(s)||s.sample_age_ms>500||!vi::banking::valid(r))return false;
        bool ok=false;
        AcquireSRWLockExclusive(&weapon_lock);
        if(enabled.load()&&writes.load()&&!bank_pending.load()&&!item_grant_pending.load()&&
           !inventory_task_busy.load()&&!weapon_queue_size&&!weapon_scan_requested.load()&&!weapon_give_all_after_scan.load()){
            std::lock_guard lock(bank_mutex);
            ok=bank_controller.enqueue(r,bank_engine.capabilities(),s.ped_low,s.ped_high,GetTickCount64(),true);
            if(ok)bank_pending.store(true);
        }
        ReleaseSRWLockExclusive(&weapon_lock);
        return ok;
#else
        (void)r;return false;
#endif
    }
    bool request_weapon_grant(std::uint32_t hash) noexcept override {
        const auto s = snapshot();
        if (!s.writes_enabled || !hash || !weapon_backend_ready.load()) return false;
        AcquireSRWLockExclusive(&weapon_lock);
        const bool known = std::find(weapon_catalog.begin(),
                                     weapon_catalog.begin() + weapon_catalog_size_value, hash) !=
                           weapon_catalog.begin() + weapon_catalog_size_value;
        bool ok = known && weapon_backend_ready.load() && !item_grant_pending.load() && !bank_pending.load() && weapon_queue_size < weapon_queue.size();
        if (ok) {
            const auto tail = (weapon_queue_head + weapon_queue_size) % weapon_queue.size();
            weapon_queue[tail] = {hash, s.ped_low, s.ped_high, 1ull | (2ull << 32)};
            ++weapon_queue_size;
            weapon_queue_remaining.store(static_cast<std::uint32_t>(weapon_queue_size));
            weapon_status.store("selected weapon queued");
        }
        ReleaseSRWLockExclusive(&weapon_lock);
        return ok;
    }
    bool request_weapon_grant_all() noexcept override {
        const auto s = snapshot();
        if (!s.writes_enabled || !weapon_backend_ready.load()) return false;
        AcquireSRWLockExclusive(&weapon_lock);
        bool ok = true;
        if (item_grant_pending.load() || bank_pending.load() || !weapon_backend_ready.load()) ok=false;
        else if (!weapon_catalog_size_value) {
            weapon_give_all_owner_low.store(s.ped_low);
            weapon_give_all_owner_high.store(s.ped_high);
            weapon_give_all_after_scan.store(true);
            weapon_scan_requested.store(true);
            weapon_status.store("scanning catalogue before Give All");
        } else if (weapon_queue_size != 0 ||
                   weapon_catalog_size_value > weapon_queue.size() - weapon_queue_size) {
            ok = false;
        } else {
            weapon_granted.store(0);
            weapon_skipped.store(0);
            weapon_failed.store(0);
            for (std::size_t i = 0; i < weapon_catalog_size_value; ++i) {
                const auto tail = (weapon_queue_head + weapon_queue_size) % weapon_queue.size();
                weapon_queue[tail] = {weapon_catalog[i], s.ped_low, s.ped_high, 2ull};
                ++weapon_queue_size;
            }
            weapon_queue_remaining.store(static_cast<std::uint32_t>(weapon_queue_size));
            weapon_status.store("giving all live catalogue weapons");
        }
        ReleaseSRWLockExclusive(&weapon_lock);
        return ok;
    }
    VehicleVariants vehicle_variants() const noexcept override {
        const auto s=snapshot();
        if(!s.vehicle_valid||!s.vehicle_presets_available||s.sample_age_ms>500)return {};
        AcquireSRWLockShared(&sample_lock);auto result=variant_cache;ReleaseSRWLockShared(&sample_lock);
        if(result.low!=s.vehicle_low||result.high!=s.vehicle_high)return {};
        return result;
    }
    auto_drive::Status auto_drive_status() const noexcept override {
        auto s=snapshot();std::lock_guard lock(auto_drive_mutex);
        return auto_drive_controller.status(s.writes_enabled&&s.sample_age_ms<=500&&s.vehicle_controls);
    }
    bool request_auto_drive(auto_drive::Request r) noexcept override {
        auto s=snapshot();std::lock_guard lock(auto_drive_mutex);
        if(r.start&&teleport_busy.load())return false;
        return auto_drive_controller.request(r,drive_sample(s),s.writes_enabled&&s.sample_age_ms<=500);
    }
    vehicle_tuning::View vehicle_tuning_view() const noexcept override {
        auto s=snapshot();
        std::lock_guard lock(tuning_view_mutex);
        return s.sample_age_ms<=500&&s.vehicle_valid&&tuning_published.target==tuning_target(s)?tuning_published:vehicle_tuning::View{};
    }
    bool set_vehicle_neon_follow(bool value) noexcept override {neon_follow_enabled.store(value);return true;}
    bool set_custom_neon_follow(bool value) noexcept override {custom_neon_follow_enabled.store(value);return true;}
    bool request_vehicle_action(VehicleAction a) noexcept override {
        if(a.kind==VehicleKind::Cruise)return request_auto_drive({a.on,auto_drive::Mode::Cruise,auto_drive::Style::Calm,a.value*3.6f,{}});
        auto s = snapshot();
        const bool ped_spawn=a.kind==VehicleKind::SpawnPed;
        bool is_spawn = a.kind == VehicleKind::Spawn || ped_spawn;
        const bool spawn_setting = a.kind == VehicleKind::NoKeyOnSpawn || a.kind == VehicleKind::NoTrackerOnSpawn;
        if (s.teleport_busy || !s.vehicle_controls || !native::valid_vehicle_action(a) ||
            (a.kind==VehicleKind::TuningPaint&&!s.vehicle_tuning_rgb_available)||
            (tuning_action(a.kind)&&(!s.vehicle_tuning_available||s.sample_age_ms>500||
                (tuning_mutation(a.kind)&&(!s.vehicle_tuning_write_available||s.vehicle_tracker_working)))) ||
            (is_spawn ? (!(ped_spawn?s.ped_spawn_available:s.spawn_available) || s.spawn_busy || s.in_vehicle || s.sample_age_ms>500) : (!spawn_setting && !s.vehicle_valid)) ||
            (a.kind == VehicleKind::Door && !s.vehicle_doors_available) ||
            (a.kind == VehicleKind::RestoreEngine && !s.vehicle_engine_restore_available) ||
            ((a.kind == VehicleKind::MarkOwned || a.kind == VehicleKind::MarkOwnedRemoveTracker) && !s.vehicle_ownership_available) ||
            (a.kind == VehicleKind::DoorLock && !s.vehicle_lock_available) ||
            ((a.kind == VehicleKind::UnlockNoKey || a.kind == VehicleKind::NoKeyOnSpawn) && !s.vehicle_no_key_available) ||
            (a.kind == VehicleKind::Refuel && !(vehicle_feature_ready.load() & (1u << native::VFuelSet))) ||
            (a.kind == VehicleKind::InfiniteFuel && !s.vehicle_fuel_available) ||
            ((a.kind == VehicleKind::RemoveTracker || a.kind == VehicleKind::MarkOwnedRemoveTracker || a.kind == VehicleKind::NoTrackerOnSpawn) && !s.vehicle_tracker_available) ||
            ((a.kind == VehicleKind::Grip || a.kind == VehicleKind::Jump) && !s.vehicle_physics_available) ||
            ((a.kind == VehicleKind::PresetNext || a.kind == VehicleKind::PresetPrevious || a.kind==VehicleKind::InspectPresets || a.kind==VehicleKind::PresetSelect) && !s.vehicle_presets_available) ||
            (a.kind == VehicleKind::FlipUpright && !s.vehicle_flip_available) ||
            (a.kind == VehicleKind::FixTyres && !s.vehicle_tyres_available) ||
            (a.kind == VehicleKind::OpenAllDoors && !s.vehicle_doors_available) ||
            (a.kind == VehicleKind::Cruise && a.on && !s.vehicle_cruise_available) ||
            (a.kind == VehicleKind::Cruise && !a.on && (!s.vehicle_cruise_active || !s.vehicle_cruise_stop_available)) ||
            (a.kind == VehicleKind::NeonChannels && !s.vehicle_neon_channels_available) ||
            (a.kind == VehicleKind::NeonColour && !s.vehicle_neon_colour_available) ||
            (a.kind == VehicleKind::NeonApply && !s.vehicle_neon_integrated_available))
            return false;
        AcquireSRWLockExclusive(&action_lock);
        bool ok = vehicle_ready.load() && writes.load() && enabled.load() &&
                  vehicle_pending_size < vehicle_pending.size() &&
                  (!is_spawn || (!teleport_busy.load() && spawn_ready.load() && !spawn_busy.load() && (!ped_spawn || (ped_spawn_ready.load()&&ped_spawned_count.load()<32))));
        if (ok) {
            vehicle_pending[vehicle_pending_size++] = {
                a, s.ped_low, s.ped_high, s.vehicle_low, s.vehicle_high, GetTickCount64(),s.vehicle_model};
            if (is_spawn) {
                ped_spawn_request.store(ped_spawn);spawn_busy.store(true);
            }
            if(ped_spawn)ped_spawn_status.store("ped request queued");
            else vehicle_status.store("vehicle request queued");
        }
        ReleaseSRWLockExclusive(&action_lock);
        return ok;
    }
};
Bridge bridge;
using Log = void (*)(const char*) noexcept;
bool read(std::uintptr_t addr, void* data, std::size_t bytes) noexcept {
    SIZE_T got = 0;
    return ReadProcessMemory(GetCurrentProcess(), reinterpret_cast<const void*>(addr), data, bytes, &got) &&
           got == bytes;
}
template <class T> bool read(std::uintptr_t addr, T& value) noexcept {
    return read(addr, &value, sizeof(T));
}
struct Image {
    std::uintptr_t base{};
    DWORD size{};
    wchar_t name[MAX_MODULE_NAME32 + 1]{};
};
bool span_ok(std::uint64_t start, std::uint64_t len, std::uint64_t size) noexcept {
    return start <= size && len <= size - start;
}
bool read_vehicle_hash_array(native::Invoker& inv, native::Guid vehicle, std::size_t native_index,
                             std::vector<std::uint32_t>& values) noexcept {
    values.clear();
    if (native_index >= native::vehicle_tracker_anchors.size() ||
        !(vehicle_tracker_native_ready.load() & (1u << native_index))) return false;
    alignas(16) std::uint64_t output[4]{};
    auto result = inv.invoke<void>(native::vehicle_tracker_anchors[native_index].hash, vehicle,
                                   native::ptr(output));
    if (!result || !output[0]) return false;
    try {
        std::uint64_t item_count = 0;
        if (!read(static_cast<std::uintptr_t>(output[0] + 0x10), item_count) || item_count > 1024) return false;
        if (!item_count) return true;
        std::vector<std::uint32_t> buffer(static_cast<std::size_t>(item_count));
        if (!read(static_cast<std::uintptr_t>(output[0] + 0x28), buffer.data(), buffer.size() * sizeof(std::uint32_t)))
            return false;
        values.reserve(buffer.size());
        for (auto value : buffer) if (value) values.push_back(value);
        return true;
    } catch (...) {
        values.clear();
        return false;
    }
}
native::tracker::Observation observe_tracker(native::Invoker& inv, native::Guid vehicle) noexcept {
    std::uint32_t item = 0;
    const bool slot_read = vehicle_tracker_reader.read_tracker(vehicle, item);
    std::vector<std::uint32_t> fitted;
    if (!read_vehicle_hash_array(inv, vehicle, native::VTrackerItems, fitted)) fitted.clear();
    return native::tracker::observe(slot_read, item, fitted);
}
bool clean_preset(std::uint32_t hash) noexcept {
    return std::binary_search(std::begin(native::tracker_data::kCleanPresets),
                              std::end(native::tracker_data::kCleanPresets), hash);
}
bool tracker_fallback_allowed(std::uint64_t model) noexcept {
    for (const auto& entry : vehicle_catalog) {
        if (entry.key != model) continue;
        if (entry.category == VehicleClass::Emergency || entry.category == VehicleClass::Military ||
            entry.category == VehicleClass::Service) return false;
        std::string_view name(entry.name ? entry.name : "");
        constexpr std::string_view excluded[] = {"police", "sheriff", "taxi", "fire", "ambulance", "military", "service"};
        for (auto token : excluded)
            if (std::search(name.begin(), name.end(), token.begin(), token.end(),
                            [](char a, char b) { return std::tolower(static_cast<unsigned char>(a)) == b; }) != name.end()) return false;
        return true;
    }
    return false;
}
std::uint32_t clean_vehicle_preset(native::Invoker& inv, native::Guid vehicle) noexcept {
    std::vector<std::uint32_t> possible;
    if (read_vehicle_hash_array(inv, vehicle, native::VTrackerPossible, possible)) {
        for (auto preset : possible)
            if (clean_preset(preset) && !native::bodyless_vehicle_preset(preset)) return preset;
    }


    return 0;
}

Image locate(Log log) noexcept {
    Image selected{};
    native::ModuleSelection selection{};
    HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPMODULE | TH32CS_SNAPMODULE32,
                                                GetCurrentProcessId());
    if (snapshot == INVALID_HANDLE_VALUE) {
        log("Native discovery: module snapshot failed");
        return selected;
    }

    MODULEENTRY32W module{};
    module.dwSize = sizeof(module);
    if (Module32FirstW(snapshot, &module)) {
        do {
            const auto base = reinterpret_cast<std::uintptr_t>(module.modBaseAddr);
            IMAGE_DOS_HEADER dos{};
            IMAGE_NT_HEADERS64 nt{};
            if (!base || !read(base, dos) || dos.e_magic != IMAGE_DOS_SIGNATURE || dos.e_lfanew <= 0 ||
                !read(base + static_cast<std::uintptr_t>(dos.e_lfanew), nt) ||
                nt.Signature != IMAGE_NT_SIGNATURE)
                continue;

            const bool x64 = nt.FileHeader.Machine == IMAGE_FILE_MACHINE_AMD64 &&
                             nt.OptionalHeader.Magic == IMAGE_NT_OPTIONAL_HDR64_MAGIC;
            const auto image_size = nt.OptionalHeader.SizeOfImage;
            if (!native::candidate_image(nt.FileHeader.TimeDateStamp, image_size, x64))
                continue;

            selection.consider(base, nt.FileHeader.TimeDateStamp, image_size, x64);
            if (!selection.ambiguous) {
                selected.base = base;
                selected.size = module.modBaseSize;
                wcsncpy_s(selected.name, module.szModule, _TRUNCATE);
            }
        } while (Module32NextW(snapshot, &module));
    }
    CloseHandle(snapshot);

    if (selection.ambiguous || !selection.selected()) {
        selected = {};
        log(selection.ambiguous ? "Native discovery: multiple matching game images; refusing selection"
                                : "Native discovery: no matching game image found");
    }
    return selected;
}

bool validate_weapon_backend(const Image& im, DWORD timestamp) noexcept {
    weapon_backend_ready.store(false);
    weapon_image_base.store(0);
    weapon_scan_requested.store(false);
    weapon_give_all_after_scan.store(false);
    weapon_give_all_owner_low.store(0);
    weapon_give_all_owner_high.store(0);
    AcquireSRWLockExclusive(&weapon_lock);
    weapon_catalog_size_value = 0;
    weapon_queue_head = 0;
    weapon_queue_size = 0;
    weapon_catalog_count.store(0);
    weapon_queue_remaining.store(0);
    ReleaseSRWLockExclusive(&weapon_lock);
    inventory_task_busy.store(false);
    item_grant_pending.store(false);item_tx_ready.store(false);
    item_grant_status.store("Select a consumable");
    last_item_hash.store(0);last_item_quantity.store(0);
    weapon_granted.store(0);
    weapon_skipped.store(0);
    weapon_failed.store(0);
    if (!im.base || timestamp != LiveWeapon::supported_build_timestamp ||
        timestamp != native::expected_build ||
        !span_ok(LiveWeapon::registry_rva, sizeof(std::uintptr_t), im.size)) {
        weapon_status.store("armory unavailable: unsupported game build");
        return false;
    }
    if (!span_ok(kGiveItemNativeRva, 1, im.size) || !span_ok(kPinTaskRva, 1, im.size) ||
        !span_ok(kUnpinTaskRva, 1, im.size)) {
        weapon_status.store("armory unavailable: async inventory task functions outside image");
        return false;
    }
    weapon_image_base.store(im.base);
    weapon_image_size = im.size;
    give_item_handler = reinterpret_cast<Handler>(im.base + kGiveItemNativeRva);
    active_weapon_give = {};
    weapon_tls_slot = -1;
    weapon_backend_ready.store(true);
    weapon_status.store("1.0.2.1 async inventory give verified; scan required");
    return true;
}


void process_weapon_grants_async(const native::Guid& ped, int health) noexcept;
void process_weapon_grants(const native::Guid& ped, int health) noexcept {
    process_weapon_grants_async(ped, health);
}

bool scan_live_weapon_registry(const native::Guid& ped, int health) noexcept {
    const auto base = weapon_image_base.load();
    if (!base || !weapon_backend_ready.load()) return false;
    std::uintptr_t registry = 0, records = 0;
    std::uint16_t registry_count = 0;
    if (!read(base + LiveWeapon::registry_rva, registry) || registry < 0x10000 ||
        registry > std::numeric_limits<std::uintptr_t>::max() - LiveWeapon::registry_count_offset - sizeof(registry_count) ||
        !read(registry + LiveWeapon::registry_records_offset, records) || records < 0x10000 ||
        !read(registry + LiveWeapon::registry_count_offset, registry_count) || registry_count == 0) {
        weapon_status.store("weapon catalogue scan failed: registry not ready or outside safe bounds");
        return false;
    }
    const auto bytes_needed = LiveWeapon::registry_record_first_offset +
                              static_cast<std::size_t>(registry_count) * LiveWeapon::registry_record_size;
    if (records > std::numeric_limits<std::uintptr_t>::max() - bytes_needed) {
        weapon_status.store("weapon catalogue scan failed: registry range overflow");
        return false;
    }
    std::vector<std::uint8_t> raw;
    std::vector<std::uint32_t> parsed;
    try {
        raw.resize(bytes_needed);
        if (!read(records, raw.data(), raw.size())) {
            weapon_status.store("weapon catalogue scan failed: records unreadable");
            return false;
        }
        parsed = LiveWeapon::parse_weapon_records(raw, registry_count);
    } catch (...) {
        weapon_status.store("weapon catalogue scan failed: memory allocation refused");
        return false;
    }
    if (parsed.empty()) {
        weapon_status.store("weapon catalogue scan found no grantable weapon entries");
        return false;
    }

    AcquireSRWLockExclusive(&weapon_lock);
    weapon_catalog_size_value = std::min(parsed.size(), weapon_catalog.size());
    std::copy_n(parsed.begin(), weapon_catalog_size_value, weapon_catalog.begin());
    weapon_catalog_count.store(static_cast<std::uint32_t>(weapon_catalog_size_value));
    if (weapon_give_all_after_scan.exchange(false)) {
        const bool same_player = ped.low == weapon_give_all_owner_low.load() &&
                                 ped.high == weapon_give_all_owner_high.load();
        weapon_give_all_owner_low.store(0);
        weapon_give_all_owner_high.store(0);
        if (!same_player || health <= 0) {
            weapon_status.store("Give All cancelled: player changed or is no longer alive");
        } else if (weapon_catalog_size_value <= weapon_queue.size() - weapon_queue_size) {
            for (std::size_t i = 0; i < weapon_catalog_size_value; ++i) {
                const auto tail = (weapon_queue_head + weapon_queue_size) % weapon_queue.size();
                weapon_queue[tail] = {weapon_catalog[i], ped.low, ped.high, 2ull};
                ++weapon_queue_size;
            }
            weapon_granted.store(0);
            weapon_skipped.store(0);
            weapon_failed.store(0);
            weapon_status.store("catalogue scanned; giving all weapons");
        } else {
            weapon_status.store("catalogue scanned; Give All queue is full");
        }
    } else {
        weapon_status.store("live weapon catalogue scanned; select an item to grant");
    }
    weapon_queue_remaining.store(static_cast<std::uint32_t>(weapon_queue_size));
    ReleaseSRWLockExclusive(&weapon_lock);
    return true;
}


#ifdef AURORA_INDEPENDENT_DLL


std::uint64_t safe_u64(std::uintptr_t address) noexcept {
    std::uint64_t value = 0;
    return read(address, value) ? value : 0;
}
std::uint32_t safe_u32(std::uintptr_t address) noexcept {
    std::uint32_t value = 0;
    return read(address, value) ? value : 0;
}
std::uint64_t game_tls_block(int slot) noexcept {
#ifdef _WIN32
    const auto tls = static_cast<std::uintptr_t>(__readgsqword(0x58));
    return tls ? safe_u64(tls + static_cast<std::uintptr_t>(slot) * sizeof(std::uint64_t)) : 0;
#else
    (void)slot;
    return 0;
#endif
}
bool weapon_program_via(int slot, std::uint64_t& program) noexcept {
    const auto block = game_tls_block(slot);
    const auto context = block ? safe_u64(block + 0x1478) : 0;
    const auto vtable = context ? safe_u64(context) : 0;
    const auto fn = vtable ? safe_u64(vtable + 0x20) : 0;
    const auto base = weapon_image_base.load();
    if (!fn || !base || fn < base || fn >= base + weapon_image_size) return false;
    __try {
        program = reinterpret_cast<std::uint64_t(__fastcall*)(std::uint64_t)>(fn)(context);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        program = 0;
    }
    if (!program) return false;
    const auto program_thread_count = safe_u32(static_cast<std::uintptr_t>(program) + 0x144);
    const auto table = safe_u64(static_cast<std::uintptr_t>(program) + 0x148);
    return program_thread_count > 0 && program_thread_count <= 64 && table >= 0x10000;
}
std::uint64_t current_weapon_program() noexcept {
    std::uint64_t program = 0;
    if (weapon_tls_slot >= 0 && weapon_program_via(weapon_tls_slot, program)) return program;
    for (int slot = 0; slot < 128; ++slot) {
        if (weapon_program_via(slot, program)) {
            weapon_tls_slot = slot;
            return program;
        }
    }
    return 0;
}
std::uint32_t weapon_task_token(std::uint64_t program) noexcept {
    static std::uint64_t cached_program = 0;
    static std::uint32_t cached_token = 0;
    if (program == cached_program && cached_token) return cached_token;
    const auto table = safe_u64(static_cast<std::uintptr_t>(program) + 0x148);
    const auto program_thread_count = safe_u32(static_cast<std::uintptr_t>(program) + 0x144);
    if (!table || !program_thread_count || program_thread_count > 64) return 0;
    alignas(16) std::array<std::uint8_t, 136 * 1024> chunk{};
    for (std::uint32_t i = 0; i < program_thread_count; ++i) {
        const auto entry = static_cast<std::uintptr_t>(table + std::uint64_t(i) * 24ull);
        const auto owner = safe_u64(entry);
        const auto records = owner ? safe_u64(static_cast<std::uintptr_t>(owner) + 0x30) : 0;
        const auto first = safe_u32(entry + 0x10);
        const auto last = safe_u32(entry + 0x14);
        if (!records || last <= first || last - first > 200000) continue;
        for (std::uint32_t base = first; base < last;) {
            const auto n = std::min<std::uint32_t>(1024, last - base);
            const auto bytes = static_cast<std::size_t>(n) * 136;
            const auto address = static_cast<std::uintptr_t>(records + std::uint64_t(base - first) * 136ull);
            if (!read(address, chunk.data(), bytes)) break;
            for (std::uint32_t t = 0; t < n; ++t) {
                std::uint64_t hash = 0;
                std::memcpy(&hash, chunk.data() + std::size_t(t) * 136 + 0x10, sizeof(hash));
                if (hash == kWeaponGiveTaskType) {
                    cached_program = program;
                    cached_token = base + t;
                    return cached_token;
                }
            }
            base += n;
        }
    }
    return 0;
}
std::uint64_t resolve_weapon_task(std::uint32_t handle) noexcept {
    const auto block = weapon_tls_slot >= 0 ? game_tls_block(weapon_tls_slot) : 0;
    const auto heap = block ? safe_u64(block + 0x1470) : 0;
    const auto slots = heap ? safe_u64(heap + 0x1610) : 0;
    const auto stride = heap ? safe_u32(heap + 0x161C) : 0;
    if (!slots || !stride) return 0;
    return safe_u64(static_cast<std::uintptr_t>(slots + std::uint64_t((handle >> 4) & 0xFFFFFF) * stride)) &
           0x00FFFFFFFFFFFFFFull;
}
bool pin_weapon_task(std::uint64_t task, std::array<std::uint64_t, 4>& holder) noexcept {
    holder = {};
    const auto base = weapon_image_base.load();
    if (!base || !task) return false;
    __try {
        reinterpret_cast<void(__fastcall*)(void*, void*)>(base + kPinTaskRva)(holder.data(), reinterpret_cast<void*>(task));
    } __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
    return static_cast<std::uint32_t>(holder[0]) != 0;
}
void unpin_weapon_task() noexcept {
    const auto base = weapon_image_base.load();
    if (!base || !active_weapon_give.handle) return;
    __try {
        reinterpret_cast<void(__fastcall*)(void*, void*)>(base + kUnpinTaskRva)(active_weapon_give.holder.data(), nullptr);
    } __except (EXCEPTION_EXECUTE_HANDLER) {}
}
bool start_weapon_give(const WeaponGrantJob& job, const native::Guid& ped) noexcept {
    if (!give_item_handler || job.ped_low != ped.low || job.ped_high != ped.high) return false;
    const auto program = current_weapon_program();
    if (!program) return false;
    const auto token = weapon_task_token(program);
    if (!token) return false;

    alignas(16) auto args = LiveWeapon::make_give_item_args(
        ped.low, ped.high, job.hash, job.landing, token);
    alignas(16) std::array<std::uint64_t, 4> result{};

    native::Context context{};
    context.args = args.data();
    context.result = result.data();
    context.slots = static_cast<std::int32_t>(args.size());
    context.tail = 4;
    if (!guarded(give_item_handler, &context) || !result[0]) return false;
    std::array<std::uint64_t, 4> holder{};
    if (!pin_weapon_task(result[0], holder)) return false;
    active_weapon_give = {};
    active_weapon_give.handle = static_cast<std::uint32_t>(holder[0]);
    active_weapon_give.hash = job.hash;
    active_weapon_give.ped_low = ped.low;
    active_weapon_give.ped_high = ped.high;
    active_weapon_give.holder = holder;
    active_weapon_give.active = true;
    return true;
}
void process_weapon_grants_async(const native::Guid& ped, int health) noexcept {
    if (item_grant_pending.load() || bank_pending.load() || !weapon_backend_ready.load() || !give_item_handler) return;
    if (active_weapon_give.active) {
        auto& report=weapon_status;
        const auto task=resolve_weapon_task(active_weapon_give.handle);
        const auto state=task?safe_u64(static_cast<std::uintptr_t>(task)+0x10):0;
        const auto code=static_cast<std::uint32_t>((state>>16)&0xFF);
        if(code>=5){
            std::uint64_t error=0;
            const bool ok=code==5 && read(static_cast<std::uintptr_t>(task)+0x20,error) && !error;
            unpin_weapon_task();
            active_weapon_give={};
            if(ok)weapon_granted.fetch_add(1);else weapon_failed.fetch_add(1);
            report.store(ok?"Weapon inventory transaction completed":"Game rejected weapon inventory transaction");
            inventory_task_busy.store(false);
        }else if(++active_weapon_give.frames>90){
            weapon_failed.fetch_add(1);
            report.store("Inventory task timed out; retained, restart game before retrying");
            weapon_backend_ready.store(false);
            AcquireSRWLockExclusive(&weapon_lock);
            weapon_queue_head=0;weapon_queue_size=0;weapon_queue_remaining.store(0);
            ReleaseSRWLockExclusive(&weapon_lock);
        }
        return;
    }
    WeaponGrantJob job{};
    bool have=false;
    AcquireSRWLockExclusive(&weapon_lock);
    if(weapon_queue_size && (health<=0 || !writes.load() || weapon_queue[weapon_queue_head].ped_low!=ped.low || weapon_queue[weapon_queue_head].ped_high!=ped.high)){
        weapon_queue_head=0;weapon_queue_size=0;weapon_queue_remaining.store(0);
        weapon_status.store("Inventory queue cancelled: player unavailable or changed");
    }
    if(weapon_queue_size){
        job=weapon_queue[weapon_queue_head];
        weapon_queue_head=(weapon_queue_head+1)%weapon_queue.size();
        --weapon_queue_size;
        inventory_task_busy.store(true);
        weapon_queue_remaining.store(static_cast<std::uint32_t>(weapon_queue_size));
        have=true;
    }
    ReleaseSRWLockExclusive(&weapon_lock);
    if(!have)return;
    auto& report=weapon_status;
    if(!start_weapon_give(job,ped)){
        weapon_failed.fetch_add(1);
        inventory_task_busy.store(false);
        report.store("Could not start inventory transaction");
        return;
    }
    report.store("Waiting for game inventory transaction");
}

std::array<Handler, native::anchors.size()> handlers{};
std::array<Handler, native::stat_anchors.size()> stat_handlers{};
std::uintptr_t stats_global = 0;
std::array<Handler, native::player_anchors.size()> player_handlers{};
std::array<Handler, native::extra_player_anchors.size()> extra_player_handlers{};
std::array<Handler, native::wanted_anchors.size()> wanted_handlers{};
native::WantedCap wanted_cap;
std::array<Handler, native::heat_anchors.size()> heat_handlers{};
Handler ragdoll_handler = nullptr;
std::array<Handler, native::vehicle_extra_anchors.size()> vehicle_extra_handlers{};
std::array<Handler, native::vehicle_anchors.size()> vehicle_handlers{};
std::array<Handler, native::vehicle_feature_anchors.size()> vehicle_feature_handlers{};
std::array<Handler, native::vehicle_tracker_anchors.size()> vehicle_tracker_handlers{};
std::array<Handler, native::vehicle_physics_anchors.size()> vehicle_physics_handlers{};
std::array<Handler, native::vehicle_optional_action_anchors.size()> vehicle_optional_action_handlers{};
struct VehicleFeatureJob { native::Guid vehicle{}; ULONGLONG born = 0; unsigned next = 0; bool active = false; };
std::array<VehicleFeatureJob, 64> no_key_jobs{};
struct TrackerJob {
    native::Guid vehicle{}, owner{};
    std::uint64_t model = 0;
    native::tracker::Watch watch{};
    bool manual = false, combined = false;
    const char* message = "";
};
std::array<TrackerJob, 64> tracker_jobs{};
TrackerJob* tracker_slot_for(native::Guid vehicle, bool manual) noexcept {
    TrackerJob* free = nullptr;
    TrackerJob* previous = nullptr;
    for (auto& entry : tracker_jobs) {
        if (native::same(entry.vehicle, vehicle)) {
            if (entry.watch.active()) return manual && !entry.manual ? &entry : nullptr;
            previous = &entry;
        }
        if (!entry.watch.active() && !free) free = &entry;
    }
    return previous ? previous : free;
}
void start_tracker_job(TrackerJob& job, native::Guid vehicle, native::Guid owner,
                       std::uint64_t model, ULONGLONG now, bool manual, bool combined = false) noexcept {
    job = {vehicle, owner, model, {}, manual, combined};
    job.watch.start(now, !manual);
    job.message = combined ? "Ownership flags sent; checking and removing tracker" : "Checking and removing tracker";
}
native::EntitySpawn entity_spawn;
std::array<Handler,native::ped_spawn::required.size()> ped_spawn_handlers{};
native::ped_spawn::Registry ped_registry;
Handler original_ped = nullptr;
std::atomic_bool busy{false};
Log bridge_log = nullptr;
vi_sampling::Cadence sampling_cadence;
std::uint64_t samples = 0;
unsigned clock_samples = 0;
std::int32_t validated_script_thread = 0;

bool guarded(Handler handler, native::Context* c) noexcept {
    __try {
        handler(c);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
bool read_ped(native::Context* c, native::Guid* g) noexcept {
    __try {
        if (!c || c->slots != 0 || !c->result)
            return false;
        std::memcpy(g, c->result, sizeof(*g));
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
native::Error black_hole_backend(void*,native::Hash h,native::Context& c) noexcept {
    if(!enabled.load()||!writes.load()||!black_hole_ready.load())return native::Error::disabled;
    for(size_t j=0;j<vi_black_hole::required.size();++j)if(vi_black_hole::required[j]==h){
        if(!black_hole_handlers[j])return native::Error::unknown_hash;
        if(!guarded(black_hole_handlers[j],&c)){black_hole_ready.store(false);return native::Error::backend_fault;}
        return native::Error::ok;
    }
    return native::Error::unknown_hash;
}
native::Error custom_underglow_backend(void*,native::Hash h,native::Context& c) noexcept {
    if(!enabled.load()||!writes.load()||!custom_underglow_ready.load())return native::Error::disabled;
    for(std::size_t j=0;j<vi_custom_underglow::hashes.size();++j)if(h==vi_custom_underglow::hashes[j]){
        if(!custom_underglow_handlers[j])return native::Error::unknown_hash;
        if(!guarded(custom_underglow_handlers[j],&c)){
            if(j==2)custom_dimensions_ready.store(false);else custom_underglow_ready.store(false);
            if(bridge_log)bridge_log(j==2?"Custom underglow: dimensions fault; using default placement":"Custom underglow: native fault; draw disabled");
            return native::Error::backend_fault;
        }return native::Error::ok;
    }return native::Error::unknown_hash;
}
native::Error backend(void*, native::Hash h, native::Context& c) noexcept {
    if (!enabled.load())
        return native::Error::disabled;

    for (std::size_t i = 1; i <= 8; ++i)
        if (native::anchors[i].hash == h) {
            if (!handlers[i] || !guarded(handlers[i], &c)) {
                if (bridge_log) {
                    char msg[160]{};
                    std::snprintf(msg, sizeof(msg), "Native call fault: %s", native::anchors[i].name);
                    bridge_log(msg);
                }
                return native::Error::backend_fault;
            }
            return native::Error::ok;
        }
    if (writes.load())
        for (std::size_t i = 0; i < player_handlers.size(); ++i)
            if (native::player_anchors[i].hash == h) {
                if (!player_handlers[i] || !guarded(player_handlers[i], &c)) {
                    if (bridge_log) {
                        char msg[160]{};
                        std::snprintf(msg, sizeof(msg), "Player native fault: %s",
                                      native::player_anchors[i].name);
                        bridge_log(msg);
                    }
                    writes.store(false);
                    return native::Error::backend_fault;
                }
                return native::Error::ok;
            }
    if (writes.load())
        for (std::size_t i = 0; i < extra_player_handlers.size(); ++i)
            if (native::extra_player_anchors[i].hash == h) {
                const auto bit = 1u << i;
                if (!(extra_player_ready.load() & bit))
                    return native::Error::disabled;
                if (!extra_player_handlers[i] || !guarded(extra_player_handlers[i], &c)) {
                    extra_player_ready.fetch_and(~bit);
                    if (i == 2)
                        ammo_requested.store(false);
                    if (i == 18 || i == 19) {
                        accuracy_requested.store(false);
                        accuracy_override.forget();
                    }
                    if (i == 13) spawn_ready.store(false);
                    if (bridge_log) {
                        char msg[180]{};
                        std::snprintf(msg, sizeof(msg), "Optional player native fault: %s; control disabled",
                                      native::extra_player_anchors[i].name);
                        bridge_log(msg);
                    }
                    return native::Error::backend_fault;
                }
                return native::Error::ok;
            }
    if (writes.load() && h == native::ragdoll_anchor.hash) {
        if (!ragdoll_ready.load())
            return native::Error::disabled;
        if (!ragdoll_handler || !guarded(ragdoll_handler, &c)) {
            ragdoll_ready.store(false);
            if (bridge_log)
                bridge_log("Ragdoll native fault; ragdoll controls disabled");
            return native::Error::backend_fault;
        }
        return native::Error::ok;
    }
    if (writes.load() && h == kTaskStartScenarioInPlaceHash) {
        if (!scenario_ready.load() || !scenario_handler) return native::Error::disabled;
        if (!guarded(scenario_handler, &c)) {
            scenario_ready.store(false);
            if (bridge_log) bridge_log("Scenario playback native fault; scenario playback disabled");
            return native::Error::backend_fault;
        }
        return native::Error::ok;
    }
    if (writes.load() && h == kClearPedTasks) {
        if (!clear_tasks_ready.load() || !clear_tasks_handler) return native::Error::disabled;
        if (!guarded(clear_tasks_handler, &c)) {
            clear_tasks_ready.store(false);
            if (bridge_log) bridge_log("Task clear native fault; animation stop disabled");
            return native::Error::backend_fault;
        }
        return native::Error::ok;
    }
    if (writes.load() && vehicle_ready.load())
        for (std::size_t i = 0; i < vehicle_extra_handlers.size(); ++i)
            if (native::vehicle_extra_anchors[i].hash == h) {
                auto& available = i < 2 ? doors_ready : (i == 2 ? engine_restore_ready : (i < 5 ? ownership_ready : lock_ready));
                if (!available.load())
                    return native::Error::disabled;
                if (!vehicle_extra_handlers[i] || !guarded(vehicle_extra_handlers[i], &c)) {
                    available.store(false);
                    if (bridge_log)
                        bridge_log("Optional vehicle native fault; related controls disabled");
                    return native::Error::backend_fault;
                }
                return native::Error::ok;
            }
    if (writes.load())
        for (std::size_t i = 0; i < heat_handlers.size(); ++i)
            if (native::heat_anchors[i].hash == h) {
                const auto bit = 1u << i;
                if (!(heat_ready.load() & bit))
                    return native::Error::disabled;
                if (!heat_handlers[i] || !guarded(heat_handlers[i], &c)) {
                    heat_ready.fetch_and(~bit);
                    if (bridge_log)
                        bridge_log("Optional wanted score/report native fault; related control disabled");
                    return native::Error::backend_fault;
                }
                return native::Error::ok;
            }
    if (writes.load() && wanted_cap_ready.load())
        for (std::size_t i = 0; i < wanted_handlers.size(); ++i)
            if (native::wanted_anchors[i].hash == h) {
                if (!wanted_handlers[i] || !guarded(wanted_handlers[i], &c)) {
                    if (bridge_log)
                        bridge_log("Wanted cap native fault; cap controls disabled; restart game if "
                                   "restoration is needed");
                    wanted_cap_ready.store(false);
                    return native::Error::backend_fault;
                }
                return native::Error::ok;
            }
    if (writes.load() && vehicle_ready.load())
        for (std::size_t i = 0; i < vehicle_feature_handlers.size(); ++i)
            if (native::vehicle_feature_anchors[i].hash == h) {
                const auto bit = 1u << i;
                if (!(vehicle_feature_ready.load() & bit))
                    return native::Error::disabled;
                if (!vehicle_feature_handlers[i] || !guarded(vehicle_feature_handlers[i], &c)) {
                    vehicle_feature_ready.fetch_and(~bit);
                    if (bridge_log)
                        bridge_log("Optional vehicle feature native fault; that feature is disabled");
                    return native::Error::backend_fault;
                }
                return native::Error::ok;
            }
    if (writes.load() && vehicle_ready.load())
        for (std::size_t i = 0; i < vehicle_tracker_handlers.size(); ++i)
            if (native::vehicle_tracker_anchors[i].hash == h) {
                if (!(vehicle_tracker_native_ready.load() & (1u << i))) return native::Error::disabled;
                if (!vehicle_tracker_handlers[i] || !guarded(vehicle_tracker_handlers[i], &c)) {
                    vehicle_tracker_native_ready.fetch_and(~(1u << i));
                    if (bridge_log) bridge_log("Vehicle tracker native fault; tracker preset support disabled");
                    return native::Error::backend_fault;
                }
                return native::Error::ok;
            }
    if (writes.load() && vehicle_ready.load())
        for (std::size_t i = 0; i < vehicle_optional_action_handlers.size(); ++i)
            if (native::vehicle_optional_action_anchors[i].hash == h) {
                const std::uint32_t bit = 1u << i;
                if (!(vehicle_optional_action_ready.load() & bit)) return native::Error::disabled;
                if (!vehicle_optional_action_handlers[i] || !guarded(vehicle_optional_action_handlers[i], &c)) {
                    const std::uint32_t clear = i < native::VFixTyre ? native::vehicle_flip_ready_mask : bit;
                    vehicle_optional_action_ready.fetch_and(~clear);
                    if (bridge_log) bridge_log("Optional vehicle action native fault; related feature disabled");
                    return native::Error::backend_fault;
                }
                return native::Error::ok;
            }
    if (writes.load() && vehicle_ready.load())
        for (std::size_t i = 0; i < vehicle_physics_handlers.size(); ++i)
            if (native::vehicle_physics_anchors[i].hash == h) {
                const std::uint32_t bit = 1u << i;
                if (!(vehicle_physics_native_ready.load() & bit) || !vehicle_physics_handlers[i])
                    return native::Error::disabled;
                if (!guarded(vehicle_physics_handlers[i], &c)) {
                    const std::uint32_t mask = vehicle_physics_native_ready.fetch_and(~bit) & ~bit;
                    const std::uint32_t full_mask = (1u << vehicle_physics_handlers.size()) - 1u;
                    vehicle_physics_ready.store(mask == full_mask);
                    vehicle_grip_requested.store(false);
                    if (bridge_log) bridge_log("Vehicle physics native fault; dependent physics controls disabled");
                    return native::Error::backend_fault;
                }
                return native::Error::ok;
            }
    if(writes.load()&&ped_spawn_ready.load())
        for(std::size_t i=0;i<ped_spawn_handlers.size();++i)if(native::ped_spawn::required[i].hash==h){
            if(!ped_spawn_handlers[i]||!guarded(ped_spawn_handlers[i],&c)){ped_spawn_ready.store(false);return native::Error::backend_fault;}
            return native::Error::ok;
        }
    if (writes.load() && vehicle_ready.load())
        for (std::size_t i = 0; i < vehicle_handlers.size(); ++i)
            if (native::vehicle_anchors[i].hash == h) {
                if (i >= native::vehicle_modifier_count && !spawn_ready.load())
                    return native::Error::disabled;
                if (!vehicle_handlers[i] || !guarded(vehicle_handlers[i], &c)) {
                    if (bridge_log) {
                        char msg[160]{};
                        std::snprintf(msg, sizeof(msg), "Vehicle native fault: %s; vehicle backend disabled",
                                      native::vehicle_anchors[i].name);
                        bridge_log(msg);
                    }
                    vehicle_ready.store(false);
                    spawn_ready.store(false);
                    vehicle_status.store("vehicle native fault; restart game");
                    return native::Error::backend_fault;
                }
                return native::Error::ok;
            }
    if (writes.load() && stats_ready.load())
        for (std::size_t i = 0; i < stat_handlers.size(); ++i)
            if (native::stat_anchors[i].hash == h) {
                if (!stat_handlers[i] || !guarded(stat_handlers[i], &c)) {
                    stats_ready.store(false);
                    if (bridge_log)
                        bridge_log("Stat native fault; stats disabled until restart");
                    return native::Error::backend_fault;
                }
                return native::Error::ok;
            }
    return native::Error::unknown_hash;
}
native::Error teleport_backend(void*,native::Hash h,native::Context& c) noexcept {
    if(!enabled.load())return native::Error::disabled;
    if(h==native::anchors[4].hash)return backend(nullptr,h,c);
    for(size_t i=0;i<teleport_handlers.size();++i)if(vi_teleport::required[i].hash==h){
        if(!teleport_handlers[i]||!(teleport_mask.load()&(1u<<i)))return native::Error::unknown_hash;
        if(!guarded(teleport_handlers[i],&c)){teleport_mask.fetch_and(~(1u<<i));return native::Error::backend_fault;}
        return native::Error::ok;
    }return native::Error::unknown_hash;
}
void fault() noexcept {
    writes.store(false);
    enabled.store(false);
    cancel_banking();
    status.store("read-only probe stopped; restart with off");
    if (bridge_log)
        bridge_log("Native read-only probe failed validation or faulted; further calls disabled");
}
void update_spawn(native::EntitySpawn::Update u) noexcept {
    using S = native::EntitySpawn::ResultState;
    if (u.state == S::Idle)
        return;
    if(ped_spawn_request.load()){
        ped_spawn_status.store(u.message);if(bridge_log)bridge_log(u.message);
        if(u.state==S::Success){++ped_spawn_completed;ped_registry.add(u.spawned_ped,u.model);ped_spawned_count.store(ped_registry.count);ped_spawn_request.store(false);spawn_busy.store(false);}
        if(u.state==S::Failed){++ped_spawn_failed;ped_spawn_request.store(false);spawn_busy.store(false);}
        if(u.state==S::Blocked){++ped_spawn_failed;ped_spawn_ready.store(false);spawn_ready.store(false);spawn_busy.store(true);}
        return;
    }
    if(native::valid_ped(u.vehicle)){std::lock_guard lock(black_hole_mutex);black_hole_controller.protect_vehicle(u.vehicle);}
    vehicle_status.store(u.message);
    if (bridge_log)
        bridge_log(u.message);
    if (u.state == S::Success) {


        if (u.claim == native::SpawnClaim::Sent) {
            if (bridge_log)
                bridge_log("Spawn ownership flags sent; persistent ownership and sale eligibility unverified");
            if (std::string_view(u.message).find("failed") == std::string_view::npos &&
                std::string_view(u.message).find("not confirmed") == std::string_view::npos)
                vehicle_status.store("vehicle spawned; ownership flags sent; sale eligibility unverified");
        } else {
            const char* warning = u.claim == native::SpawnClaim::Failed
                ? "vehicle spawned; ownership flags failed (possibly partial); check vehicle"
                : "vehicle spawned; ownership flags not confirmed; unavailable or player changed";
            vehicle_status.store(warning);
            if (bridge_log)
                bridge_log(warning);
        }
        ++vehicle_completed;
        spawned_model.store(u.model);
        spawn_busy.store(false);
    }
    if (u.state == S::Failed) {
        ++vehicle_failed;
        spawn_busy.store(false);
    }
    if (u.state == S::Blocked) {
        ++vehicle_failed;
        spawn_ready.store(false);
        spawn_busy.store(true);
    }
}
bool drive_manual_input() noexcept {
    DWORD pid=0;GetWindowThreadProcessId(GetForegroundWindow(),&pid);if(pid!=GetCurrentProcessId())return false;
    for(int key:std::array<int,9>{'W','A','S','D',VK_UP,VK_DOWN,VK_LEFT,VK_RIGHT,VK_SPACE})if(GetAsyncKeyState(key)&0x8000)return true;
    using GetState=DWORD (WINAPI*)(DWORD,XINPUT_STATE*);
    static const auto get_state=[]() noexcept -> GetState {
        for(const wchar_t* dll:{L"xinput1_4.dll",L"xinput9_1_0.dll",L"xinput1_3.dll"}){
            const auto module=GetModuleHandleW(dll);if(module)if(auto f=GetProcAddress(module,"XInputGetState"))return reinterpret_cast<GetState>(f);}
        return nullptr;
    }();
    if(get_state)for(DWORD j=0;j<4;++j){XINPUT_STATE state{};if(get_state(j,&state)==ERROR_SUCCESS){const auto& p=state.Gamepad;
        if(std::abs(int(p.sThumbLX))>12000||std::abs(int(p.sThumbLY))>12000||p.bLeftTrigger>100||p.bRightTrigger>100)return true;}}
    return false;
}
struct TuningPort {
    native::Invoker& inv;
    static native::Guid guid(vehicle_tuning::Target t) noexcept {return {t.low,t.high};}
    vehicle_tuning::Slots slots(vehicle_tuning::Target t) noexcept {return vehicle_tracker_reader.read_list<256>(guid(t));}
    vehicle_tuning::Parts parts(vehicle_tuning::Target t,std::uint32_t slot) noexcept {return vehicle_tracker_reader.read_list<2048>(guid(t),slot);}
    std::optional<std::uint32_t> read(vehicle_tuning::Target t,std::uint32_t slot) noexcept {
        std::uint32_t item=0;if(!vehicle_tracker_reader.read_slot(guid(t),slot,item))return std::nullopt;return item;
    }
    std::optional<std::uint32_t> rgb(std::uint32_t item) noexcept {return native::purchasable_paint_rgb(inv,item);}
    bool fit(vehicle_tuning::Target t,std::uint32_t item) noexcept {return native::fit_vehicle_part(inv,guid(t),item);}
    bool remove(vehicle_tuning::Target t,std::uint32_t item) noexcept {
        return bool(inv.invoke<void>(native::vehicle_feature_anchors[native::VRemovePart].hash,guid(t),item));
    }
};
void publish_tuning() noexcept {
    std::lock_guard lock(tuning_view_mutex);tuning_published=tuning_controller.view();
}
bool apply_factory_neon(native::Invoker& inv,GameSnapshot& s,std::uint64_t packed,bool illuminate) noexcept {
    const native::Guid current{s.vehicle_low,s.vehicle_high};
    std::uintptr_t address=0;
    if(!s.vehicle_valid||!vi_neon::valid(packed)||!vehicle_tracker_reader.resolve_vehicle_address(current,address)){
        vehicle_status.store("Underglow target or settings unavailable");return false;
    }
    const auto mask=unsigned(packed>>24);
    if(const auto error=vehicle_neon_controller.preflight_error(address,mask!=0,illuminate)){vehicle_status.store(error);return false;}
    const auto result=vi_neon::apply(packed,illuminate,
        [&](const auto& c){return vehicle_neon_controller.set_flags(address,c,illuminate);},
        [&](const auto& c){return vehicle_neon_controller.set_channels(address,c);},
        [&](vi_neon::Rgb rgb){return vehicle_neon_controller.set_colour(address,rgb[0],rgb[1],rgb[2]);},
        [&]{return vehicle_neon_controller.illuminate(address);},
        [&]() -> std::optional<bool>{
            if(!(vehicle_optional_action_ready.load()&(1u<<native::VSuppressNeons)))return std::nullopt;
            return bool(inv.invoke<void>(native::vehicle_optional_action_anchors[native::VSuppressNeons].hash,current,false));
        },
        [&]{const auto actual=vehicle_neon_controller.read_channels(address);
            s.vehicle_neon_readback_valid=actual.has_value();s.vehicle_neon_live_mask=actual.value_or(0);return actual;});
    const bool ok=vi_neon::complete(result,mask,illuminate)&&vi_neon::confirmed(result,mask);
    vehicle_status.store(ok?(mask?"Underglow channels confirmed; RGB sent, visual check needed":"Underglow channels off confirmed"):
        !vi_neon::complete(result,mask,illuminate)?"Underglow dispatch incomplete":"Underglow channel readback unconfirmed");
    if(bridge_log){
        char msg[200]{};std::snprintf(msg,sizeof(msg),"Underglow requested=%u flags=%d channels=%d rgb=%d lights=%d actual=%d",
            mask,int(result.flags),int(result.channels),int(result.colour),int(result.lighting),result.actual?int(*result.actual):-1);
        bridge_log(msg);
    }
    return ok;
}
void vehicle_tick(native::Invoker& inv, native::Guid ped, GameSnapshot& s, ULONGLONG now) noexcept {
    if (!vehicle_ready.load()) { auto_repair_requested.store(false); auto_protect_requested.store(false); std::lock_guard lock(auto_drive_mutex);auto_drive_controller.suspend();return; }

    static ULONGLONG last_registry_prune=0;
    if(writes.load()&&ped_spawn_ready.load()&&ped_registry.count&&now-last_registry_prune>=1000){
        last_registry_prune=now;
        ped_registry.prune([&](const native::ped_spawn::Record& r){
            if(native::same(r.entity,ped))return 0;
            auto exists=inv.invoke<bool>(native::vh(native::VExists),r.entity);if(!exists)return -1;if(!exists.value)return 0;
            auto model=inv.invoke<uint64_t>(native::anchors[7].hash,r.entity);if(!model)return -1;return model.value==r.model?1:0;
        });
        ped_spawned_count.store(ped_registry.count);
    }
    if (!native::read_vehicle(inv, ped, s)) {
        vehicle_ready.store(false);
        spawn_ready.store(false);
        vehicle_grip_requested.store(false);
        vehicle_status.store("vehicle readback failed; restart game");
        {std::lock_guard lock(auto_drive_mutex);auto_drive_controller.suspend();}
        if (bridge_log)
            bridge_log("Vehicle diagnostics failed; backend disabled");
        return;
    }
    if(s.vehicle_valid&&speedometer_requested.load()&&(vehicle_optional_action_ready.load()&(1u<<native::VReadFuel))){
        if(const auto fraction=native::read_fuel_fraction(inv,{s.vehicle_low,s.vehicle_high}))
            s.vehicle_fuel_fraction=*fraction;
    }
    {std::lock_guard lock(auto_drive_mutex);
        auto ds=drive_sample(s);ds.ready=s.player_valid&&s.extras_valid&&s.health>0&&writes.load();ds.vehicle=s.vehicle_valid;
        vi_auto_drive::Port drive{inv,drive_manual_input};
        auto_drive_controller.tick(drive,ds,vi_auto_drive::capabilities(vehicle_optional_action_ready.load(),vehicle_physics_native_ready.load()));
    }
    s.vehicle_neon_readback_valid=false;
    if(s.vehicle_valid && vehicle_neon_controller.channels_available()) {
        std::uintptr_t address=0;
        if(vehicle_tracker_reader.resolve_vehicle_address({s.vehicle_low,s.vehicle_high},address))
            if(const auto actual=vehicle_neon_controller.read_channels(address)) {
                s.vehicle_neon_live_mask=*actual;s.vehicle_neon_readback_valid=true;
            }
    }
    const auto vt=tuning_target(s);
    tuning_controller.bind(vt);
    if(teleport_busy.load()){publish_tuning();return;}
    TuningPort tuning_port{inv};
    tuning_controller.tick(tuning_port,now);
    if(tuning_controller.take_changed()&&bridge_log)bridge_log(tuning_controller.view().message);
    publish_tuning();
    if((s.vehicle_valid||!s.in_vehicle)&&neon_follow.due(vt,now,neon_follow_enabled.load())&&
        native::road_vehicle_model(s.vehicle_model)&&vehicle_neon_controller.integrated_available()){

        const auto ok=apply_factory_neon(inv,s,neon_follow.packed,neon_follow.illuminate);
        if(bridge_log)bridge_log(ok?"Saved factory neon profile applied to current vehicle":"Saved factory neon profile unconfirmed on current vehicle");
    }
    s.vehicle_neon_profile_valid=neon_follow.valid;
    s.vehicle_neon_profile=neon_follow.packed;
    if(custom_neon_follow_enabled.load()&&custom_neon_armed.load()&&custom_underglow_ready.load()){
        std::lock_guard lock(custom_underglow_mutex);
        if(custom_neon_armed.load()&&custom_neon_follow_enabled.load()){
            auto& carry=custom_neon_carry;
            if(!s.in_vehicle){carry.target.low=carry.target.high=carry.target.model=0;carry.attempted=false;carry.since=0;}
            else if(vt.valid()){
                if(vt.ped_low!=carry.target.ped_low||vt.ped_high!=carry.target.ped_high){
                    custom_neon_armed.store(false);custom_underglow_controller.stop("Custom underglow stopped: character changed");publish_custom_underglow();
                }else if(vt!=carry.target){carry.target=vt;carry.since=now;carry.attempted=false;}
                else if(!carry.attempted&&now-carry.since>=300){
                    carry.attempted=true;
                    if(native::road_vehicle_model(vt.model)){
                        custom_underglow_controller.start(carry.settings,ped,{vt.low,vt.high},vt.model,now);
                        publish_custom_underglow();
                    }
                }
            }
        }
    }
    if (auto_repair_requested.load()) {
        const native::Guid current{s.vehicle_low, s.vehicle_high};
        if (!s.vehicle_valid || s.health <= 0 || !native::same(ped, repair_ped) || !native::same(current, repair_vehicle)) {
            auto_repair_requested.store(false);
        } else if (now - last_repair >= 1000) {
            last_repair = now;
            if (!native::modify_vehicle(inv, current, {VehicleKind::Repair})) {
                auto_repair_requested.store(false);
                vehicle_status.store("auto repair failed; disabled");
            }
        }
    }
    if (auto_protect_requested.load()) {
        const native::Guid current{s.vehicle_low, s.vehicle_high};
        if (!s.vehicle_valid || s.health <= 0 || !native::same(ped, protect_ped) || !native::same(current, protect_vehicle)) {
            auto_protect_requested.store(false);
        } else if (now - last_protect >= 1000) {
            last_protect = now;
            if (!native::modify_vehicle(inv, current, {VehicleKind::Protection, true})) {
                auto_protect_requested.store(false);
                vehicle_status.store("Auto protection failed; disabled");
            }
        }
    }

    if (entity_spawn.active() && !entity_spawn.blocked()) {
        auto update = entity_spawn.tick(inv, ped, s, now, ownership_ready.load());
        if (update.state == native::EntitySpawn::ResultState::Success && native::valid_ped(update.vehicle)) {
            auto add_job = [&](auto& jobs) -> VehicleFeatureJob* {
                auto slot = std::find_if(jobs.begin(), jobs.end(), [](const VehicleFeatureJob& j) { return !j.active; });
                if (slot == jobs.end()) slot = jobs.begin();
                *slot = {update.vehicle, now, 0, true};
                return &*slot;
            };
            if (no_key_on_spawn.load()) add_job(no_key_jobs);
            if (no_tracker_on_spawn.load() && update.model &&
                (vehicle_feature_ready.load() & (1u << native::VRemovePart))) {
                if (auto* slot = tracker_slot_for(update.vehicle, false))
                    start_tracker_job(*slot, update.vehicle, ped, update.model, now, false);
                else if (bridge_log) bridge_log("Spawned vehicle tracker watch skipped: already active or queue full");
            }
        }
        update_spawn(update);
    }
    for (auto& job : no_key_jobs) {
        if (!job.active) continue;
        if (!no_key_on_spawn.load()) { job.active = false; continue; }
        auto exists = inv.invoke<bool>(native::vh(native::VExists), job.vehicle);
        if (!exists || !exists.value) { job.active = false; continue; }
        constexpr ULONGLONG times[] = {0, 1000, 4000};
        if (now >= job.born + times[job.next]) {
            if (!native::modify_vehicle(inv, job.vehicle, {VehicleKind::UnlockNoKey})) job.active = false;
            else if (++job.next >= (sizeof(times) / sizeof(times[0]))) job.active = false;
        }
    }
    const native::Guid current_tracker_vehicle{s.vehicle_low, s.vehicle_high};
    native::tracker::Observation current_tracker{};
    if (s.vehicle_valid) {
        current_tracker = observe_tracker(inv, current_tracker_vehicle);
        s.vehicle_tracker_state = static_cast<int>(current_tracker.presence);
        s.vehicle_tracker_item = current_tracker.item;
    }
    using TrackerResult = native::tracker::Result;
    for (auto& job : tracker_jobs) {
        if (!job.watch.active()) continue;
        if (!job.manual && !no_tracker_on_spawn.load()) {
            job.watch.result = TrackerResult::Cancelled;
            job.message = "Spawn tracker check cancelled";
            continue;
        }
        const bool current = s.vehicle_valid && native::same(current_tracker_vehicle, job.vehicle);
        if (s.health <= 0 || !native::same(ped, job.owner) ||
            (job.manual && (!current || s.vehicle_model != job.model))) {
            job.watch.result = TrackerResult::Cancelled;
        } else if (job.watch.ready(now)) {
            const auto exists = inv.invoke<bool>(native::vh(native::VExists), job.vehicle);
            const auto model = exists && exists.value ? inv.invoke<std::uint64_t>(native::anchors[7].hash, job.vehicle)
                                                       : native::Result<std::uint64_t>{};
            if (!exists || !exists.value || !model || model.value != job.model) {
                job.watch.result = TrackerResult::Cancelled;
            } else {
                const auto observed = current ? current_tracker : observe_tracker(inv, job.vehicle);
                job.watch.tick(now, observed, [&] {
                    return bool(native::modify_vehicle(inv, job.vehicle, {VehicleKind::RemoveTracker}));
                }, [&] {
                    if (job.manual || current || !tracker_fallback_allowed(job.model) ||
                        !(vehicle_tracker_native_ready.load() & (1u << native::VTrackerApplyPreset))) return false;
                    const auto preset = clean_vehicle_preset(inv, job.vehicle);
                    if (!preset || !inv.invoke<void>(native::vehicle_tracker_anchors[native::VTrackerApplyPreset].hash,
                                                     job.vehicle, static_cast<std::uint64_t>(preset))) return false;
                    if (bridge_log) {
                        char message[160]{};
                        std::snprintf(message, sizeof(message), "Spawned vehicle tracker fallback preset applied: %08X", preset);
                        bridge_log(message);
                    }
                    return true;
                });
            }
        }
        if (job.watch.active()) {
            if (current) s.vehicle_tracker_working = true;
            continue;
        }
        const auto result = job.watch.result;
        const bool clear = result == TrackerResult::Clear;
        const char* message = clear
            ? (job.combined ? "Tracker clear confirmed; ownership flags sent (sale eligibility unverified)"
                            : job.watch.attempts ? "Tracker removal confirmed" : "Tracker absence confirmed")
            : result == TrackerResult::StillFitted
                ? (job.combined ? "Tracker still fitted; ownership flags sent" : "Tracker still fitted after removal attempts")
            : result == TrackerResult::Unconfirmed
                ? (job.combined ? "Tracker removal unconfirmed; ownership flags sent" : "Tracker removal unconfirmed: no reliable empty-slot readback")
            : result == TrackerResult::Cancelled
                ? (job.combined ? "Tracker verification cancelled; ownership flags sent" : "Tracker removal cancelled: target changed or unavailable")
                : (job.combined ? "Tracker native fault; ownership flags sent" : "Tracker removal native fault");
        job.message = message;
        if (job.manual) {
            if (clear) ++vehicle_completed;
            else ++vehicle_failed;
            vehicle_status.store(message);
        }
        if (bridge_log) {
            char line[256]{};
            std::snprintf(line, sizeof(line), "Tracker %s %016llX:%016llX (%u removal rounds): %s",
                          job.manual ? "manual" : "spawn",
                          static_cast<unsigned long long>(job.vehicle.low),
                          static_cast<unsigned long long>(job.vehicle.high), job.watch.attempts, message);
            bridge_log(line);
        }
    }
    if (s.vehicle_valid) {
        const TrackerJob* recent = nullptr;
        for (const auto& entry : tracker_jobs)
            if (native::same(entry.vehicle, current_tracker_vehicle) && native::same(entry.owner, ped) &&
                entry.model == s.vehicle_model && (!recent || entry.watch.born > recent->watch.born))
                recent = &entry;
        if (recent) s.vehicle_tracker_status = recent->message;
    }
    if (infinite_fuel_vehicle.low || infinite_fuel_vehicle.high) {
        const native::Guid current{s.vehicle_low, s.vehicle_high};
        if (!infinite_fuel_requested.load() || !s.vehicle_valid || !native::same(current, infinite_fuel_vehicle)) {
            inv.invoke<void>(native::vehicle_feature_anchors[native::VFuelMinimum].hash, infinite_fuel_vehicle, 0.0f);
            infinite_fuel_vehicle = {};
        }
    }
    if (infinite_fuel_requested.load() && s.vehicle_valid && now >= next_infinite_fuel_refresh) {
        const native::Guid current{s.vehicle_low, s.vehicle_high};
        if (inv.invoke<void>(native::vehicle_feature_anchors[native::VFuelMinimum].hash, current, 1.0f)) {
            infinite_fuel_vehicle = current;
            next_infinite_fuel_refresh = now + 5000;
        } else {
            infinite_fuel_requested.store(false);
            vehicle_status.store("infinite fuel failed; disabled");
        }
    }
    VehiclePending job{};
    bool have = false;
    AcquireSRWLockExclusive(&action_lock);
    if (vehicle_pending_size) {
        job = vehicle_pending[0];
        for (std::size_t i = 1; i < vehicle_pending_size; ++i)
            vehicle_pending[i - 1] = vehicle_pending[i];
        --vehicle_pending_size;
        have = true;
    }
    ReleaseSRWLockExclusive(&action_lock);
    if (!have)
        return;
    bool valid = job.ped_lo == ped.low && job.ped_hi == ped.high && now >= job.stamp &&
                 now - job.stamp <= 2000 && s.health > 0 && vehicle_ready.load();
    if (job.action.kind == VehicleKind::Spawn || job.action.kind==VehicleKind::SpawnPed) {
        const bool ped_job=job.action.kind==VehicleKind::SpawnPed;
        if (valid && spawn_ready.load() && (!ped_job||ped_spawn_ready.load()) && !s.in_vehicle && !entity_spawn.active())
            update_spawn(entity_spawn.begin(inv, ped, job.action, now));
        else {
            ++vehicle_failed;
            if(ped_job){++ped_spawn_failed;ped_spawn_status.store("ped spawn rejected; player changed or not on foot");if(!entity_spawn.active())ped_spawn_request.store(false);}
            else vehicle_status.store("spawn rejected; player changed or not on foot");
            spawn_busy.store(entity_spawn.active());
        }
        return;
    }
    if (job.action.kind == VehicleKind::NoKeyOnSpawn || job.action.kind == VehicleKind::NoTrackerOnSpawn) {
        if (job.action.kind == VehicleKind::NoKeyOnSpawn) no_key_on_spawn.store(job.action.on);
        else no_tracker_on_spawn.store(job.action.on);
        ++vehicle_completed;
        vehicle_status.store(job.action.kind == VehicleKind::NoKeyOnSpawn
            ? (job.action.on ? "No Key Needed enabled for spawned vehicles" : "No Key Needed disabled")
            : (job.action.on ? "Tracker removal enabled for spawned vehicles" : "Tracker removal disabled"));
        return;
    }
    const bool same_vehicle = valid && s.vehicle_valid && s.vehicle_low == job.vehicle_lo && s.vehicle_high == job.vehicle_hi;
    if(tuning_controller.view().busy&&(job.action.kind==VehicleKind::PresetNext||job.action.kind==VehicleKind::PresetPrevious||
        job.action.kind==VehicleKind::PresetSelect||job.action.kind==VehicleKind::RemoveTracker||job.action.kind==VehicleKind::MarkOwnedRemoveTracker)){
        ++vehicle_failed;vehicle_status.store("Finish current tuning transaction before changing vehicle presets or tracker");return;
    }
    if(tuning_action(job.action.kind)){
        if(!same_vehicle||job.model!=s.vehicle_model||!vehicle_tracker_reader.lists_available()||
            (job.action.kind==VehicleKind::TuningPaint&&!(vehicle_optional_action_ready.load()&(1u<<native::VVehiclePaintRgb)))||
            (tuning_mutation(job.action.kind)&&(!(vehicle_optional_action_ready.load()&(1u<<native::VFitVehiclePart))||
                                                !(vehicle_feature_ready.load()&(1u<<native::VRemovePart))))){
            ++vehicle_failed;vehicle_status.store("Tuning request rejected: target or native unavailable");return;
        }
        bool accepted=false;const auto value=job.action.model;
        switch(job.action.kind){
        case VehicleKind::TuningSlots:accepted=tuning_controller.inspect(tuning_port);break;
        case VehicleKind::TuningParts:accepted=tuning_controller.select(tuning_port,static_cast<std::uint32_t>(value));break;
        case VehicleKind::TuningFit:accepted=tuning_controller.fit(tuning_port,vehicle_tuning::slot_of(value),vehicle_tuning::item_of(value),now);break;
        case VehicleKind::TuningRestore:accepted=tuning_controller.restore(tuning_port,static_cast<std::uint32_t>(value),now);break;
        case VehicleKind::TuningPaint:accepted=tuning_controller.paint(tuning_port,vehicle_tuning::slot_of(value),vehicle_tuning::item_of(value));break;
        case VehicleKind::TuningUpgrade:accepted=tuning_controller.batch(tuning_port,false);break;
        case VehicleKind::TuningRestoreAll:accepted=tuning_controller.batch(tuning_port,true);break;
        default:break;
        }
        if(!accepted){++vehicle_failed;vehicle_status.store("Tuning request rejected: slot unavailable, incompatible, unreadable or busy");}
        else vehicle_status.store(tuning_controller.view().message);
        publish_tuning();return;
    }
    if (job.action.kind == VehicleKind::PresetNext || job.action.kind == VehicleKind::PresetPrevious || job.action.kind==VehicleKind::InspectPresets || job.action.kind==VehicleKind::PresetSelect) {
        if (!same_vehicle) {
            ++vehicle_failed;
            vehicle_status.store("preset request rejected; vehicle changed");
            return;
        }
        const native::Guid current{s.vehicle_low, s.vehicle_high};
        std::vector<std::uint32_t> possible;
        const bool list_read = read_vehicle_hash_array(inv, current, native::VTrackerPossible, possible);
        VehicleVariants cache{};
        if(list_read){cache.low=current.low;cache.high=current.high;cache.valid=true;for(auto hash:possible)if(native::select_vehicle_preset(possible,hash)&&cache.count<cache.hashes.size()&&std::find(cache.hashes.begin(),cache.hashes.begin()+cache.count,hash)==cache.hashes.begin()+cache.count)cache.hashes[cache.count++]=hash;}
        AcquireSRWLockExclusive(&sample_lock);variant_cache=cache;ReleaseSRWLockExclusive(&sample_lock);
        if(job.action.kind==VehicleKind::InspectPresets){if(list_read){++vehicle_completed;vehicle_status.store("Factory preset list read");}else{++vehicle_failed;vehicle_status.store("Factory preset list unavailable");}return;}
        std::uint32_t current_preset = 0, selected = 0;
        if (list_read) {
            for (const auto& entry : vehicle_preset_memory)
                if (entry.valid && native::same(entry.vehicle, current)) { current_preset = entry.preset; break; }
        }
        const bool next = job.action.kind == VehicleKind::PresetNext;
        const bool direct=job.action.kind==VehicleKind::PresetSelect;
        if(direct)selected=static_cast<uint32_t>(job.action.model);
        const bool chosen=list_read&&(direct?native::select_vehicle_preset(possible,selected):native::cycle_vehicle_preset(possible,current_preset,next,selected));
        const bool applied = chosen && bool(inv.invoke<void>(
            native::vehicle_tracker_anchors[native::VTrackerApplyPreset].hash, current,
            static_cast<std::uint64_t>(selected)));
        if (applied) {
            auto slot = std::find_if(vehicle_preset_memory.begin(), vehicle_preset_memory.end(),
                [&](const VehiclePresetMemory& entry) { return entry.valid && native::same(entry.vehicle, current); });
            if (slot == vehicle_preset_memory.end()) {
                slot = vehicle_preset_memory.begin() + static_cast<std::ptrdiff_t>(vehicle_preset_memory_next);
                vehicle_preset_memory_next = (vehicle_preset_memory_next + 1) % vehicle_preset_memory.size();
            }
            *slot = {current, selected, true};
            ++vehicle_completed;
            vehicle_status.store(direct?"Selected factory preset dispatched (visual verification needed)":next ? "next vehicle preset applied" : "previous vehicle preset applied");
            if (bridge_log) {
                char message[128]{};
                std::snprintf(message, sizeof(message), "Vehicle preset applied: %08X", selected);
                bridge_log(message);
            }
        } else {
            ++vehicle_failed;
            vehicle_status.store(list_read ? "no safe presets available for this vehicle" : "vehicle preset list unavailable");
        }
        return;
    }
    if(job.action.kind==VehicleKind::NeonApply){
        if(!same_vehicle){++vehicle_failed;vehicle_status.store("Underglow rejected: vehicle changed");return;}
        if(!apply_factory_neon(inv,s,job.action.model,job.action.on)){++vehicle_failed;return;}
        ++vehicle_completed;
        neon_follow.remember(tuning_target(s),job.action.model,job.action.on);
        s.vehicle_neon_profile_valid=neon_follow.valid;s.vehicle_neon_profile=neon_follow.packed;
        return;
    }
    if (job.action.kind == VehicleKind::NeonChannels || job.action.kind == VehicleKind::NeonColour) {
        std::uintptr_t address=0;
        const native::Guid current{s.vehicle_low,s.vehicle_high};
        if(!same_vehicle || !vehicle_tracker_reader.resolve_vehicle_address(current,address)) {
            ++vehicle_failed;vehicle_status.store("Underglow rejected: vehicle changed or unavailable");
            if(bridge_log)bridge_log("Underglow rejected: vehicle changed or address resolution failed");return;
        }
        auto refresh=[&] {
            const auto actual=vehicle_neon_controller.read_channels(address);
            s.vehicle_neon_readback_valid=actual.has_value();s.vehicle_neon_live_mask=actual.value_or(0);
            return actual;
        };
        auto set_rgb=[&](vi_neon::Rgb rgb){return vehicle_neon_controller.set_colour(address,rgb[0],rgb[1],rgb[2]);};
        if(job.action.kind==VehicleKind::NeonChannels) {
            const auto mask=unsigned(job.action.model);
            const auto ok=vehicle_neon_controller.set_channels(address,vi_neon::channels(mask));
            const auto actual=refresh();
            if(ok&&actual&&*actual==mask){++vehicle_completed;vehicle_status.store("Underglow channels confirmed");}
            else{++vehicle_failed;vehicle_status.store(ok?"Underglow channels sent; not confirmed":"Underglow channel request refused");}
        } else {
            if(set_rgb(vi_neon::colour(job.action.model))){++vehicle_completed;vehicle_status.store("Underglow RGB sent; readback unavailable");}
            else{++vehicle_failed;vehicle_status.store("Underglow RGB request refused");}
        }
        return;
    }
    if (job.action.kind == VehicleKind::Grip) {
        if (!same_vehicle) {
            ++vehicle_failed;
            vehicle_status.store("grip request rejected; vehicle changed");
            return;
        }
        if (job.action.on) {
            vehicle_grip_ped = ped;
            vehicle_grip_vehicle = {s.vehicle_low, s.vehicle_high};
            vehicle_grip_multiplier.store(job.action.value);
            vehicle_grip_last_timer = -1;
            vehicle_grip_requested.store(job.action.value > 1.01f);
        } else {
            vehicle_grip_requested.store(false);
            vehicle_grip_ped = {};
            vehicle_grip_vehicle = {};
            vehicle_grip_last_timer = -1;
            vehicle_grip_multiplier.store(1.f);
        }
        ++vehicle_completed;
        vehicle_status.store(vehicle_grip_requested.load() ? "vehicle grip enabled" : "vehicle grip disabled");
        return;
    }
    if (job.action.kind == VehicleKind::Jump) {
        const native::Guid current{s.vehicle_low, s.vehicle_high};
        auto model = inv.invoke<std::uint64_t>(native::anchors[7].hash, current);
        const bool ok = same_vehicle && model && now >= vehicle_jump_next && native::apply_vehicle_jump(
            inv, ped, current, model.value, job.action.value);
        if (ok) {
            vehicle_jump_next = now + 1000;
            ++vehicle_completed;
            vehicle_status.store("vehicle jump impulse applied");
        } else {
            ++vehicle_failed;
            vehicle_status.store("vehicle jump refused; requires a grounded road vehicle and driver seat");
        }
        return;
    }
    if (job.action.kind == VehicleKind::InfiniteFuel) {
        if (!same_vehicle) { ++vehicle_failed; vehicle_status.store("infinite fuel rejected; vehicle changed"); return; }
        infinite_fuel_requested.store(job.action.on);
        if (!job.action.on && (infinite_fuel_vehicle.low || infinite_fuel_vehicle.high)) {
            inv.invoke<void>(native::vehicle_feature_anchors[native::VFuelMinimum].hash, infinite_fuel_vehicle, 0.0f);
            infinite_fuel_vehicle = {};
        }
        next_infinite_fuel_refresh = 0;
        ++vehicle_completed;
        vehicle_status.store(job.action.on ? "Infinite fuel enabled" : "Infinite fuel disabled");
        return;
    }
    if (job.action.kind == VehicleKind::AutoProtection) {
        if (same_vehicle && native::modify_vehicle(inv, {s.vehicle_low, s.vehicle_high}, {VehicleKind::Protection, job.action.on})) {
            protect_ped = ped;
            protect_vehicle = {s.vehicle_low,s.vehicle_high};
            auto_protect_requested.store(job.action.on);
            last_protect = now;
            ++vehicle_completed;
            vehicle_status.store(job.action.on ? "Auto protection enabled for current vehicle" : "Auto protection disabled");
        } else { ++vehicle_failed; auto_protect_requested.store(false); vehicle_status.store("Auto protection request failed"); }
        return;
    }
    if (job.action.kind == VehicleKind::Protection && same_vehicle && !job.action.on) auto_protect_requested.store(false);
    if (job.action.kind == VehicleKind::AutoRepair) {
        if (same_vehicle) {
            repair_ped = ped;
            repair_vehicle = {s.vehicle_low, s.vehicle_high};
            auto_repair_requested.store(job.action.on);
            last_repair = now;
            ++vehicle_completed;
            vehicle_status.store(job.action.on ? "auto repair enabled for current vehicle" : "auto repair disabled");
        } else {
            ++vehicle_failed;
            vehicle_status.store("auto repair request rejected; vehicle changed");
        }
        return;
    }
    const bool combined = job.action.kind == VehicleKind::MarkOwnedRemoveTracker;
    if (job.action.kind == VehicleKind::RemoveTracker || combined) {
        const native::Guid current{s.vehicle_low, s.vehicle_high};
        auto* slot = same_vehicle && s.vehicle_model &&
                     (vehicle_feature_ready.load() & (1u << native::VRemovePart)) ? tracker_slot_for(current, true) : nullptr;
        if (!slot || (combined && !ownership_ready.load())) {
            ++vehicle_failed;
            vehicle_status.store("Tracker request rejected: vehicle changed, unavailable or already being checked");
            return;
        }
        if (combined) {
            { std::lock_guard lock(black_hole_mutex); black_hole_controller.protect_vehicle(current); }
            if (!native::modify_vehicle(inv, current, {VehicleKind::MarkOwned})) {
                ++vehicle_failed;
                vehicle_status.store("Tracker request stopped: ownership flags failed or only partially sent");
                return;
            }
        }
        start_tracker_job(*slot, current, ped, s.vehicle_model, now, true, combined);
        s.vehicle_tracker_working = true;
        s.vehicle_tracker_status = slot->message;
        vehicle_status.store(slot->message);
        return;
    }
    if(same_vehicle&&job.action.kind==VehicleKind::MarkOwned){std::lock_guard lock(black_hole_mutex);black_hole_controller.protect_vehicle({s.vehicle_low,s.vehicle_high});}
    if (same_vehicle && native::modify_vehicle(inv, {s.vehicle_low, s.vehicle_high}, job.action)) {
        ++vehicle_completed;
        const auto verified=native::verify_vehicle_apply(inv,{s.vehicle_low,s.vehicle_high},job.action);
        vehicle_status.store(verified==feedback::Verification::Match?feedback::vehicle_success(job.action.kind):
                             verified==feedback::Verification::Mismatch?"Vehicle action dispatched; readback mismatch":
                             job.action.kind == VehicleKind::MarkOwned
                                 ? "ownership flags sent; sale eligibility unverified"
                                 : job.action.kind == VehicleKind::FlipUpright
                                             ? "vehicle flipped upright"
                                             : job.action.kind == VehicleKind::FixTyres
                                                   ? "vehicle tyre repair requests sent"
                                                   : job.action.kind == VehicleKind::OpenAllDoors
                                                         ? "all supported vehicle doors opened"
                                                         : job.action.kind == VehicleKind::SpeedBoost
                                                               ? "vehicle speed boosted by 15 m/s"
                                                               : "vehicle native returned; check effect");
        if (bridge_log)
            bridge_log(vehicle_status.load());
    } else {
        ++vehicle_failed;
        vehicle_status.store("vehicle action rejected or faulted");
        if (bridge_log)
            bridge_log("Vehicle modification rejected or faulted");
    }
}


bool find_stats(std::uint32_t base, StatsSnapshot& out) noexcept {
    out.base = base;
    out.count = 0;
    out.partial = false;
    out.valid = false;
    out.prefixes = {};
    std::uintptr_t iface = 0;
    if (!stats_global || !read(stats_global, iface) || iface < 0x10000 || iface > UINTPTR_MAX - 0x88)
        return false;
    auto map = iface + 8;
    std::uint32_t groups = 0, entries = 0;
    std::uintptr_t ptr = 0;
    std::uint8_t disabled = 1;
    if (!read(map + 0x7d, disabled) || disabled || !read(map + 0x10, groups) || !read(map + 0x14, entries) ||
        !read(map + 0x18, ptr) || !groups || groups > 65536 || !entries || entries > groups * 16u ||
        ptr < 0x10000 || ptr > UINTPTR_MAX - std::uint64_t(groups) * 0x190)
        return false;
    read(map + 0x64, out.prefixes);
    auto start = GetTickCount64();
    unsigned occupied = 0;
    for (unsigned g = 0; g < groups; ++g) {
        if (g >= 4096 || GetTickCount64() - start > 25) {
            out.partial = true;
            break;
        }
        std::array<std::uint8_t, 0x190> bytes{};
        if (!read(ptr + std::uint64_t(g) * 0x190, bytes)) {
            out.count = 0;
            return false;
        }
        for (unsigned i = 0; i < 16; ++i) {
            if (bytes[i] & 0x80)
                continue;
            ++occupied;
            StatId id{};
            std::uintptr_t object = 0;
            std::memcpy(&id, bytes.data() + 16 + i * 24, 12);
            std::memcpy(&object, bytes.data() + 16 + i * 24 + 16, 8);
            if (id.base != base || object < 0x10000 || native::stat_member(out, id))
                continue;
            if (out.count == out.matches.size()) {
                out.partial = true;
                break;
            }
            out.matches[out.count++] = id;
        }
        if (out.count == out.matches.size()) {
            out.partial = true;
            break;
        }
    }
    std::uintptr_t after = 0, groups_after = 0;
    std::uint32_t n_after = 0, e_after = 0;
    if (!read(stats_global, after) || after != iface || !read(map + 0x18, groups_after) ||
        groups_after != ptr || !read(map + 0x10, n_after) || n_after != groups ||
        !read(map + 0x14, e_after) || e_after != entries || (!out.partial && occupied != entries)) {
        out.count = 0;
        return false;
    }
    return true;
}
void stat_tick(native::Invoker& inv, native::Guid ped, ULONGLONG now, bool alive) noexcept {
    StatJob job{};
    StatsSnapshot out{};
    bool have = false;
    AcquireSRWLockExclusive(&stats_lock);
    if (stat_pending) {
        job = stat_job;
        stat_pending = false;
        out = stats_state;
        have = true;
    }
    ReleaseSRWLockExclusive(&stats_lock);
    if (!have)
        return;
    const auto r = job.request;
    const bool current = alive && job.lo == ped.low && job.hi == ped.high && now >= job.stamp &&
                         now - job.stamp <= 2000 && writes.load() && stats_ready.load();
    if (!current) {
        out.valid = false;
        out.count = 0;
        out.base = 0;
        out.status = "Request expired or character changed";
    } else if (r.op == StatOperation::Find) {
        out.status = find_stats(r.id.base, out)
                         ? (out.partial ? "Partial scope scan; select a matching ID" : "Scope scan completed")
                         : "Stat map unavailable or changed";
    } else {

        StatsSnapshot check{};
        bool found = find_stats(r.id.base, check) && native::stat_member(check, r.id);
        auto expected = out.value;
        out.valid = false;
        if (!found)
            out.status = "Stat scope no longer found; search again";
        else if (r.op == StatOperation::Read) {
            out.valid = native::read_stat(inv, r.id, r.type, out.value);
            out.status =
                out.valid ? "Read succeeded; confirm type before editing" : "Native read rejected or failed";
        } else if (r.op == StatOperation::Write) {
            out.valid = native::write_stat(inv, r.id, r.type, expected, r.value, out.value);
            out.status =
                out.valid ? "Write readback matched" : "Write not confirmed; read again (may have changed)";
        }
        out.id = r.id;
        out.type = r.type;
    }
    ++out.token;
    out.busy = false;
    AcquireSRWLockExclusive(&stats_lock);
    stats_state = out;
    stat_owner_lo = ped.low;
    stat_owner_hi = ped.high;
    ReleaseSRWLockExclusive(&stats_lock);
    if (bridge_log)
        bridge_log(out.status);
}
void vehicle_grip_tick(native::Context* ctx) noexcept {
    if (!vehicle_grip_requested.load()||teleport_busy.load()) return;
    if (!enabled.load() || !writes.load() || !vehicle_ready.load() || !vehicle_physics_ready.load()) {
        vehicle_grip_requested.store(false);
        return;
    }
    native::Guid ped{};
    if (!read_ped(ctx, &ped) || !native::valid_ped(ped) || !native::same(ped, vehicle_grip_ped)) {
        vehicle_grip_requested.store(false);
        return;
    }
    native::Invoker inv(backend, nullptr, 4);
    auto thread = inv.invoke<int>(native::anchors[2].hash);
    if (!thread || thread.value <= 0 || thread.value != validated_script_thread) return;
    auto frame = inv.invoke<int>(native::anchors[1].hash);
    if (!frame || frame.value == vehicle_grip_last_frame) return;
    vehicle_grip_last_frame = frame.value;
    auto timer = inv.invoke<int>(native::anchors[3].hash);
    if (!timer) return;
    if (vehicle_grip_last_timer < 0) {
        vehicle_grip_last_timer = timer.value;
        return;
    }
    const std::int32_t step = timer.value - vehicle_grip_last_timer;
    vehicle_grip_last_timer = timer.value;
    if (step <= 0 || step > 250) return;
    auto vehicle = inv.invoke<native::Guid>(native::vh(native::VCurrent), ped, false);
    if (!vehicle || !native::valid_ped(vehicle.value) || !native::same(vehicle.value, vehicle_grip_vehicle)) {
        vehicle_grip_requested.store(false);
        return;
    }
    auto exists = inv.invoke<bool>(native::vh(native::VExists), vehicle.value);
    auto driver = inv.invoke<native::Guid>(native::vehicle_physics_anchors[native::VGetDriver].hash, vehicle.value, -1);
    auto model = inv.invoke<std::uint64_t>(native::anchors[7].hash, vehicle.value);
    auto speed = inv.invoke<float>(native::vh(native::VSpeed), vehicle.value);
    auto air = inv.invoke<bool>(native::vehicle_physics_anchors[native::VIsInAir].hash, vehicle.value);
    auto water = inv.invoke<bool>(native::vehicle_physics_anchors[native::VIsInWater].hash, vehicle.value);
    auto upright = inv.invoke<float>(native::vehicle_physics_anchors[native::VGetUpright].hash, vehicle.value);
    if (!exists || !exists.value || !driver || !native::same(driver.value, ped) || !model ||
        !native::road_vehicle_model(model.value) || !speed || !air || !water || !upright)
        return;
    if (air.value || water.value || upright.value < .35f || !std::isfinite(speed.value)) return;
    const float dt = static_cast<float>(std::min(step, 100)) / 1000.f;
    const float delta = native::vehicle_grip_delta(vehicle_grip_multiplier.load(), speed.value, dt);
    if (delta <= 0.f) return;
    auto applied = inv.invoke<void>(native::vehicle_physics_anchors[native::VApplyForce].hash,
                                    vehicle.value, 1, native::Vec3{0.f, 0.f, -delta, 0.f},
                                    false, true, true, false);
    if (!applied) {
        vehicle_grip_requested.store(false);
        vehicle_status.store("vehicle grip native failed; disabled");
    }
}

void sample_speedometer(native::Context* ctx, ULONGLONG now) noexcept {
    if (!speedometer_requested.load() || !enabled.load() || !writes.load() ||
        !vehicle_ready.load() || !validated_script_thread) return;
    native::Guid ped{};
    if (!read_ped(ctx, &ped) || !native::valid_ped(ped)) return;
    AcquireSRWLockShared(&sample_lock);
    const bool baseline_valid = sample_time && now >= sample_time && now - sample_time <= 500 &&
        last_sample.player_valid && last_sample.extras_valid && last_sample.health > 0 &&
        last_sample.ped_low == ped.low && last_sample.ped_high == ped.high;
    ReleaseSRWLockShared(&sample_lock);
    if (!baseline_valid) return;
    native::Invoker inv(backend, nullptr, 4);
    const auto thread = inv.invoke<int>(native::anchors[2].hash);
    if (!thread || thread.value <= 0 || thread.value != validated_script_thread) return;
    const auto frame = inv.invoke<int>(native::anchors[1].hash);
    if (!frame) return;
    static SpeedometerFrameGate frame_gate;
    if (!frame_gate.accept(frame.value)) return;
    auto speed = native::read_speedometer(inv, ped);
    speed.frame = frame.value;
    AcquireSRWLockExclusive(&sample_lock);
    if (speedometer_requested.load() && enabled.load() && writes.load() && vehicle_ready.load()) {
        const auto published_at=GetTickCount64();
        if(sample_time&&published_at>=sample_time&&(vehicle_optional_action_ready.load()&(1u<<native::VReadFuel)))
            attach_speedometer_fuel(speed,last_sample,published_at-sample_time);
        speedometer_feed.publish(speed,published_at);
    }
    ReleaseSRWLockExclusive(&sample_lock);
}


native::Error item_count_backend(void*,native::Hash hash,native::Context& c) noexcept {
    if(!enabled.load()||!writes.load()||!item_tx_ready.load())return native::Error::disabled;
    for(size_t j=0;j<vi::inventory::count_hashes.size();++j)if(vi::inventory::count_hashes[j]==hash){
        if(!item_count_handlers[j])return native::Error::unknown_hash;
        if(!guarded(item_count_handlers[j],&c)){item_tx_ready.store(false);return native::Error::backend_fault;}
        return native::Error::ok;
    }
    return native::Error::unknown_hash;
}
void finish_item_grant(const char* message) noexcept {
    item_grant_status.store(message);
    item_completion.fetch_add(1);
    if(bridge_log){char info[256]{};std::snprintf(info,sizeof(info),"Item %08X x%u: %d -> %d | %s",last_item_hash.load(),last_item_quantity.load(),item_before.load(),item_after.load(),message);bridge_log(info);}
    item_grant_pending.store(false);
}
void process_item_grant(native::Guid ped,int health,ULONGLONG now) noexcept {
    using namespace vi::inventory;
    if(!item_grant_pending.load())return;
    native::Invoker count_inv(item_count_backend,nullptr,4);
    const bool usable=enabled.load()&&writes.load()&&health>0&&native::valid_ped(ped);
    if(item_readback.active){
        const auto count=usable&&ped.low==item_readback.owner.low&&ped.high==item_readback.owner.high?
            read_count(count_inv,ped,item_readback.hash):std::optional<Count>{};
        const auto result=item_readback.poll(ped,count,now,usable);
        item_after.store(item_readback.after);
        if(result!=Result::Waiting)finish_item_grant(message(result));
        return;
    }
    ItemGrantJob job{};
    AcquireSRWLockShared(&weapon_lock);job=item_job;ReleaseSRWLockShared(&weapon_lock);
    if(!usable||job.ped_low!=ped.low||job.ped_high!=ped.high){finish_item_grant("Item grant cancelled: player unavailable or changed");return;}
    if(!item_tx_ready.load()){finish_item_grant("Item transaction unavailable on this build");return;}
    if(!allowed(job.hash,job.quantity)){finish_item_grant("Invalid consumable or quantity");return;}

    if(now<job.queued_at)return;
    const auto elapsed=now-job.queued_at;
    if(elapsed>=preflight_window_ms){

        finish_item_grant(item_before.load()>=0?item_grant_status.load():"Item grant expired before inventory check; not submitted");
        return;
    }
    const auto count=probe_count(count_inv,ped,job.hash);
    if(!count){
        if(bridge_log){char msg[200]{};std::snprintf(msg,sizeof(msg),"Item inventory count probe: native ID=%08X error=%s | %s",
            static_cast<unsigned>(count.value.id),native::error_name(count.error),count_message(count.stage));bridge_log(msg);}
        finish_item_grant(count_message(count.stage));return;
    }
    const auto& before=count.value;
    if(item_before.load()<0)item_preflight_id=before.id;
    else if(item_preflight_id!=before.id){finish_item_grant("Item grant cancelled: player inventory changed");return;}
    item_before.store(before.quantity);
    const auto submitted=item_engine.submit(ped,before.id,job.hash,job.quantity);
    if(submitted.result==SubmitResult::Fault)item_tx_ready.store(false);
    const auto* msg=message(submitted);
    if(bridge_log&&(submitted.result!=SubmitResult::NotReady||std::string_view(item_grant_status.load())!=msg)){
        char info[256]{};
        std::snprintf(info,sizeof(info),"Item inventory preflight: native ID=%08X internal ID=%08X | %s",
            static_cast<unsigned>(before.id),static_cast<unsigned>(submitted.private_id),bind_message(submitted.stage));
        bridge_log(info);
    }
    if(retry_preflight(submitted,elapsed)){item_grant_status.store(msg);return;}
    if(submitted.result!=SubmitResult::Committed){finish_item_grant(msg);return;}
    item_readback.begin(ped,job.hash,job.quantity,before,now);
    item_grant_status.store(message(SubmitResult::Committed));
}
void sample_black_hole(native::Context* ctx,ULONGLONG now) noexcept {
    if(!black_hole_ready.load()||!enabled.load()||!writes.load()||!validated_script_thread)return;
    {std::lock_guard lock(black_hole_mutex);const auto b=black_hole_controller.status(true);if(!b.active&&!b.pending)return;}
    native::Guid ped{};if(!read_ped(ctx,&ped)||!native::valid_ped(ped))return;
    AcquireSRWLockShared(&sample_lock);auto s=last_sample;const auto stamp=sample_time;ReleaseSRWLockShared(&sample_lock);
    if(!stamp||now<stamp||now-stamp>500||!s.player_valid||!s.extras_valid||s.health<=0||s.ped_low!=ped.low||s.ped_high!=ped.high)return;
    native::Invoker inv(backend,nullptr,4);
    auto thread=inv.invoke<int>(native::anchors[2].hash);if(!thread||thread.value!=validated_script_thread)return;
    auto frame=inv.invoke<int>(native::anchors[1].hash);if(!frame)return;
    s.frame=frame.value;s.writes_enabled=writes.load();
    std::lock_guard lock(black_hole_mutex);
    native::Invoker bh_inv(black_hole_backend,nullptr,4);
    black_hole_controller.tick(bh_inv,s,black_hole_ready.load(),[](uint64_t addr,void* out,size_t n){return read(static_cast<std::uintptr_t>(addr),out,n);});
}

void sample_custom_underglow(native::Context* ctx,ULONGLONG now) noexcept {
    if(!enabled.load()||!writes.load()||!custom_underglow_ready.load()||!validated_script_thread)return;
    std::lock_guard lock(custom_underglow_mutex);
    if(!custom_underglow_controller.active())return;

    struct Publish {~Publish(){publish_custom_underglow();}} publish;
    native::Guid ped{};if(!read_ped(ctx,&ped)||!native::valid_ped(ped))return;
    native::Invoker inv(backend,nullptr,4);
    const auto thread=inv.invoke<int>(native::anchors[2].hash);if(!thread||thread.value!=validated_script_thread){custom_underglow_controller.wrong_thread();return;}
    AcquireSRWLockShared(&sample_lock);const auto s=last_sample;const auto stamp=sample_time;ReleaseSRWLockShared(&sample_lock);
    if(!stamp||now<stamp||now-stamp>500||!s.player_valid||!s.extras_valid){custom_underglow_controller.pause();return;}
    if(s.ped_low!=ped.low||s.ped_high!=ped.high||s.health<=0){custom_underglow_controller.stop("Custom underglow stopped: character changed");return;}
    if(teleport_busy.load()){custom_underglow_controller.pause();return;}
    const auto frame=inv.invoke<int>(native::anchors[1].hash);if(!frame){custom_underglow_controller.pause();return;}
    if(!custom_underglow_controller.needs_frame(frame.value)){custom_underglow_controller.duplicate_frame();return;}
    const auto in=inv.invoke<bool>(native::anchors[8].hash,ped,false,false,false);
    if(!in||!in.value){custom_underglow_controller.stop("Custom underglow stopped: left vehicle");return;}
    const auto vehicle=inv.invoke<native::Guid>(native::vh(native::VCurrent),ped,false);
    if(!vehicle||!native::valid_ped(vehicle.value)){custom_underglow_controller.stop("Custom underglow stopped: vehicle unavailable");return;}
    const auto exists=inv.invoke<bool>(native::vh(native::VExists),vehicle.value);
    const auto model=inv.invoke<std::uint64_t>(native::anchors[7].hash,vehicle.value);
    if(!exists||!exists.value||!model){custom_underglow_controller.stop("Custom underglow stopped: vehicle invalid");return;}
    native::Invoker light_inv(custom_underglow_backend,nullptr,4);
    const auto before=custom_underglow_controller.status(true).message;
    custom_underglow_controller.tick(light_inv,ped,vehicle.value,model.value,frame.value,now,custom_dimensions_ready.load());
    const auto live=custom_underglow_controller.status(true);
    if(before!=live.message&&bridge_log)bridge_log(live.message);

}


struct WardrobeApi {
    int worn(vi::wardrobe::Owner o,std::uint32_t i) noexcept {return wardrobe_engine.worn(o,i);}
    int build(vi::wardrobe::Owner o,std::uint32_t i,vi::wardrobe::Key& k) noexcept {return wardrobe_engine.build(o,i,k);}
    int resident(vi::wardrobe::Key k) noexcept {return wardrobe_engine.resident(k);}
    int request(vi::wardrobe::Key k) noexcept {return wardrobe_engine.request(k);}
    int wear(vi::wardrobe::Owner o,vi::wardrobe::Key k) noexcept {
        if(!wardrobe_engine.ready()||!wardrobe_wear_handler)return -1;
        native::Frame f(4);f.push(native::Guid{o.lo,o.hi});f.push(k.lo);f.push(k.hi);f.push(true);
        if(!guarded(wardrobe_wear_handler,&f.context())){wardrobe_engine.disable();return -1;}
        return f.result<int>()!=0?1:0;
    }
};
void wardrobe_tick(const GameSnapshot& s,ULONGLONG now) noexcept {
    std::lock_guard lock(wardrobe_mutex);WardrobeApi api;
    const auto before=wardrobe_controller.status(true).message;
    wardrobe_controller.tick(api,{s.ped_low,s.ped_high,s.vi_model_key},now,
        wardrobe_engine.ready()&&wardrobe_wear_handler&&enabled.load()&&writes.load()&&s.player_valid&&s.extras_valid&&s.health>0&&!s.in_vehicle);
    const auto after=wardrobe_controller.status(true).message;
    if(before!=after&&bridge_log)bridge_log(after);
}
void sample(native::Context* ctx) noexcept {
    if (!enabled.load())
        return;
    vehicle_grip_tick(ctx);
    auto now = GetTickCount64();
    sample_speedometer(ctx, now);
    sample_black_hole(ctx,now);
    sample_custom_underglow(ctx,now);
    if (!sampling_cadence.due(now))
        return;
    native::Guid ped{};
    if (!read_ped(ctx, &ped) || !native::valid_ped(ped))
        return;


    native::Invoker tick(backend, nullptr, 1);
    auto thread = tick.invoke<int>(native::anchors[2].hash);
    if (!thread) {
        fault();
        return;
    }
    if (thread.value <= 0)
        return;
    if (writes.load() || teleport_busy.load()) {
        if (!validated_script_thread)
            validated_script_thread = thread.value;
        if (thread.value != validated_script_thread)
            return;
    }
    auto frame = tick.invoke<int>(native::anchors[1].hash);
    if (!frame) {
        fault();
        return;
    }

    if (!sampling_cadence.accept(now, frame.value))
        return;
    native::Invoker inv(backend, nullptr, 4);
    auto timer = inv.invoke<int>(native::anchors[3].hash);
    if (!timer) {
        fault();
        return;
    }
    if (clock_samples < 2) {
        ++clock_samples;
        if (bridge_log) {
            char msg[160]{};
            std::snprintf(msg, sizeof(msg), "Native clock probe %u/2: frame=%d thread=%d timer=%d",
                          clock_samples, frame.value, thread.value, timer.value);
            bridge_log(msg);
        }
        status.store("clock probes succeeded; validating player snapshot");
        return;
    }
    native::PlayerReadout p{};
    if (!native::read_player(inv, ped, p)) {
        fault();
        return;
    }
    GameSnapshot s{};
    s.player_valid = true;
    s.ticks = ++samples;
    s.frame = frame.value;
    s.timer_ms = timer.value;
    s.script_thread = thread.value;
    s.ped_low = ped.low;
    s.ped_high = ped.high;
    s.x = p.coords.x;
    s.y = p.coords.y;
    s.z = p.coords.z;
    s.health = p.health;
    s.heading = p.heading;
    s.model = static_cast<std::uint32_t>(p.model);
    s.vi_model_key = p.model;
    s.in_vehicle = p.in_vehicle;
    native::Invoker tp_inv(teleport_backend,nullptr,4);
    vi_teleport::Port tp{tp_inv};
    const auto mover=(writes.load()||teleport_busy.load())?vi_teleport::select_mover(tp,ped,s.in_vehicle):vi_teleport::Mover{};
    const auto mover_pos=!mover?native::Result<native::Vec3>{}:mover.vehicle?tp.position(mover.entity):native::Result<native::Vec3>{native::Error::ok,p.coords};
    s.teleport_position_valid=mover_pos&&vi_teleport::valid(mover_pos.value);
    if(s.teleport_position_valid){s.teleport_x=mover_pos.value.x;s.teleport_y=mover_pos.value.y;s.teleport_z=mover_pos.value.z;}
    if(mover&&mover.vehicle&&s.teleport_position_valid){
        s.teleport_vehicle_available=true;
        s.teleport_vehicle_low=mover.entity.low;s.teleport_vehicle_high=mover.entity.high;
        const auto model=inv.invoke<std::uint64_t>(native::anchors[7].hash,mover.entity);
        s.teleport_vehicle_ground_available=model&&native::road_vehicle_model(model.value);
    }
    if(teleport_controller.active()){
        auto result=vi_teleport::same_mover(mover,active_teleport_mover)
            ?teleport_controller.tick(tp,mover.entity,writes.load()&&s.health>0,now)
            :teleport_controller.cancel(tp);
        if(result.done){
            teleport_busy.store(false);action_status.store(result.message);
            if(result.ok){++completed;if(teleport_controller.undo())undo_available.store(false);else{undo_origin=teleport_controller.origin();undo_mover=active_teleport_mover;undo_available.store(true);}}
            else ++failed;
        }
    }
    s.undo_teleport=undo_available.load()&&vi_teleport::same_mover(mover,undo_mover);
    if (writes.load()) {
        if (!native::read_extras(inv, ped, s)) {
            writes.store(false);
            action_status.store("extra native validation failed; restart required");
            if (bridge_log)
                bridge_log("Player action backend disabled: extra native validation failed");
        } else {

            static native::Guid last_ped{};
            if (last_ped.low != ped.low || last_ped.high != ped.high) {
                god_requested.store(false);
                ammo_requested.store(false);
                accuracy_requested.store(false);
                accuracy_override.forget();
                auto_heal_requested.store(false);
                undo_available.store(false);
                hold_weather_requested.store(false);
                hold_speed_requested.store(false);
                last_ped = ped;
            }
            if (wanted_cap_ready.load()) {
                auto cap = native::read_wanted_cap(inv);
                if (cap) {
                    s.wanted_cap_available = true;
                    s.wanted_cap = cap.value;
                    if (!wanted_cap.observe(cap.value)) {
                        never_wanted.store(false);
                        action_status.store("wanted cap changed externally; released ownership");
                        if (bridge_log)
                            bridge_log("Never Wanted: external cap change; released ownership");
                    }
                } else {
                    wanted_cap_ready.store(false);
                    if (bridge_log)
                        bridge_log("Wanted cap readback invalid; cap controls disabled");
                }
            }
            s.police_reports_available = (heat_ready.load() & 2u) != 0;
            if (heat_ready.load() & 1u) {
                auto score = native::read_wanted_score(inv, ped);
                s.wanted_score_available = bool(score);
                if (score)
                    s.wanted_score = score.value;
                else
                    heat_ready.fetch_and(~1u);
            }
            s.ragdoll_available = ragdoll_ready.load();
            s.player_extra_mask = extra_player_ready.load();
            if ((s.player_extra_mask & (3u << 14)) == (3u << 14)) {
                const auto hour = inv.invoke<int>(native::extra_player_anchors[14].hash);
                const auto minute = inv.invoke<int>(native::extra_player_anchors[15].hash);
                if (hour && minute && hour.value >= 0 && hour.value < 24 && minute.value >= 0 && minute.value < 60) {
                    s.clock_valid = true;
                    s.clock_hour = hour.value;
                    s.clock_minute = minute.value;
                } else {
                    extra_player_ready.fetch_and(~(3u << 14));
                }
            }
            AnimationPending animation_job{};
            bool have_animation = false;
            AcquireSRWLockExclusive(&animation_lock);
            if (animation_pending_size) {
                animation_job = animation_pending[0];
                for (std::size_t i = 1; i < animation_pending_size; ++i)
                    animation_pending[i - 1] = animation_pending[i];
                --animation_pending_size;
                have_animation = true;
            }
            ReleaseSRWLockExclusive(&animation_lock);
            if (have_animation) {
                const bool owner_valid = animation_job.lo == ped.low && animation_job.hi == ped.high &&
                    now >= animation_job.stamp && now - animation_job.stamp <= 2000 && s.health > 0 && !s.in_vehicle;
                bool ok = false;
                if (owner_valid && animation_job.action.kind == AnimationActionKind::PlayScenario) {
                    auto result = inv.invoke<void>(kTaskStartScenarioInPlaceHash, ped,
                        animation_job.action.scenario_hash, -1, true, 0u, s.heading, false);
                    ok = bool(result);
                    action_status.store(ok ? "scenario playback requested" : "scenario playback native failed");
                } else if (owner_valid && animation_job.action.kind == AnimationActionKind::Stop) {
                    auto result = inv.invoke<void>(kClearPedTasks, ped, false, false);
                    ok = bool(result);
                    action_status.store(ok ? "current ped task cleared" : "animation stop native failed");
                } else {
                    action_status.store("animation request expired or character changed");
                }
                if (ok) ++completed; else ++failed;
            }
            Pending job{};
            bool have = false;
            AcquireSRWLockExclusive(&action_lock);
            if (pending_size) {
                job = pending[0];
                for (std::size_t i = 1; i < pending_size; ++i)
                    pending[i - 1] = pending[i];
                --pending_size;
                have = true;
            }
            ReleaseSRWLockExclusive(&action_lock);
            if (have) {
                bool valid = job.lo == ped.low && job.hi == ped.high && now >= job.stamp &&
                             now - job.stamp <= 2000 && s.health > 0 &&
                             !(job.action.kind==ActionKind::FreezePlayer&&teleport_controller.active());
                if (valid && job.action.kind == ActionKind::NeverWanted) {
                    bool ok = s.wanted_cap_available && wanted_cap.set(inv, job.action.on);
                    never_wanted.store(wanted_cap.active());
                    if (ok) {
                        auto cap = native::read_wanted_cap(inv);
                        s.wanted_cap_available = bool(cap);
                        s.wanted_cap = cap ? cap.value : -1;
                        ok = bool(cap);
                        if (ok && job.action.on) {

                            auto result = native::clear_wanted_and_reports(inv, ped, s);
                            ok = result.cleared;
                            s.wanted_score_available = result.score_known;
                            s.wanted_score = result.score;
                        }
                    }
                    if (ok) {
                        ++completed;
                        const char* message = !job.action.on ? "previous wanted cap restored or released"
                            : s.wanted_score_available && s.wanted_score > 0
                                ? "wanted cap zero verified; residual wanted score remains"
                                : "wanted cap zero verified";
                        action_status.store(message);
                        if (bridge_log)
                            bridge_log(message);
                    } else {
                        ++failed;
                        action_status.store("wanted cap request failed; check cap and log");
                        if (bridge_log)
                            bridge_log(
                                "Never Wanted request failed; cap restoration may require a game restart");
                    }
                } else if (valid && teleport_action(job.action.kind)) {
                    const auto k=job.action.kind;
                    vi_teleport::Port tp{tp_inv};
                    native::Vec3 dest{job.action.x,job.action.y,job.action.z,0};
                    const bool ground=k==ActionKind::TeleportGround||k==ActionKind::TeleportWaypoint;
                    bool ok=!spawn_busy.load()&&!teleport_controller.active()&&vi_teleport::same_mover(mover,job.teleport_mover)&&s.teleport_position_valid&&
                        (teleport_mask.load()&teleport_required(k))==teleport_required(k)&&
                        (!mover.vehicle||(s.teleport_vehicle_available&&(!ground||s.teleport_vehicle_ground_available)));
                    if(k==ActionKind::UndoTeleport){ok=ok&&undo_available.load()&&vi_teleport::same_mover(mover,undo_mover);dest=undo_origin;}
                    if(k==ActionKind::TeleportWaypoint&&ok){auto wp=tp.waypoint();ok=bool(wp);if(ok)dest=wp.value;}

                    std::lock_guard drive_lock(auto_drive_mutex);
                    const auto driving=auto_drive_controller.status();
                    if(mover.vehicle&&(driving.active||driving.pending))ok=false;
                    if(ok){auto from=tp.position(mover.entity);ok=from&&teleport_controller.begin(tp,mover.entity,from.value,dest,
                        ground?vi_teleport::Mode::Ground:vi_teleport::Mode::Exact,k==ActionKind::UndoTeleport,now,mover.vehicle);}
                    if(ok){active_teleport_mover=mover;teleport_busy.store(true);action_status.store(mover.vehicle?"Vehicle teleport loading destination collision":"Teleport loading destination collision");}
                    else {++failed;action_status.store("Teleport rejected: mover changed, stop Auto Drive, check waypoint or native availability");}
                } else if (valid && (job.action.kind == ActionKind::HoldWeather || job.action.kind == ActionKind::HoldSpeed)) {
                    const bool weather = job.action.kind == ActionKind::HoldWeather;
                    auto& flag = weather ? hold_weather_requested : hold_speed_requested;
                    const auto request = weather
                        ? (job.action.on ? PlayerAction{ActionKind::SetWeather,false,job.action.x} : PlayerAction{ActionKind::ResetWeather})
                        : PlayerAction{ActionKind::TimeScale,false,job.action.on ? job.action.x : 1.f};
                    if (native::extra_available(s.player_extra_mask,job.action.kind) && native::execute_action(inv,ped,request,s,&accuracy_override)) {
                        flag.store(job.action.on); if (weather) held_weather=job.action.x; else held_speed=job.action.x;
                        ++completed; action_status.store(job.action.on ? "World override requested" : "World override stopped");
                    } else { flag.store(false); ++failed; action_status.store("World override request failed"); }
                } else if (valid && job.action.kind == ActionKind::AutoHeal) {
                    auto_heal_requested.store(job.action.on);
                    ++completed;
                    action_status.store(job.action.on ? "Auto heal enabled for current character" : "Auto heal disabled");
                } else if (valid && job.action.kind == ActionKind::ClearWanted) {
                    auto result = native::clear_wanted_and_reports(inv, ped, s);
                    s.wanted_score_available = result.score_known;
                    s.wanted_score = result.score;
                    if (result.cleared) {
                        ++completed;
                        const char* message = result.score_known && result.score == 0
                            ? (result.reports_cancelled ? "wanted score zero; police reports cancelled"
                                                       : "wanted score zero; police reports not confirmed")
                            : "wanted clear returned; residual score not verified";
                        action_status.store(message);
                        if (bridge_log)
                            bridge_log(message);
                    } else {
                        ++failed;
                        action_status.store("wanted clear failed");
                    }
                } else if (valid && native::execute_action(inv, ped, job.action, s, &accuracy_override)) {
                    if (job.action.kind == ActionKind::ResetWeather || job.action.kind == ActionKind::SetWeather) hold_weather_requested.store(false);
                    if (job.action.kind == ActionKind::TimeScale) hold_speed_requested.store(false);
                    if (job.action.kind == ActionKind::God)
                        god_requested.store(job.action.on);
                    if (job.action.kind == ActionKind::InfiniteAmmo)
                        ammo_requested.store(job.action.on);
                    if (job.action.kind == ActionKind::PerfectAccuracy)
                        accuracy_requested.store(job.action.on && accuracy_override.active);
                    ++completed;
                    const auto verified=native::verify_player_apply(inv,ped,job.action,s);
                    action_status.store(verified==feedback::Verification::Match?feedback::player_success(job.action.kind):
                        verified==feedback::Verification::Mismatch?"Action dispatched; readback mismatch":feedback::vi_dispatched(job.action.kind));
                    if (bridge_log)
                        bridge_log(action_status.load());
                } else {
                    ++failed;
                    action_status.store("action rejected or faulted");
                    if (bridge_log)
                        bridge_log("Player action rejected or faulted");
                }
            }

            static ULONGLONG last_auto_heal = 0;
            if (s.health <= 0) auto_heal_requested.store(false);
            if (writes.load() && auto_heal_requested.load() && s.health < s.max_health &&
                s.health > 0 && now - last_auto_heal >= 1000) {
                last_auto_heal = now;
                if (!native::execute_action(inv, ped, {ActionKind::Heal}, s)) {
                    auto_heal_requested.store(false);
                    action_status.store("Auto heal failed; disabled");
                }
            }
            if (s.health <= 0) { hold_weather_requested.store(false); hold_speed_requested.store(false); undo_available.store(false); }
            if (writes.load() && s.health > 0 && now - last_world_refresh >= 1000) {
                last_world_refresh = now;
                if (hold_weather_requested.load() && !native::execute_action(inv,ped,{ActionKind::SetWeather,false,held_weather},s)) hold_weather_requested.store(false);
                if (hold_speed_requested.load() && !native::execute_action(inv,ped,{ActionKind::TimeScale,false,held_speed},s)) hold_speed_requested.store(false);
            }

            static ULONGLONG last_ammo_refresh = 0;
            if (writes.load() && s.health > 0 && ammo_requested.load() && now - last_ammo_refresh >= 500) {
                last_ammo_refresh = now;
                if (!native::execute_action(inv, ped, {ActionKind::InfiniteAmmo, true}, s)) {
                    ammo_requested.store(false);
                    action_status.store("Infinite ammo refresh failed; disabled");
                }
            }
            if (writes.load()) {
                vehicle_tick(inv, ped, s, now);
                stat_tick(inv, ped, now, s.health > 0);
            }
        }
    }
    if (weapon_scan_requested.exchange(false)) {
        if (!scan_live_weapon_registry(ped, s.health)) {
            weapon_give_all_after_scan.store(false);
            weapon_give_all_owner_low.store(0);
            weapon_give_all_owner_high.store(0);
            weapon_status.store("live weapon catalogue scan did not complete");
        }
    }
    {
        std::lock_guard lock(bank_mutex);
        const auto prev=bank_controller.status(bank_engine.capabilities(),s.ped_low,s.ped_high,now,bank_story_player(s)).completion;
        bank_controller.tick(bank_engine,s.ped_low,s.ped_high,now,bank_story_player(s));
        const auto b=bank_controller.status(bank_engine.capabilities(),s.ped_low,s.ped_high,now,bank_story_player(s));
        bank_pending.store(b.busy);
        if(b.completion!=prev&&bridge_log){
            char msg[256]{};
            std::snprintf(msg,sizeof(msg),"Banking %s: %lld -> %lld (accepted %lld) | %s",
                b.account==vi::banking::Account::Wallet?"wallet":"BuckMe",
                static_cast<long long>(b.before),static_cast<long long>(b.after),
                static_cast<long long>(b.accepted),b.message);bridge_log(msg);
        }
    }
    process_item_grant(ped,s.health,now);
    process_weapon_grants(ped, s.health);
    {std::lock_guard lock(black_hole_mutex);
        s.writes_enabled=writes.load()&&s.extras_valid&&s.health>0;
        native::Invoker bh_inv(black_hole_backend,nullptr,4);
        black_hole_controller.tick(bh_inv,s,black_hole_ready.load(),[](uint64_t addr,void* out,size_t n){return read(static_cast<std::uintptr_t>(addr),out,n);});
    }
    wardrobe_tick(s,now);
    publish(s);
    status.store(writes.load() ? "Player ready" : "Player ready (read-only)");
    if (samples == 1 && bridge_log) {
        char msg[300]{};
        std::snprintf(msg, sizeof(msg),
                      "Native first sample: frame=%d thread=%d timer=%d health=%d coords=%.2f,%.2f,%.2f "
                      "heading=%.2f model=%08X vehicle=%d",
                      s.frame, s.script_thread, s.timer_ms, s.health, s.x, s.y, s.z, s.heading, s.model,
                      s.in_vehicle ? 1 : 0);
        bridge_log(msg);
    }
}
void hook_ped(native::Context* ctx) {
    original_ped(ctx);
    bool expected = false;
    if (!enabled.load() || !busy.compare_exchange_strong(expected, true))
        return;
    sample(ctx);
    busy.store(false);
}
bool install_native_probe(const Image& im, const native::Discovery& d, DWORD timestamp, Log log, bool player,
                          bool vehicle) noexcept {
    if (im.size < (64u << 20) || timestamp != native::expected_build) {
        log("Native live probe refused: build timestamp mismatch");
        weapon_backend_ready.store(false);
        weapon_status.store("armory unavailable: unsupported game build");
        return false;
    }
    if (player) {
        const bool weapons_ok = validate_weapon_backend(im, timestamp);
        log(weapons_ok ? "Async weapon inventory task path matched GTA VI 1.0.2.1"
                       : "Live weapon grants unavailable: async inventory task path could not be validated");
        {
            std::lock_guard lock(bank_mutex);
            bank_controller={};bank_pending.store(false);
            const auto caps=bank_engine.initialise(im.base,im.size,timestamp);
            log(caps.read?"Banking balance getter contracts matched":"Banking unavailable: balance getter/build validation failed");
            log(caps.wallet?"Wallet payment contract matched":"Wallet credit unavailable");
            log(caps.bank?"BuckMe deposit contracts matched":"BuckMe credit unavailable");
        }
        bool items_ok=item_engine.initialise(im.base,im.size,timestamp);
        for(size_t j=0;j<vi::inventory::count_hashes.size();++j){
            const auto r=d.find(vi::inventory::count_hashes[j]);
            item_count_handlers[j]=r&&*r<im.size?reinterpret_cast<Handler>(im.base+*r):nullptr;
            if(!item_count_handlers[j])items_ok=false;
        }
        item_readback={};item_preflight_id=-1;item_tx_ready.store(items_ok);
        item_grant_status.store(items_ok?"Select a consumable":"Inventory transaction or count getters unavailable on this build");
        log(items_ok?"Consumable slot transaction, inventory registry and count getters matched":"Consumable grant unavailable: inventory lookup, slot transaction or count validation failed");
    }
    for (std::size_t i = 0; i <= 8; ++i) {
        auto a = native::anchors[i];
        auto found = d.find(a.hash);
        if (!found || *found != a.rva) {
            log("Native live probe refused: missing or mismatched reference RVA");
            return false;
        }
        handlers[i] = reinterpret_cast<Handler>(im.base + *found);
    }
    if (player) {
        const auto scenario_rva = d.find(kTaskStartScenarioInPlaceHash);
        const auto clear_tasks_rva = d.find(kClearPedTasks);
        scenario_ready.store(bool(scenario_rva));
        clear_tasks_ready.store(bool(clear_tasks_rva));
        scenario_handler = scenario_rva ? reinterpret_cast<Handler>(im.base + *scenario_rva) : nullptr;
        clear_tasks_handler = clear_tasks_rva ? reinterpret_cast<Handler>(im.base + *clear_tasks_rva) : nullptr;
        log(scenario_rva ? "Scenario playback native uniquely discovered" : "Scenario playback native unavailable or ambiguous");
        log(clear_tasks_rva ? "Ped task clear native uniquely discovered" : "Ped task clear native unavailable or ambiguous");
        bool all = true;
        for (std::size_t i = 0; i < player_handlers.size(); ++i) {
            auto a = native::player_anchors[i];
            auto f = d.find(a.hash);
            char msg[180]{};
            bool ok = f && *f == a.rva;
            std::snprintf(msg, sizeof(msg), "Player anchor: %s %s", a.name,
                          ok ? "match" : "MISSING/MISMATCH");
            log(msg);
            if (ok)
                player_handlers[i] = reinterpret_cast<Handler>(im.base + *f);
            else
                all = false;
        }
        writes.store(all);
        unsigned tm=0;
        for(size_t i=0;i<teleport_handlers.size();++i){const auto a=vi_teleport::required[i];auto r=d.find(a.hash);
            const bool ok=all&&r&&*r==a.rva&&*r<im.size;
            teleport_handlers[i]=ok?reinterpret_cast<Handler>(im.base+*r):nullptr;if(ok)tm|=1u<<i;}
        teleport_mask.store(tm);
        log((tm&tp_exact)==tp_exact?"Teleport exact coordinate contracts matched":"Teleport exact coordinate contracts incomplete");
        log((tm&tp_waypoint)==tp_waypoint?"Teleport ground and waypoint contracts matched":"Teleport ground or waypoint contracts incomplete");
        {
            std::lock_guard lock(wardrobe_mutex);
            const auto r=d.find(vi::wardrobe::wear_hash);
            const bool ok=all&&r&&*r==vi::wardrobe::wear_rva&&*r<im.size&&wardrobe_engine.initialise(im.base,im.size);
            wardrobe_wear_handler=ok?reinterpret_cast<Handler>(im.base+*r):nullptr;
            log(ok?"GTA VI live wardrobe contracts matched; gameplay verification pending":"GTA VI live wardrobe unavailable: build or signature mismatch");
        }
        bool bh_ok=all;
        for(size_t j=0;j<vi_black_hole::required.size();++j){
            const auto h=vi_black_hole::required[j];const auto r=d.find(h);
            const bool damage_anchor_matches=r&&
                (h!=vi_black_hole::h::set_health||*r==native::player_anchors[1].rva)&&
                (h!=vi_black_hole::h::set_engine||*r==native::vehicle_extra_anchors[2].rva);
            const bool available=r&&*r<im.size&&damage_anchor_matches;
            const bool optional=h==vi_black_hole::h::meteor||h==vi_black_hole::h::explode||
                h==vi_black_hole::h::entity_model||h==vi_black_hole::h::set_health||h==vi_black_hole::h::set_engine||h==vi_black_hole::h::attached_to||h==vi_black_hole::h::project||h==vi_black_hole::h::last_vehicle||h==vi_black_hole::h::vehicle_blip||h==vi_black_hole::h::ragdoll_state||h==vi_black_hole::h::impulse||h==vi_black_hole::h::quake_airborne||h==vi_black_hole::h::quake_shake;
            if(!available&&!optional)bh_ok=false;
            black_hole_handlers[j]=available?reinterpret_cast<Handler>(im.base+*r):nullptr;
        }
        black_hole_ready.store(bh_ok);

        for(std::size_t j=0;j<vi_custom_underglow::hashes.size();++j){const auto r=d.find(vi_custom_underglow::hashes[j]);
            custom_underglow_handlers[j]=all&&r&&*r<im.size?reinterpret_cast<Handler>(im.base+*r):nullptr;}
        custom_underglow_ready.store(custom_underglow_handlers[0]&&custom_underglow_handlers[1]);
        custom_dimensions_ready.store(custom_underglow_handlers[2]!=nullptr);
        log(custom_underglow_ready.load()?"Custom underglow: dynamic light and transform contracts discovered":"Custom underglow: native contracts incomplete");
        log(bh_ok?"GTA VI black hole native contracts discovered; runtime validation pending":"GTA VI black hole native contracts incomplete");
        if (!all)
            log("Player actions refused: additional anchors incomplete; read-only fallback");
        std::uint32_t mask = 0;
        for (std::size_t i = 0; i < extra_player_handlers.size(); ++i) {
            auto a = native::extra_player_anchors[i];
            auto f = d.find(a.hash);
            bool ok = all && f && *f == a.rva;
            char msg[180]{};
            std::snprintf(msg, sizeof(msg), "Optional player anchor: %s %s", a.name,
                          ok ? "match" : "MISSING/MISMATCH");
            log(msg);
            if (ok) {
                extra_player_handlers[i] = reinterpret_cast<Handler>(im.base + *f);
                mask |= 1u << i;
            }
        }
        extra_player_ready.store(mask);
        auto a = native::ragdoll_anchor;
        auto found = d.find(a.hash);
        bool rag_ok = all && found && *found == a.rva;
        if (rag_ok)
            ragdoll_handler = reinterpret_cast<Handler>(im.base + *found);
        ragdoll_ready.store(rag_ok);
        log(rag_ok ? "Optional ragdoll anchor matched" : "Optional ragdoll anchor unavailable");
        bool cap_ok = all;
        for (std::size_t i = 0; i < wanted_handlers.size(); ++i) {
            auto a = native::wanted_anchors[i];
            auto f = d.find(a.hash);
            bool ok = f && *f == a.rva;
            char msg[160]{};
            std::snprintf(msg, sizeof(msg), "Wanted cap anchor: %s %s", a.name,
                          ok ? "match" : "MISSING/MISMATCH");
            log(msg);
            if (ok)
                wanted_handlers[i] = reinterpret_cast<Handler>(im.base + *f);
            else
                cap_ok = false;
        }
        std::uint32_t heat_mask = 0;
        for (std::size_t i = 0; i < heat_handlers.size(); ++i) {
            const auto a = native::heat_anchors[i];
            const auto f = d.find(a.hash);
            const bool ok = all && f && *f == a.rva;
            char msg[160]{};
            std::snprintf(msg, sizeof(msg), "Wanted score/report anchor: %s %s", a.name,
                          ok ? "match" : "MISSING/MISMATCH");
            log(msg);
            if (ok) {
                heat_handlers[i] = reinterpret_cast<Handler>(im.base + *f);
                heat_mask |= 1u << i;
            }
        }
        heat_ready.store(heat_mask);
        wanted_cap_ready.store(cap_ok);
        if (!cap_ok)
            log("Preventive Never Wanted unavailable; other verified player actions unchanged");
    }
    if (vehicle && writes.load()) {
        const bool tracker_reader_ok = vehicle_tracker_reader.configure(im.base, timestamp, im.size);
        log(tracker_reader_ok ? "Vehicle tracker component reader matched GTA VI 1.0.2.1"
                              : "Vehicle tracker component reader unavailable for this image");
        const bool neon_functions_ok = vehicle_neon_controller.configure(im.base, timestamp, im.size);
        log(neon_functions_ok ? "Experimental vehicle neon reference functions passed image and executable-page checks"
                              : "Experimental vehicle neon unavailable for this image");
        log(vehicle_neon_controller.channels_available()
                ? "Experimental neon channel setter available; runtime road-vehicle and engine-component gates remain active"
                : "Experimental neon channel setter unavailable");
        log(vehicle_neon_controller.colour_available()
                ? "Experimental neon RGB setter available; runtime road-vehicle and shader-effect gates remain active"
                : "Experimental neon RGB setter unavailable");
        bool mod_ok = true, spawn_ok = true;
        for (std::size_t i = 0; i < vehicle_handlers.size(); ++i) {
            auto a = native::vehicle_anchors[i];
            auto f = d.find(a.hash);
            bool ok = f && *f == a.rva;
            char msg[180]{};
            std::snprintf(msg, sizeof(msg), "Vehicle anchor: %s %s", a.name,
                          ok ? "match" : "MISSING/MISMATCH");
            log(msg);
            if (ok)
                vehicle_handlers[i] = reinterpret_cast<Handler>(im.base + *f);
            else if (i < native::vehicle_modifier_count)
                mod_ok = false;
            else
                spawn_ok = false;
        }
        bool door_ok = mod_ok, engine_ok = mod_ok, ownership_ok = mod_ok, lock_ok = mod_ok;
        for (std::size_t i = 0; i < vehicle_extra_handlers.size(); ++i) {
            auto a = native::vehicle_extra_anchors[i];
            auto f = d.find(a.hash);
            bool ok = f && *f == a.rva;
            if (ok)
                vehicle_extra_handlers[i] = reinterpret_cast<Handler>(im.base + *f);
            else if (i < 2)
                door_ok = false;
            else if (i == 2)
                engine_ok = false;
            else if (i < 5)
                ownership_ok = false;
            else
                lock_ok = false;
            char msg[160]{};
            std::snprintf(msg, sizeof(msg), "Optional vehicle anchor: %s %s", a.name,
                          ok ? "match" : "unavailable");
            log(msg);
        }
        std::uint32_t feature_mask = 0;
        for (std::size_t i = 0; i < vehicle_feature_handlers.size(); ++i) {
            const auto a = native::vehicle_feature_anchors[i];
            const auto f = d.find(a.hash);
            const bool ok = f && *f == a.rva;
            if (ok) {
                vehicle_feature_handlers[i] = reinterpret_cast<Handler>(im.base + *f);
                feature_mask |= 1u << i;
            }
            char msg[180]{};
            std::snprintf(msg, sizeof(msg), "Optional vehicle feature anchor: %s %s", a.name,
                          ok ? "match" : "unavailable");
            log(msg);
        }
        vehicle_feature_ready.store(feature_mask);
        std::uint32_t tracker_native_mask = 0;
        for (std::size_t i = 0; i < vehicle_tracker_handlers.size(); ++i) {
            const auto a = native::vehicle_tracker_anchors[i];
            const auto f = d.find(a.hash);
            const bool ok = f && *f == a.rva;
            if (ok) {
                vehicle_tracker_handlers[i] = reinterpret_cast<Handler>(im.base + *f);
                tracker_native_mask |= 1u << i;
            }
            char msg[180]{};
            std::snprintf(msg, sizeof(msg), "Vehicle tracker/preset anchor: %s %s", a.name,
                          ok ? "match" : "unavailable");
            log(msg);
        }
        vehicle_tracker_native_ready.store(tracker_native_mask);
        std::uint32_t physics_native_mask = 0;
        for (std::size_t i = 0; i < vehicle_physics_handlers.size(); ++i) {
            const auto a = native::vehicle_physics_anchors[i];
            const auto f = d.find(a.hash);
            const bool ok = a.rva > 0 && a.rva < im.size && f && *f == a.rva;
            if (ok) {
                vehicle_physics_handlers[i] = reinterpret_cast<Handler>(im.base + a.rva);
                physics_native_mask |= 1u << i;
            }
            char msg[180]{};
            std::snprintf(msg, sizeof(msg), "Optional vehicle physics native: %s %s", a.name,
                          ok ? "RVA and signature match" : "unavailable");
            log(msg);
        }
        const std::uint32_t full_physics_mask = (1u << vehicle_physics_handlers.size()) - 1u;
        vehicle_physics_native_ready.store(physics_native_mask);
        const bool physics_ok = physics_native_mask == full_physics_mask;
        vehicle_physics_ready.store(physics_ok);
        std::uint32_t optional_action_mask = 0;
        for (std::size_t i = 0; i < vehicle_optional_action_handlers.size(); ++i) {
            const auto a = native::vehicle_optional_action_anchors[i];
            const auto f = d.find(a.hash);
            const bool ok = f && *f > 0 && *f < im.size && (a.rva ? *f==a.rva : i>=native::VDriveToCoord);
            if (ok) {
                vehicle_optional_action_handlers[i] = reinterpret_cast<Handler>(im.base + *f);
                optional_action_mask |= 1u << i;
            }
            char msg[180]{};
            std::snprintf(msg, sizeof(msg), "Optional vehicle action native: %s %s", a.name,
                          ok ? (a.rva ? "RVA and signature match" : "unique optional native match") : "unavailable");
            log(msg);
        }
        if ((optional_action_mask & native::vehicle_flip_ready_mask) != native::vehicle_flip_ready_mask)
            optional_action_mask &= ~native::vehicle_flip_ready_mask;
        vehicle_optional_action_ready.store(optional_action_mask);
        doors_ready.store(door_ok);
        engine_restore_ready.store(engine_ok);
        ownership_ready.store(ownership_ok);
        lock_ready.store(lock_ok);
        log(ownership_ok ? "Vehicle ownership flag anchors matched" : "Vehicle ownership flags unavailable");
        vehicle_ready.store(mod_ok);
        spawn_ready.store(mod_ok && spawn_ok && entity_spawn.configure(im.base, im.size));
        bool ped_ok=spawn_ready.load()&&player;
        for(std::size_t i=0;i<ped_spawn_handlers.size();++i){
            const auto r=d.find(native::ped_spawn::required[i].hash);
            if(!r||*r>=im.size)ped_ok=false;
            else ped_spawn_handlers[i]=reinterpret_cast<Handler>(im.base+*r);
        }
        ped_spawn_ready.store(ped_ok);ped_spawn_status.store(ped_ok?"Ped spawner ready":"Ped spawner unavailable: native/helper validation failed");
        log(ped_spawn_status.load());
        vehicle_status.store(mod_ok ? "Vehicle controls ready"
                                    : "vehicle anchors incomplete; player-only fallback");
        log(mod_ok ? "Vehicle modifier anchors matched" : "Vehicle modifier disabled: anchor mismatch");
        log(physics_ok ? "Vehicle physics controls validated through unique GTA VI native discovery"
                       : "Vehicle physics controls unavailable; other vehicle controls unchanged");
        log(spawn_ready.load()
                ? "Vehicle async spawner armed; runtime script type and strong handle checks required"
                : "Vehicle async spawner disabled: anchor/helper validation failed");
    }
    if (player && writes.load()) {
        bool stat_ok = true;
        for (std::size_t i = 0; i < stat_handlers.size(); ++i) {
            auto a = native::stat_anchors[i];
            auto f = d.find(a.hash);
            bool ok = f && *f == a.rva;
            if (ok)
                stat_handlers[i] = reinterpret_cast<Handler>(im.base + *f);
            else
                stat_ok = false;
            char msg[160]{};
            std::snprintf(msg, sizeof(msg), "Stat anchor: %s %s", a.name, ok ? "match" : "unavailable");
            log(msg);
        }

        constexpr std::uint32_t stats_rva = 0x0a922f98;
        if (stat_ok && span_ok(stats_rva, sizeof(std::uintptr_t), im.size)) {
            stats_global = im.base + stats_rva;
            AcquireSRWLockExclusive(&stats_lock);
            stats_state.status = "Select a stat and find live scopes";
            ReleaseSRWLockExclusive(&stats_lock);
            stats_ready.store(true);
            log("Stats editor armed; explicit scope lookup and read required");
        } else
            log("Stats editor disabled: anchors or interface RVA unavailable");
    }


    auto init = MH_Initialize();
    if (init != MH_OK && init != MH_ERROR_ALREADY_INITIALIZED) {
        log("Native MinHook init failed");
        return false;
    }
    auto target = reinterpret_cast<void*>(handlers[0]);
    if (MH_CreateHook(target, reinterpret_cast<void*>(&hook_ped), reinterpret_cast<void**>(&original_ped)) !=
        MH_OK) {
        log("Native PLAYER_PED_ID hook creation refused");
        return false;
    }
    bridge_log = log;
    status.store("waiting for game script callback");
    enabled.store(true);
    if (MH_EnableHook(target) != MH_OK) {
        enabled.store(false);
        MH_RemoveHook(target);
        log("Native PLAYER_PED_ID hook enable failed");
        return false;
    }
    log(writes.load() ? "Native player probe armed; fixed local-player allowlist"
                      : "Native read-only probe armed; PLAYER_PED_ID callback");
    return true;
}
#else
void process_weapon_grants_async(const native::Guid&, int) noexcept {}
#endif
bool scan(const Image& im, Log log, bool live, bool player, bool vehicle) {
    IMAGE_DOS_HEADER dos{};
    IMAGE_NT_HEADERS64 nt{};
    if (!im.base || !read(im.base, dos) || dos.e_magic != IMAGE_DOS_SIGNATURE || dos.e_lfanew <= 0 ||
        !span_ok(dos.e_lfanew, sizeof(nt), im.size) || !read(im.base + dos.e_lfanew, nt) ||
        nt.Signature != IMAGE_NT_SIGNATURE || nt.FileHeader.Machine != IMAGE_FILE_MACHINE_AMD64 ||
        nt.OptionalHeader.Magic != IMAGE_NT_OPTIONAL_HDR64_MAGIC ||
        nt.FileHeader.SizeOfOptionalHeader < sizeof(IMAGE_OPTIONAL_HEADER64) ||
        nt.OptionalHeader.NumberOfRvaAndSizes <= IMAGE_DIRECTORY_ENTRY_EXCEPTION ||
        !nt.FileHeader.NumberOfSections || nt.FileHeader.NumberOfSections > 96)
        return false;
    const auto size = nt.OptionalHeader.SizeOfImage;
    if (!size || size > im.size)
        return false;
    const auto sec_off = std::uint64_t(dos.e_lfanew) + offsetof(IMAGE_NT_HEADERS64, OptionalHeader) +
                         nt.FileHeader.SizeOfOptionalHeader;
    std::vector<IMAGE_SECTION_HEADER> sections(nt.FileHeader.NumberOfSections);
    if (!span_ok(sec_off, sections.size() * sizeof(sections[0]), size) ||
        !read(im.base + sec_off, sections.data(), sections.size() * sizeof(sections[0])))
        return false;
    IMAGE_SECTION_HEADER text{};
    bool found = false;
    for (const auto& s : sections)
        if (std::memcmp(s.Name, ".text\0", 6) == 0 && (s.Characteristics & IMAGE_SCN_MEM_EXECUTE)) {
            if (found)
                return false;
            text = s;
            found = true;
        }
    const auto& pd = nt.OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_EXCEPTION];
    constexpr std::uint32_t max_text = 512u * 1024 * 1024, max_pdata = 64u * 1024 * 1024;
    auto text_size = text.Misc.VirtualSize;
    if (!found || !text_size || text_size > max_text || !span_ok(text.VirtualAddress, text_size, size) ||
        !pd.VirtualAddress || pd.Size < sizeof(RUNTIME_FUNCTION) || pd.Size % sizeof(RUNTIME_FUNCTION) ||
        pd.Size > max_pdata || !span_ok(pd.VirtualAddress, pd.Size, size))
        return false;
    char name[512]{};
    WideCharToMultiByte(CP_UTF8, 0, im.name, -1, name, sizeof(name), nullptr, nullptr);
    char msg[768]{};
    std::snprintf(
        msg, sizeof(msg), "Native discovery: module=%s timestamp=%08lX size=%lu text=%lu unwind=%lu", name,
        static_cast<unsigned long>(nt.FileHeader.TimeDateStamp), static_cast<unsigned long>(size),
        static_cast<unsigned long>(text_size), static_cast<unsigned long>(pd.Size / sizeof(RUNTIME_FUNCTION)));
    log(msg);
    std::vector<std::uint8_t> bytes(text_size);
    std::vector<RUNTIME_FUNCTION> entries(pd.Size / sizeof(RUNTIME_FUNCTION));
    if (!read(im.base + text.VirtualAddress, bytes.data(), bytes.size()) ||
        !read(im.base + pd.VirtualAddress, entries.data(), pd.Size)) {
        log("Native discovery: image copy failed; no candidates published");
        return false;
    }
    std::vector<native::FunctionRange> ranges;
    ranges.reserve(entries.size());
    for (auto e : entries)
        ranges.push_back({e.BeginAddress, e.EndAddress});
    const auto discovered = native::discover(bytes, text.VirtualAddress, ranges);
    count.store(discovered.unique.size());
    ambiguous.store(discovered.ambiguous.size());
    std::snprintf(msg, sizeof(msg),
                  "Native discovery: examined=%zu unique=%zu ambiguous=%zu; no engine calls",
                  discovered.examined, discovered.unique.size(), discovered.ambiguous.size());
    log(msg);
    unsigned matched = 0;
    for (auto a : native::anchors) {
        auto r = discovered.find(a.hash);
        if (r) {
            if (*r == a.rva)
                ++matched;
            std::snprintf(msg, sizeof(msg), "Native candidate: %s hash=%016llX RVA=%08X reference=%08X %s",
                          a.name, static_cast<unsigned long long>(a.hash), static_cast<unsigned>(*r), a.rva,
                          *r == a.rva ? "match" : "MISMATCH");
        } else
            std::snprintf(msg, sizeof(msg), "Native candidate: %s missing or ambiguous", a.name);
        log(msg);
    }
    status.store(matched == native::anchors.size() ? "reference anchors matched; calls disabled"
                                                   : "discovery incomplete; calls disabled");
#ifdef AURORA_INDEPENDENT_DLL
    if (live && !install_native_probe(im, discovered, nt.FileHeader.TimeDateStamp, log, player, vehicle))
        status.store("live probe refused; calls disabled");
#else
    (void)live;
    (void)player;
    (void)vehicle;
#endif
    return true;
}
}
GamePort& vi_game_bridge() noexcept {
    return bridge;
}
void stop_vi_game_bridge() noexcept {
#ifdef AURORA_INDEPENDENT_DLL
    {std::lock_guard lock(bank_mutex);bank_controller.cancel();bank_engine.disable();bank_pending.store(false);}
#endif
    item_tx_ready.store(false);
    if(item_grant_pending.exchange(false))item_grant_status.store("Item request stopped; check inventory before retrying");
    {std::lock_guard lock(wardrobe_mutex);wardrobe_controller.cancel();wardrobe_engine.disable();wardrobe_wear_handler=nullptr;}
    {
        std::lock_guard lock(auto_drive_mutex);
#ifdef AURORA_INDEPENDENT_DLL
        if (auto_drive_controller.status().active && bridge_log)
            bridge_log("Auto Drive active during shutdown; take manual control before unloading");
#endif
        auto_drive_controller.suspend();
    }
    black_hole_ready.store(false);
    {std::lock_guard lock(black_hole_mutex);black_hole_controller.reset();}
    custom_underglow_ready.store(false);custom_dimensions_ready.store(false);custom_neon_armed.store(false);
    {std::lock_guard lock(custom_underglow_mutex);custom_neon_carry={};custom_underglow_controller.stop();publish_custom_underglow();}
    auto_repair_requested.store(false);
    auto_heal_requested.store(false);
    auto_protect_requested.store(false);
    hold_weather_requested.store(false);
    hold_speed_requested.store(false);
    undo_available.store(false);
    if(teleport_busy.load())action_status.store("Teleport active during shutdown; resume game and check character/vehicle freeze");
    accuracy_requested.store(false);
    accuracy_override.forget();
    if (spawn_busy.load())
        vehicle_status.store("stop with spawn pending; restart game to clear retained task");
    if (never_wanted.load())
        action_status.store("stop with wanted cap active; restart game to reset");
    writes.store(false);
    enabled.store(false);
    AcquireSRWLockExclusive(&animation_lock);
    animation_pending_size = 0;
    ReleaseSRWLockExclusive(&animation_lock);
    scenario_ready.store(false);
    clear_tasks_ready.store(false);
}
void initialise_vi_game_bridge(const char* mode, Log log) noexcept {
    if (!mode || std::strcmp(mode, "off") == 0) {
        log("Native API disabled; no game calls");
        return;
    }
    const bool vehicle = std::strcmp(mode, "native-vehicle") == 0;
    const bool player = vehicle || std::strcmp(mode, "native-player") == 0;
    const bool live = player || std::strcmp(mode, "native-readonly") == 0;
    if (std::strcmp(mode, "discover") != 0 && !live) {
        status.store("unsupported mode; calls disabled");
        log("Native API: use discover, native-readonly, native-player, native-vehicle (composition only), or "
            "off");
        return;
    }
#ifndef AURORA_INDEPENDENT_DLL
    if (live) {
        status.store("live probe requires independent composition mode");
        return;
    }
#endif
    status.store("scanning candidate image");
    log(live ? "Native API 0.5.5: discovery and validated script callback"
             : "Native API: discovery only; no engine calls");
    try {
        if (!scan(locate(log), log, live, player, vehicle)) {
            status.store("discovery failed; calls disabled");
            log("Native discovery failed: unsupported or unreadable image");
        }
    } catch (...) {
        status.store("discovery failed; calls disabled");
        log("Native discovery failed: allocation or C++ exception");
    }
}
}

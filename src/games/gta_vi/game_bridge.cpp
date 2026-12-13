#include "games/gta_vi/entry.hpp"
#include "core/speedometer_feed.hpp"
#include "games/gta_vi/natives/resolver.hpp"
#include "games/gta_vi/natives/module_selection.hpp"
#include "games/gta_vi/natives/vehicle_actions.hpp"
#include "games/gta_vi/natives/vehicle_tracker_readback.hpp"
#include "games/gta_vi/natives/vehicle_neon.hpp"
#include "games/gta_vi/natives/tracker_presets.hpp"
#include "core/vehicle_catalog.hpp"
#include "games/gta_vi/natives/stat_actions.hpp"
#include "games/gta_vi/features/weapons/live_inventory.hpp"
#ifdef AURORA_INDEPENDENT_DLL
#include "games/gta_vi/natives/vehicle_spawn_win.hpp"
#endif
#ifdef AURORA_INDEPENDENT_DLL
#include <MinHook.h>
#endif
#include <Windows.h>
#ifdef _WIN32
#include <intrin.h>
#endif
#include <TlHelp32.h>
#include <atomic>
#include <cstdio>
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
// Protected by sample_lock; independent of the 250 ms gameplay snapshot.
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

struct Pending {
    PlayerAction action;
    std::uint64_t lo, hi;
    ULONGLONG stamp;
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
};
std::array<VehiclePending, 8> vehicle_pending{};
std::size_t vehicle_pending_size = 0;
std::atomic_bool vehicle_ready{false}, spawn_ready{false}, spawn_busy{false}, vehicle_physics_ready{false};
std::atomic<std::uint32_t> vehicle_physics_native_ready{0};
std::atomic<std::uint32_t> vehicle_optional_action_ready{0};
std::atomic_bool vehicle_cruise_requested{false};
native::Guid vehicle_cruise_ped{}, vehicle_cruise_vehicle{};
std::atomic_bool vehicle_grip_requested{false};
std::atomic<float> vehicle_grip_multiplier{1.f};
native::Guid vehicle_grip_ped{}, vehicle_grip_vehicle{};
std::int32_t vehicle_grip_last_timer = -1, vehicle_grip_last_frame = -1;
ULONGLONG vehicle_jump_next = 0;
struct VehiclePresetMemory { native::Guid vehicle{}; std::uint32_t preset = 0; bool valid = false; };
std::array<VehiclePresetMemory, 32> vehicle_preset_memory{};
std::size_t vehicle_preset_memory_next = 0;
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
void publish(GameSnapshot s) noexcept {
    AcquireSRWLockExclusive(&sample_lock);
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
        s.vehicle_controls = s.writes_enabled && vehicle_ready.load();
        s.vehicle_physics_available = s.vehicle_controls && vehicle_physics_ready.load();
        const auto optional_action_mask = vehicle_optional_action_ready.load();
        const auto physics_native_mask = vehicle_physics_native_ready.load();
        s.vehicle_flip_available = s.vehicle_controls &&
            (optional_action_mask & native::vehicle_flip_ready_mask) == native::vehicle_flip_ready_mask;
        s.vehicle_tyres_available = s.vehicle_controls && (optional_action_mask & (1u << native::VFixTyre));
        s.vehicle_cruise_active = s.vehicle_controls && s.vehicle_valid && vehicle_cruise_requested.load() &&
            s.ped_low == vehicle_cruise_ped.low && s.ped_high == vehicle_cruise_ped.high &&
            s.vehicle_low == vehicle_cruise_vehicle.low && s.vehicle_high == vehicle_cruise_vehicle.high;
        s.vehicle_cruise_stop_available = s.vehicle_controls &&
            (optional_action_mask & native::vehicle_cruise_stop_ready_mask) == native::vehicle_cruise_stop_ready_mask;
        s.vehicle_cruise_available = s.vehicle_controls &&
            (physics_native_mask & (1u << native::VGetDriver)) &&
            (optional_action_mask & native::vehicle_cruise_start_ready_mask) == native::vehicle_cruise_start_ready_mask;
        s.vehicle_neon_channels_available = s.vehicle_controls && vehicle_tracker_reader.vehicle_resolver_available() &&
            vehicle_neon_controller.channels_available();
        s.vehicle_neon_colour_available = s.vehicle_controls && vehicle_tracker_reader.vehicle_resolver_available() &&
            vehicle_neon_controller.colour_available();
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
        s.auto_repair = s.vehicle_valid && auto_repair_requested.load();
        s.auto_heal = s.writes_enabled && auto_heal_requested.load();
        s.vehicle_lock_available = s.vehicle_controls && lock_ready.load();
        s.auto_protection = s.vehicle_valid && auto_protect_requested.load();
        s.undo_teleport = s.writes_enabled && undo_available.load();
        s.hold_weather = s.writes_enabled && hold_weather_requested.load();
        s.hold_speed = s.writes_enabled && hold_speed_requested.load();
        s.vehicle_doors_available = s.vehicle_controls && doors_ready.load();
        s.vehicle_engine_restore_available = s.vehicle_controls && engine_restore_ready.load();
        s.vehicle_ownership_available = s.vehicle_controls && ownership_ready.load();
        s.spawn_available = s.vehicle_controls && spawn_ready.load();
        s.spawn_busy = spawn_busy.load();
        s.spawned_model = spawned_model.load();
        s.vehicle_completed = vehicle_completed.load();
        s.vehicle_failed = vehicle_failed.load();
        s.vehicle_status = vehicle_status.load();
        return s;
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
    bool request_player_action(PlayerAction a) noexcept override {
        auto s = snapshot();
        if (!s.writes_enabled || !native::valid_action(a) ||
            !native::extra_available(s.player_extra_mask, a.kind) ||
            ((a.kind == ActionKind::Heading || a.kind == ActionKind::FreezePlayer) && s.in_vehicle) ||
            ((a.kind == ActionKind::Teleport || a.kind == ActionKind::UndoTeleport || a.kind == ActionKind::TeleportWaypoint) && s.in_vehicle) ||
            (a.kind == ActionKind::UndoTeleport && !s.undo_teleport) ||
            (a.kind == ActionKind::NeverWanted && !s.wanted_cap_available) ||
            (a.kind == ActionKind::Ragdoll && !s.ragdoll_available))
            return false;
        AcquireSRWLockExclusive(&action_lock);
        bool ok = writes.load() && enabled.load() && pending_size < pending.size();
        if (ok) {
            pending[pending_size++] = {a, s.ped_low, s.ped_high, GetTickCount64()};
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
        if (!s.player_valid || !enabled.load() || !weapon_backend_ready.load())
            return false;
        weapon_scan_requested.store(true);
        weapon_status.store("live weapon scan queued");
        return true;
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
    bool request_weapon_grant(std::uint32_t hash) noexcept override {
        const auto s = snapshot();
        if (!s.writes_enabled || !hash || !weapon_backend_ready.load()) return false;
        AcquireSRWLockExclusive(&weapon_lock);
        const bool known = std::find(weapon_catalog.begin(),
                                     weapon_catalog.begin() + weapon_catalog_size_value, hash) !=
                           weapon_catalog.begin() + weapon_catalog_size_value;
        bool ok = known && weapon_queue_size < weapon_queue.size();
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
        if (!weapon_catalog_size_value) {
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
    bool request_vehicle_action(VehicleAction a) noexcept override {
        auto s = snapshot();
        bool is_spawn = a.kind == VehicleKind::Spawn;
        const bool spawn_setting = a.kind == VehicleKind::NoKeyOnSpawn || a.kind == VehicleKind::NoTrackerOnSpawn;
        if (!s.vehicle_controls || !native::valid_vehicle_action(a) ||
            (is_spawn ? (!s.spawn_available || s.spawn_busy || s.in_vehicle) : (!spawn_setting && !s.vehicle_valid)) ||
            (a.kind == VehicleKind::Door && !s.vehicle_doors_available) ||
            (a.kind == VehicleKind::RestoreEngine && !s.vehicle_engine_restore_available) ||
            (a.kind == VehicleKind::MarkOwned && !s.vehicle_ownership_available) ||
            (a.kind == VehicleKind::DoorLock && !s.vehicle_lock_available) ||
            ((a.kind == VehicleKind::UnlockNoKey || a.kind == VehicleKind::NoKeyOnSpawn) && !s.vehicle_no_key_available) ||
            (a.kind == VehicleKind::Refuel && !(vehicle_feature_ready.load() & (1u << native::VFuelSet))) ||
            (a.kind == VehicleKind::InfiniteFuel && !s.vehicle_fuel_available) ||
            ((a.kind == VehicleKind::RemoveTracker || a.kind == VehicleKind::NoTrackerOnSpawn) && !s.vehicle_tracker_available) ||
            ((a.kind == VehicleKind::Grip || a.kind == VehicleKind::Jump) && !s.vehicle_physics_available) ||
            ((a.kind == VehicleKind::PresetNext || a.kind == VehicleKind::PresetPrevious) && !s.vehicle_presets_available) ||
            (a.kind == VehicleKind::FlipUpright && !s.vehicle_flip_available) ||
            (a.kind == VehicleKind::FixTyres && !s.vehicle_tyres_available) ||
            (a.kind == VehicleKind::OpenAllDoors && !s.vehicle_doors_available) ||
            (a.kind == VehicleKind::Cruise && a.on && !s.vehicle_cruise_available) ||
            (a.kind == VehicleKind::Cruise && !a.on && (!s.vehicle_cruise_active || !s.vehicle_cruise_stop_available)) ||
            (a.kind == VehicleKind::NeonChannels && !s.vehicle_neon_channels_available) ||
            (a.kind == VehicleKind::NeonColour && !s.vehicle_neon_colour_available))
            return false;
        AcquireSRWLockExclusive(&action_lock);
        bool ok = vehicle_ready.load() && writes.load() && enabled.load() &&
                  vehicle_pending_size < vehicle_pending.size() &&
                  (!is_spawn || (spawn_ready.load() && !spawn_busy.load()));
        if (ok) {
            vehicle_pending[vehicle_pending_size++] = {
                a, s.ped_low, s.ped_high, s.vehicle_low, s.vehicle_high, GetTickCount64()};
            if (is_spawn)
                spawn_busy.store(true);
            vehicle_status.store("vehicle request queued");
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
bool tracker_item(std::uint32_t hash) noexcept {
    return std::find(std::begin(native::tracker_items), std::end(native::tracker_items), hash) !=
           std::end(native::tracker_items);
}
bool tracker_preset(std::uint32_t hash) noexcept {
    return std::binary_search(std::begin(native::tracker_data::kTrackerPresets),
                              std::end(native::tracker_data::kTrackerPresets), hash);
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
            if (name.find(token) != std::string_view::npos) return false;
        return true;
    }
    return false;
}
std::uint32_t clean_vehicle_preset(native::Invoker& inv, native::Guid vehicle, std::uint64_t model) noexcept {
    std::vector<std::uint32_t> possible;
    if (read_vehicle_hash_array(inv, vehicle, native::VTrackerPossible, possible)) {
        for (auto preset : possible)
            if (clean_preset(preset) && !native::bodyless_vehicle_preset(preset)) return preset;
    }
    for (const auto& entry : native::tracker_data::kModelClean)
        if (entry.model == static_cast<std::uint32_t>(model) && !native::bodyless_vehicle_preset(entry.preset))
            return entry.preset;
    return 0;
}
void remove_vehicle_trackers(native::Invoker& inv, native::Guid vehicle, std::uint32_t seen = 0) noexcept {
    const auto remove_hash = native::vehicle_feature_anchors[native::VRemovePart].hash;
    if (seen && !tracker_item(seen) && seen != native::tracker_slot)
        inv.invoke<void>(remove_hash, vehicle, static_cast<std::uint64_t>(seen));
    for (auto item : native::tracker_items) inv.invoke<void>(remove_hash, vehicle, static_cast<std::uint64_t>(item));
    inv.invoke<void>(remove_hash, vehicle, static_cast<std::uint64_t>(native::tracker_slot));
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
    if (!weapon_backend_ready.load() || !give_item_handler) return;
    if (health <= 0 || !writes.load()) {
        if (active_weapon_give.active) {

            weapon_status.store("weapon give stopped; active game task retained safely");
        }
        AcquireSRWLockExclusive(&weapon_lock);
        weapon_queue_head = 0; weapon_queue_size = 0; weapon_queue_remaining.store(0);
        ReleaseSRWLockExclusive(&weapon_lock);
        return;
    }
    if (active_weapon_give.active) {
        if (active_weapon_give.ped_low != ped.low || active_weapon_give.ped_high != ped.high) {
            weapon_status.store("weapon give cancelled: player character changed; task retained safely");
            return;
        }
        const auto task = resolve_weapon_task(active_weapon_give.handle);
        if (!task) { weapon_status.store("weapon give task could not be resolved"); return; }
        const auto state = safe_u64(static_cast<std::uintptr_t>(task) + 0x10);
        const auto status_code = static_cast<std::uint32_t>((state >> 16) & 0xFF);
        if (status_code == 5) {
            const auto error = safe_u64(static_cast<std::uintptr_t>(task) + 0x20);
            unpin_weapon_task();
            active_weapon_give = {};
            if (error) { weapon_failed.fetch_add(1); weapon_status.store("game rejected weapon inventory transaction"); }
            else { weapon_granted.fetch_add(1); weapon_status.store(weapon_queue_remaining.load() ?
                    "weapon inventory transaction completed; next item queued" : "weapon inventory transaction completed"); }
        } else if (++active_weapon_give.frames > 90) {
            weapon_failed.fetch_add(1);
            weapon_status.store("weapon give timed out; task retained safely");
            weapon_backend_ready.store(false);
            weapon_queue_head = 0; weapon_queue_size = 0; weapon_queue_remaining.store(0);
            return;
        }
        return;
    }
    WeaponGrantJob job{};
    bool have = false;
    AcquireSRWLockExclusive(&weapon_lock);
    if (weapon_queue_size && (weapon_queue[weapon_queue_head].ped_low != ped.low ||
                              weapon_queue[weapon_queue_head].ped_high != ped.high)) {
        weapon_queue_head = 0; weapon_queue_size = 0; weapon_queue_remaining.store(0);
        weapon_status.store("weapon queue cancelled: player character changed");
    }
    if (weapon_queue_size) {
        job = weapon_queue[weapon_queue_head];
        weapon_queue_head = (weapon_queue_head + 1) % weapon_queue.size();
        --weapon_queue_size;
        weapon_queue_remaining.store(static_cast<std::uint32_t>(weapon_queue_size));
        have = true;
    }
    ReleaseSRWLockExclusive(&weapon_lock);
    if (!have) return;
    if (!start_weapon_give(job, ped)) {
        weapon_failed.fetch_add(1);
        weapon_status.store("could not start VI_GIVE_ITEM_TO_PED_ASYNC task");
        return;
    }
    weapon_status.store("waiting for game weapon inventory transaction");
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
struct VehicleFeatureJob { native::Guid vehicle{}; ULONGLONG born = 0; unsigned next = 0; bool active = false; unsigned removes = 0; bool fallback_applied = false; bool allow_fallback = false; bool spawn_managed = false; };
std::array<VehicleFeatureJob, 64> no_key_jobs{}, tracker_jobs{};
native::VehicleSpawn vehicle_spawn;
Handler original_ped = nullptr;
std::atomic_bool busy{false};
Log bridge_log = nullptr;
ULONGLONG last_attempt = 0;
std::int32_t last_frame = -1;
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
void fault() noexcept {
    writes.store(false);
    enabled.store(false);
    status.store("read-only probe stopped; restart with off");
    if (bridge_log)
        bridge_log("Native read-only probe failed validation or faulted; further calls disabled");
}
void update_spawn(native::VehicleSpawn::Update u) noexcept {
    using S = native::VehicleSpawn::ResultState;
    if (u.state == S::Idle)
        return;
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
void vehicle_tick(native::Invoker& inv, native::Guid ped, GameSnapshot& s, ULONGLONG now) noexcept {
    if (!vehicle_ready.load()) { auto_repair_requested.store(false); auto_protect_requested.store(false); return; }
    if (!native::read_vehicle(inv, ped, s)) {
        vehicle_ready.store(false);
        spawn_ready.store(false);
        vehicle_grip_requested.store(false);
        vehicle_status.store("vehicle readback failed; restart game");
        if (bridge_log)
            bridge_log("Vehicle diagnostics failed; backend disabled");
        return;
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
    if (vehicle_cruise_requested.load()) {
        const native::Guid current{s.vehicle_low, s.vehicle_high};
        const auto driver_now = s.vehicle_valid && native::same(ped, vehicle_cruise_ped) &&
            native::same(current, vehicle_cruise_vehicle)
                ? inv.invoke<native::Guid>(native::vehicle_physics_anchors[native::VGetDriver].hash, current, -1)
                : native::Result<native::Guid>{};
        if (!s.vehicle_valid || s.health <= 0 || !native::same(ped, vehicle_cruise_ped) ||
            !native::same(current, vehicle_cruise_vehicle) || !driver_now || !native::same(driver_now.value, ped)) {
            if (vehicle_optional_action_ready.load() & native::vehicle_cruise_stop_ready_mask)
                inv.invoke<void>(native::vehicle_optional_action_anchors[native::VClearPedTasks].hash,
                                vehicle_cruise_ped, false, false);
            vehicle_cruise_requested.store(false);
            vehicle_cruise_ped = {};
            vehicle_cruise_vehicle = {};
            vehicle_status.store("AI cruise stopped: driver or vehicle changed");
        }
    }

    if (vehicle_spawn.active() && !vehicle_spawn.blocked()) {
        auto update = vehicle_spawn.tick(inv, ped, s, now, ownership_ready.load());
        if (update.state == native::VehicleSpawn::ResultState::Success && native::valid_ped(update.vehicle)) {
            auto add_job = [&](auto& jobs) -> VehicleFeatureJob* {
                auto slot = std::find_if(jobs.begin(), jobs.end(), [](const VehicleFeatureJob& j) { return !j.active; });
                if (slot == jobs.end()) slot = jobs.begin();
                *slot = {update.vehicle, now, 0, true};
                return &*slot;
            };
            if (no_key_on_spawn.load()) add_job(no_key_jobs);
            if (no_tracker_on_spawn.load() &&
                (vehicle_feature_ready.load() & (1u << native::VRemovePart))) {
                auto* job = add_job(tracker_jobs);
                job->allow_fallback = true;
                job->spawn_managed = true;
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
    for (auto& job : tracker_jobs) {
        if (!job.active) continue;
        if (job.spawn_managed && !no_tracker_on_spawn.load()) { job.active = false; continue; }
        auto exists = inv.invoke<bool>(native::vh(native::VExists), job.vehicle);
        if (!exists || !exists.value) { job.active = false; continue; }
        constexpr ULONGLONG times[] = {0, 250, 1500, 5000};
        if (job.next >= sizeof(times) / sizeof(times[0]) || now < job.born + times[job.next]) continue;
        std::uint32_t slot_item = 0;
        const bool slot_known = vehicle_tracker_reader.read_tracker(job.vehicle, slot_item);
        std::vector<std::uint32_t> fitted_items;
        const bool items_known = read_vehicle_hash_array(inv, job.vehicle, native::VTrackerItems, fitted_items);
        std::uint32_t seen = slot_item;
        if (!seen && items_known)
            for (auto item : fitted_items) if (tracker_item(item)) { seen = item; break; }
        const bool state_known = slot_known || items_known;
        const bool tracked = seen != 0;
        if (state_known && !tracked) {
            ++job.next;
            if (job.next >= sizeof(times) / sizeof(times[0])) job.active = false;
            continue;
        }
        if (tracked) {
            remove_vehicle_trackers(inv, job.vehicle, seen);
            ++job.removes;
        }
        bool kit_has_tracker = false;
        if (job.allow_fallback && !job.fallback_applied && (!state_known || tracked)) {
            auto model = inv.invoke<std::uint64_t>(native::anchors[7].hash, job.vehicle);
            const bool safe_model = model && tracker_fallback_allowed(model.value);
            std::vector<std::uint32_t> possible;
            if (read_vehicle_hash_array(inv, job.vehicle, native::VTrackerPossible, possible))
                kit_has_tracker = std::any_of(possible.begin(), possible.end(), tracker_preset);
            if (safe_model && (tracked || kit_has_tracker)) {
                auto preset = clean_vehicle_preset(inv, job.vehicle, model.value);
                if (preset && inv.invoke<void>(native::vehicle_tracker_anchors[native::VTrackerApplyPreset].hash,
                                               job.vehicle, static_cast<std::uint64_t>(preset))) {
                    job.fallback_applied = true;
                    remove_vehicle_trackers(inv, job.vehicle);
                    if (bridge_log) {
                        char message[160]{};
                        std::snprintf(message, sizeof(message), "Spawned vehicle tracker fallback preset applied: %08X", preset);
                        bridge_log(message);
                    }
                }
            }
        }
        ++job.next;
        if (job.next >= sizeof(times) / sizeof(times[0])) job.active = false;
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
    if (job.action.kind == VehicleKind::Spawn) {
        if (valid && spawn_ready.load() && !s.in_vehicle && !vehicle_spawn.active())
            update_spawn(vehicle_spawn.begin(inv, ped, job.action, now));
        else {
            ++vehicle_failed;
            spawn_busy.store(vehicle_spawn.active());
            vehicle_status.store("spawn rejected; player changed or not on foot");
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
    if (job.action.kind == VehicleKind::PresetNext || job.action.kind == VehicleKind::PresetPrevious) {
        if (!same_vehicle) {
            ++vehicle_failed;
            vehicle_status.store("preset request rejected; vehicle changed");
            return;
        }
        const native::Guid current{s.vehicle_low, s.vehicle_high};
        std::vector<std::uint32_t> possible;
        const bool list_read = read_vehicle_hash_array(inv, current, native::VTrackerPossible, possible);
        std::uint32_t current_preset = 0, selected = 0;
        if (list_read) {
            for (const auto& entry : vehicle_preset_memory)
                if (entry.valid && native::same(entry.vehicle, current)) { current_preset = entry.preset; break; }
        }
        const bool next = job.action.kind == VehicleKind::PresetNext;
        const bool chosen = list_read && native::cycle_vehicle_preset(possible, current_preset, next, selected);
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
            vehicle_status.store(next ? "next vehicle preset applied" : "previous vehicle preset applied");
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
    if (job.action.kind == VehicleKind::NeonChannels || job.action.kind == VehicleKind::NeonColour) {
        std::uintptr_t vehicle_address = 0;
        const native::Guid current{s.vehicle_low, s.vehicle_high};
        bool ok = same_vehicle && vehicle_tracker_reader.resolve_vehicle_address(current, vehicle_address);
        if (ok && job.action.kind == VehicleKind::NeonChannels) {
            const auto mask = static_cast<std::uint8_t>(job.action.model & 0x0f);
            const std::array<bool, 4> channels{
                (mask & 1u) != 0, (mask & 2u) != 0, (mask & 4u) != 0, (mask & 8u) != 0};
            ok = vehicle_neon_controller.set_channels(vehicle_address, channels);
        } else if (ok) {
            const auto rgb = static_cast<std::uint32_t>(job.action.model);
            ok = vehicle_neon_controller.set_colour(vehicle_address,
                static_cast<std::uint8_t>((rgb >> 16) & 0xff),
                static_cast<std::uint8_t>((rgb >> 8) & 0xff),
                static_cast<std::uint8_t>(rgb & 0xff));
        }
        if (ok) {
            ++vehicle_completed;
            vehicle_status.store(job.action.kind == VehicleKind::NeonChannels
                ? "vehicle neon channels applied" : "vehicle neon colour applied");
        } else {
            ++vehicle_failed;
            vehicle_status.store("vehicle neon request refused; build, vehicle or component check failed");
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
    if (job.action.kind == VehicleKind::Cruise) {
        const native::Guid current{s.vehicle_low, s.vehicle_high};
        const auto model = inv.invoke<std::uint64_t>(native::anchors[7].hash, current);
        const bool eligible = same_vehicle && model && native::road_vehicle_model(model.value);
        const bool ok = eligible && native::set_vehicle_cruise(inv, ped, current, job.action.value, job.action.on);
        if (ok) {
            vehicle_cruise_requested.store(job.action.on);
            vehicle_cruise_ped = job.action.on ? ped : native::Guid{};
            vehicle_cruise_vehicle = job.action.on ? current : native::Guid{};
            ++vehicle_completed;
            vehicle_status.store(job.action.on ? "AI cruise started" : "AI cruise stopped");
        } else {
            ++vehicle_failed;
            vehicle_status.store("AI cruise refused; requires a supported road vehicle and driver seat");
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
    if (same_vehicle && native::modify_vehicle(inv, {s.vehicle_low, s.vehicle_high}, job.action)) {
        if (job.action.kind == VehicleKind::RemoveTracker) {
            auto slot = std::find_if(tracker_jobs.begin(), tracker_jobs.end(), [](const VehicleFeatureJob& item) { return !item.active; });
            if (slot == tracker_jobs.end()) slot = tracker_jobs.begin();
            *slot = {{s.vehicle_low, s.vehicle_high}, now, 0, true};
        }
        ++vehicle_completed;
        vehicle_status.store(job.action.kind == VehicleKind::MarkOwned
                                 ? "ownership flags sent; sale eligibility unverified"
                                 : job.action.kind == VehicleKind::RemoveTracker
                                       ? "tracker removal sent; verifying vehicle component"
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
            bridge_log("Vehicle modification completed (native returned)");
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
    if (!vehicle_grip_requested.load()) return;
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
// Run only inside the existing validated callback. Keep the gameplay tick untouched.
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
    if (speedometer_requested.load() && enabled.load() && writes.load() && vehicle_ready.load())
        speedometer_feed.publish(speed, GetTickCount64());
    ReleaseSRWLockExclusive(&sample_lock);
}
void sample(native::Context* ctx) noexcept {
    if (!enabled.load())
        return;
    vehicle_grip_tick(ctx);
    auto now = GetTickCount64();
    sample_speedometer(ctx, now);
    if (now - last_attempt < 250)
        return;
    last_attempt = now;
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
    if (writes.load()) {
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
    if (frame.value == last_frame)
        return;
    last_frame = frame.value;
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
    s.model = p.model;
    s.in_vehicle = p.in_vehicle;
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
                             !((job.action.kind == ActionKind::Teleport || job.action.kind == ActionKind::UndoTeleport || job.action.kind == ActionKind::TeleportWaypoint) && s.in_vehicle);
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
                } else if (valid && job.action.kind == ActionKind::UndoTeleport) {
                    if (undo_available.load() && native::execute_action(inv,ped,{ActionKind::Teleport,false,undo_origin.x,undo_origin.y,undo_origin.z},s)) {
                        undo_available.store(false); ++completed; action_status.store("Return teleport sent; check position");
                    } else { ++failed; action_status.store("Return teleport rejected"); }
                } else if (valid && job.action.kind == ActionKind::TeleportWaypoint) {


                    constexpr native::Hash kIsWaypointActive = 0x3954A11BDFD4E440ULL;
                    constexpr native::Hash kGetWaypointCoords = 0x3C0878C4D64CF2F8ULL;
                    const auto active = inv.invoke<bool>(kIsWaypointActive);
                    const auto destination = active && active.value
                        ? inv.invoke<native::Vec3>(kGetWaypointCoords)
                        : native::Result<native::Vec3>{native::Error::backend_fault, {}};
                    const bool destination_valid = destination && native::valid_coords(destination.value) &&
                        std::abs(destination.value.x) <= 20000.f && std::abs(destination.value.y) <= 20000.f &&
                        std::abs(destination.value.z) <= 3000.f;
                    const bool teleported = destination_valid && native::execute_action(
                        inv, ped, {ActionKind::Teleport, false, destination.value.x, destination.value.y,
                                   destination.value.z}, s);
                    if (teleported) {
                        undo_origin = {s.x, s.y, s.z, 0};
                        undo_available.store(true);
                        ++completed;
                        action_status.store("Waypoint teleport sent; check position");
                    } else {
                        ++failed;
                        action_status.store(!active || !active.value ? "No active waypoint set" :
                                            !destination ? "Waypoint coordinate lookup failed" :
                                            "Waypoint destination rejected");
                    }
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
                    if (job.action.kind == ActionKind::Teleport) {
                        undo_origin = {s.x,s.y,s.z,0};
                        undo_available.store(native::valid_action({ActionKind::Teleport,false,s.x,s.y,s.z}));
                    }
                    if (job.action.kind == ActionKind::ResetWeather || job.action.kind == ActionKind::SetWeather) hold_weather_requested.store(false);
                    if (job.action.kind == ActionKind::TimeScale) hold_speed_requested.store(false);
                    if (job.action.kind == ActionKind::God)
                        god_requested.store(job.action.on);
                    if (job.action.kind == ActionKind::InfiniteAmmo)
                        ammo_requested.store(job.action.on);
                    if (job.action.kind == ActionKind::PerfectAccuracy)
                        accuracy_requested.store(job.action.on && accuracy_override.active);
                    ++completed;
                    action_status.store("native returned; check readback");
                    if (bridge_log)
                        bridge_log("Player action completed (native returned)");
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
    if (writes.load() && s.health > 0)
        process_weapon_grants(ped, s.health);
    publish(s);
    status.store(writes.load() ? "player actions ready; offline only" : "read-only samples available");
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
            const bool ok = a.rva > 0 && a.rva < im.size && f && *f == a.rva;
            if (ok) {
                vehicle_optional_action_handlers[i] = reinterpret_cast<Handler>(im.base + a.rva);
                optional_action_mask |= 1u << i;
            }
            char msg[180]{};
            std::snprintf(msg, sizeof(msg), "Optional vehicle action native: %s %s", a.name,
                          ok ? "RVA and signature match" : "unavailable");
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
        spawn_ready.store(mod_ok && spawn_ok && vehicle_spawn.configure(im.base, im.size));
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
    auto_repair_requested.store(false);
    auto_heal_requested.store(false);
    auto_protect_requested.store(false);
    hold_weather_requested.store(false);
    hold_speed_requested.store(false);
    undo_available.store(false);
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

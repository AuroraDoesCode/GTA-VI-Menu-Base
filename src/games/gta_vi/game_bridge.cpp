#include "games/gta_vi/entry.hpp"
#include "natives/resolver.hpp"
#include "natives/module_selection.hpp"
#include "natives/vehicle_actions.hpp"
#include "natives/stat_actions.hpp"
#ifdef AURORA_INDEPENDENT_DLL
#include "natives/vehicle_spawn_win.hpp"
#endif
#ifdef AURORA_INDEPENDENT_DLL
#include <MinHook.h>
#endif
#include <Windows.h>
#include <TlHelp32.h>
#include <atomic>
#include <cstdio>
#include <cwchar>
#include <cstring>
#include <vector>
#include <limits>
#include <array>
#include <string_view>
namespace aurora {
namespace {
std::atomic<const char*> status{"disabled"};
std::atomic<std::uint64_t> count{0}, ambiguous{0};
SRWLOCK sample_lock = SRWLOCK_INIT;
GameSnapshot last_sample{};
ULONGLONG sample_time = 0;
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

struct Pending {
    PlayerAction action;
    std::uint64_t lo, hi;
    ULONGLONG stamp;
};
SRWLOCK action_lock = SRWLOCK_INIT;
std::array<Pending, 16> pending{};
std::size_t pending_size = 0;
struct VehiclePending {
    VehicleAction action;
    std::uint64_t ped_lo, ped_hi, vehicle_lo, vehicle_hi;
    ULONGLONG stamp;
};
std::array<VehiclePending, 8> vehicle_pending{};
std::size_t vehicle_pending_size = 0;
std::atomic_bool vehicle_ready{false}, spawn_ready{false}, spawn_busy{false};
std::atomic<std::uint64_t> vehicle_completed{0}, vehicle_failed{0}, spawned_model{0};
std::atomic<const char*> vehicle_status{"vehicle mode disabled"};
std::atomic_bool ragdoll_ready{false}, doors_ready{false}, engine_restore_ready{false}, ownership_ready{false}, lock_ready{false};
std::atomic<std::uint32_t> extra_player_ready{0};
std::atomic_bool ammo_requested{false}, auto_repair_requested{false}, auto_heal_requested{false};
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
        s.clock_valid = s.clock_valid && s.writes_enabled;
        s.ragdoll_available = s.writes_enabled && ragdoll_ready.load();
        s.player_extra_mask = s.writes_enabled ? extra_player_ready.load() : 0;
        s.infinite_ammo_requested = ammo_requested.load();
        s.god_requested = god_requested.load();
        s.never_wanted = never_wanted.load();
        s.wanted_score_available = s.writes_enabled && s.wanted_score_available && (heat_ready.load() & 1u);
        s.police_reports_available = s.writes_enabled && (heat_ready.load() & 2u);
        s.action_completed = completed.load();
        s.action_failed = failed.load();
        s.action_status = action_status.load();
        s.vehicle_controls = s.writes_enabled && vehicle_ready.load();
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
            ((a.kind == ActionKind::Teleport || a.kind == ActionKind::UndoTeleport) && s.in_vehicle) ||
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
    bool request_vehicle_action(VehicleAction a) noexcept override {
        auto s = snapshot();
        bool is_spawn = a.kind == VehicleKind::Spawn;
        if (!s.vehicle_controls || !native::valid_vehicle_action(a) ||
            (is_spawn ? (!s.spawn_available || s.spawn_busy || s.in_vehicle) : !s.vehicle_valid) ||
            (a.kind == VehicleKind::Door && !s.vehicle_doors_available) ||
            (a.kind == VehicleKind::RestoreEngine && !s.vehicle_engine_restore_available) ||
            (a.kind == VehicleKind::MarkOwned && !s.vehicle_ownership_available) ||
            (a.kind == VehicleKind::DoorLock && !s.vehicle_lock_available))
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
Image locate(Log log) noexcept {
    Image chosen{};
    native::ModuleSelection selection{};
    HANDLE snapshot = INVALID_HANDLE_VALUE;
    for (unsigned attempt = 0; attempt < 3; ++attempt) {
        snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPMODULE | TH32CS_SNAPMODULE32, GetCurrentProcessId());
        if (snapshot != INVALID_HANDLE_VALUE || GetLastError() != ERROR_BAD_LENGTH)
            break;
    }
    if (snapshot == INVALID_HANDLE_VALUE) {
        log("Native module search: module enumeration failed");
        return {};
    }
    MODULEENTRY32W m{};
    m.dwSize = sizeof(m);
    unsigned examined = 0, eligible = 0;
    if (Module32FirstW(snapshot, &m))
        do {
            ++examined;
            const auto base = reinterpret_cast<std::uintptr_t>(m.modBaseAddr);
            IMAGE_DOS_HEADER dos{};
            IMAGE_NT_HEADERS64 nt{};
            if (!base || m.modBaseSize < sizeof(dos) || !read(base, dos) ||
                dos.e_magic != IMAGE_DOS_SIGNATURE || dos.e_lfanew <= 0 ||
                !span_ok(dos.e_lfanew, sizeof(nt), m.modBaseSize) || !read(base + dos.e_lfanew, nt) ||
                nt.Signature != IMAGE_NT_SIGNATURE)
                continue;
            const bool x64 = nt.FileHeader.Machine == IMAGE_FILE_MACHINE_AMD64 &&
                             nt.OptionalHeader.Magic == IMAGE_NT_OPTIONAL_HDR64_MAGIC &&
                             nt.FileHeader.SizeOfOptionalHeader >= sizeof(IMAGE_OPTIONAL_HEADER64);
            const DWORD size = nt.OptionalHeader.SizeOfImage;
            if (!x64 || !size || size > m.modBaseSize)
                continue;
            const bool match = native::candidate_image(nt.FileHeader.TimeDateStamp, size, x64);
            if (size >= (32u << 20) || match) {
                char name[512]{}, msg[800]{};
                WideCharToMultiByte(CP_UTF8, 0, m.szModule, -1, name, sizeof(name), nullptr, nullptr);
                std::snprintf(msg, sizeof(msg), "Native module candidate: %s timestamp=%08lX size=%lu %s",
                              name, static_cast<unsigned long>(nt.FileHeader.TimeDateStamp),
                              static_cast<unsigned long>(size),
                              match ? "reference build candidate" : "not reference build");
                log(msg);
            }
            if (match) {
                ++eligible;
                selection.consider(base, nt.FileHeader.TimeDateStamp, size, x64);
                if (selection.selected() == base) {
                    chosen.base = base;
                    chosen.size = size;
                    wcscpy_s(chosen.name, m.szModule);
                }
            }
        } while (Module32NextW(snapshot, &m));
    CloseHandle(snapshot);
    char msg[180]{};
    std::snprintf(msg, sizeof(msg), "Native module search: examined=%u eligible=%u expected_timestamp=%08lX",
                  examined, eligible, static_cast<unsigned long>(native::expected_build));
    log(msg);
    if (!selection.selected()) {
        log(selection.ambiguous
                ? "Native module search: multiple matching images; refusing ambiguous selection"
                : "Native module search: no matching loaded game image; native execution disabled");
        return {};
    }
    return chosen;
}
struct UnwindEntry {
    std::uint32_t begin, end, unwind;
};
static_assert(sizeof(UnwindEntry) == 12);
#ifdef AURORA_INDEPENDENT_DLL
using Handler = void (*)(native::Context*);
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
native::VehicleSpawn vehicle_spawn;
Handler original_ped = nullptr;
std::atomic_bool busy{false};
Log bridge_log = nullptr;
ULONGLONG last_attempt = 0;
std::int32_t last_frame = -1;
std::uint64_t samples = 0;
unsigned clock_samples = 0;
std::int32_t validated_script_thread = 0;
// Isolate SEH in trivial functions; never swallow faults from original game calls.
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
    // No general purpose hash dispatch: fixed read probes and opt-in local player actions.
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
        // Keep the placement/seat outcome in the log. The visible completion
        // status explicitly warns if the optional ownership calls did not succeed.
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
    // Poll an existing strong handle before processing additional requests. Only the
    // elected script's original program/heap may resolve and release it.
    if (vehicle_spawn.active() && !vehicle_spawn.blocked())
        update_spawn(vehicle_spawn.tick(inv, ped, s, now, ownership_ready.load()));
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
    const bool same_vehicle = valid && s.vehicle_valid && s.vehicle_low == job.vehicle_lo && s.vehicle_high == job.vehicle_hi;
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
        ++vehicle_completed;
        vehicle_status.store(job.action.kind == VehicleKind::MarkOwned
                                 ? "ownership flags sent; sale eligibility unverified"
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
// Read-only lookup of matching stat IDs. Layout from supplied Menyoo reference;
// no stat objects are modified or retained. Scope hashes come from occupied slots.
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
        // Recheck membership against live map before every native request.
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
void sample(native::Context* ctx) noexcept {
    if (!enabled.load())
        return;
    auto now = GetTickCount64();
    if (now - last_attempt < 250)
        return;
    last_attempt = now;
    native::Guid ped{};
    if (!read_ped(ctx, &ped) || !native::valid_ped(ped))
        return;
    // ViceHook uses tail=1 for the frame/thread probes and tail=4 for SDK calls.
    // These values are reference-derived, not independently runtime-verified.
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
            // The observed script can run on different OS threads; busy serializes this path.
            static native::Guid last_ped{};
            if (last_ped.low != ped.low || last_ped.high != ped.high) {
                god_requested.store(false);
                ammo_requested.store(false);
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
                             !((job.action.kind == ActionKind::Teleport || job.action.kind == ActionKind::UndoTeleport) && s.in_vehicle);
                if (valid && job.action.kind == ActionKind::NeverWanted) {
                    bool ok = s.wanted_cap_available && wanted_cap.set(inv, job.action.on);
                    never_wanted.store(wanted_cap.active());
                    if (ok) {
                        auto cap = native::read_wanted_cap(inv);
                        s.wanted_cap_available = bool(cap);
                        s.wanted_cap = cap ? cap.value : -1;
                        ok = bool(cap);
                        if (ok && job.action.on) {
                            // Clear residual score even if the visible star count is already zero.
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
                } else if (valid && (job.action.kind == ActionKind::HoldWeather || job.action.kind == ActionKind::HoldSpeed)) {
                    const bool weather = job.action.kind == ActionKind::HoldWeather;
                    auto& flag = weather ? hold_weather_requested : hold_speed_requested;
                    const auto request = weather
                        ? (job.action.on ? PlayerAction{ActionKind::SetWeather,false,job.action.x} : PlayerAction{ActionKind::ResetWeather})
                        : PlayerAction{ActionKind::TimeScale,false,job.action.on ? job.action.x : 1.f};
                    if (native::extra_available(s.player_extra_mask,job.action.kind) && native::execute_action(inv,ped,request,s)) {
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
                } else if (valid && native::execute_action(inv, ped, job.action, s)) {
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
            // Heal only a living, unchanged local character; do not revive or spam setters.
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
            // Sustain the requested clip flag only on the same sampled local ped.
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
    original_ped(ctx); // preserve game behaviour, even after our probes are disabled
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
        return false;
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
        // User-supplied Scarlett RVA table identifies g_stats_interface.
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
    // Composition mode does not initialize MinHook; tolerate already initialized
    // for a shared owner, but never replace an existing hook.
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
        !pd.VirtualAddress || pd.Size < sizeof(UnwindEntry) || pd.Size % sizeof(UnwindEntry) ||
        pd.Size > max_pdata || !span_ok(pd.VirtualAddress, pd.Size, size))
        return false;
    char name[512]{};
    WideCharToMultiByte(CP_UTF8, 0, im.name, -1, name, sizeof(name), nullptr, nullptr);
    char msg[768]{};
    std::snprintf(
        msg, sizeof(msg), "Native discovery: module=%s timestamp=%08lX size=%lu text=%lu unwind=%lu", name,
        static_cast<unsigned long>(nt.FileHeader.TimeDateStamp), static_cast<unsigned long>(size),
        static_cast<unsigned long>(text_size), static_cast<unsigned long>(pd.Size / sizeof(UnwindEntry)));
    log(msg);
    std::vector<std::uint8_t> bytes(text_size);
    std::vector<UnwindEntry> entries(pd.Size / sizeof(UnwindEntry));
    if (!read(im.base + text.VirtualAddress, bytes.data(), bytes.size()) ||
        !read(im.base + pd.VirtualAddress, entries.data(), pd.Size)) {
        log("Native discovery: image copy failed; no candidates published");
        return false;
    }
    std::vector<native::FunctionRange> ranges;
    ranges.reserve(entries.size());
    for (auto e : entries)
        ranges.push_back({e.begin, e.end});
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
} // namespace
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
    if (spawn_busy.load())
        vehicle_status.store("stop with spawn pending; restart game to clear retained task");
    if (never_wanted.load())
        action_status.store("stop with wanted cap active; restart game to reset");
    writes.store(false);
    enabled.store(false);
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
} // namespace aurora

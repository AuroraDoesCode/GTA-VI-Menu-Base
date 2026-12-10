#include "games/gta_v_legacy/native_map.hpp"
#include "games/gta_v_legacy/natives.hpp"
#include "games/gta_v_legacy/table_probe.hpp"
#include "games/gta_v_legacy/backend.hpp"
#include "games/gta_v_legacy/retry.hpp"
#include <bit>
#include <bitset>
#include <chrono>
#include <cstdlib>
#include <iostream>
#include <thread>
#include <unordered_map>
#include <unordered_set>
using namespace aurora::legacy;
using aurora::native::Error;
void check(bool v, const char* msg) { if (!v) { std::cerr << "FAIL: " << msg << '\n'; std::exit(1); } }
constexpr size_t idx(NativeIndex i) { return static_cast<size_t>(i); }
// Mock "game": registration hash -> handler address, as the game's get_native_handler would answer.
std::unordered_map<uint64_t, uint64_t> registered;
std::unordered_set<uint64_t> installed;
uint64_t mock_lookup(uint64_t hash) noexcept { const auto it = registered.find(hash); return it == registered.end() ? 0 : it->second; }
void install(NativeIndex i, NativeFn fn) { const auto v = reinterpret_cast<uint64_t>(fn); installed.insert(v); registered[crossmap[idx(i)]] = v; }
template <class T> void put(ScriptCallContext* c, T v) { std::memcpy(c->result, &v, sizeof(v)); }
int calls = 0, vector_mode = 0;
uint64_t seen[8]{}; uint32_t seen_count = 0;
float as_f(uint64_t v) { return std::bit_cast<float>(static_cast<uint32_t>(v)); }
void record(ScriptCallContext* c) { seen_count = c->arg_count; for (uint32_t i = 0; i < c->arg_count && i < 8; ++i) seen[i] = c->args[i]; }
void h_player_id(ScriptCallContext* c) { ++calls; record(c); put<int32_t>(c, 7); }
void h_health(ScriptCallContext* c) { ++calls; record(c); }
void h_coords(ScriptCallContext* c) { ++calls; record(c); const float v[3]{1.5f, -2.5f, 3.5f}; auto* r = static_cast<uint64_t*>(c->result); for (int i = 0; i < 3; ++i) { r[i] = 0; std::memcpy(&r[i], &v[i], 4); } }
void h_set_coords(ScriptCallContext* c) { ++calls; record(c); }
void h_ground(ScriptCallContext* c) { ++calls; record(c); *reinterpret_cast<float*>(c->args[3]) = 12.5f; put<int32_t>(c, 1); }
void h_string(ScriptCallContext* c) { ++calls; record(c); put<int32_t>(c, c->args[0] ? 1 : 0); }
void h_phone(ScriptCallContext* c) {
    ++calls; record(c);
    if (vector_mode == 2) c->vector_targets[0] = reinterpret_cast<ScrVector*>(0x1000); // not a caller vector
    else if (vector_mode == 3) c->vector_targets[0] = nullptr;
    else c->vector_targets[0] = reinterpret_cast<ScrVector*>(c->args[0]);
    c->vector_sources[0][0] = 1; c->vector_sources[0][1] = 2; c->vector_sources[0][2] = 3;
    c->vector_count = vector_mode == 4 ? 9 : 1;
}
void h_nested(ScriptCallContext* c) { ++calls; (void)natives::PLAYER::PLAYER_ID(); put<int32_t>(c, static_cast<int32_t>(NativeInvoker::last_error())); }
void h_vector_leak(ScriptCallContext* c) { ++calls; c->vector_count = 1; }
bool failing(NativeFn, ScriptCallContext*) noexcept { return false; }
void reset_table() { registered.clear(); installed.clear(); NativeTable::resolve(&mock_lookup); calls = 0; vector_mode = 0; seen_count = 0; NativeInvoker::reset_fault(); }
template <class... A> void many(CallFrame& f, A... a) { (f.push(a), ...); }
int main() {
    // Generated data matches the YimMenu reference (src/natives.hpp indices, src/invoker/crossmap.hpp hashes).
    static_assert(native_total == 6593 && sizeof(ScriptCallContext) == 0x80);
    check(crossmap.size() == native_total && native_lookup.size() == native_total, "table sizes");
    check(idx(NativeIndex::WAIT) == 0 && crossmap[0] == 0x4EDE34FBADD967A6ULL && crossmap[1] == 0xE81651AD79516E48ULL, "reference first rows");
    check(idx(NativeIndex::PLAYER_ID) == 4613 && crossmap[4613] == 0x259BE71D8A81D4FAULL, "reference PLAYER_ID row");
    check(idx(NativeIndex::PLAYER_PED_ID) == 4614 && crossmap[4614] == 0x4A8C381C258A124DULL, "reference PLAYER_PED_ID row");
    check(idx(NativeIndex::GET_ENTITY_COORDS) == 754 && crossmap[754] == 0xD1A6A821F5AC81DBULL, "reference GET_ENTITY_COORDS row");
    std::unordered_set<uint64_t> registration(crossmap.begin(), crossmap.end());
    check(registration.size() == native_total, "registration hashes unique");
    std::bitset<native_total> indices;
    for (size_t i = 0; i < native_total; ++i) {
        const auto& row = native_lookup[i];
        if (i) check(native_lookup[i - 1].original < row.original, "lookup strictly ascending");
        check(row.index < native_total && !indices.test(row.index), "lookup indices form a permutation"); indices.set(row.index);
        check(lookup_position(row.original) == i && native_index(row.original) == row.index, "lookup round trip");
    }
    check(!native_index(0) && !native_index(~0ULL) && lookup_position(0) == native_total, "unknown originals rejected");
    const auto pid = native_index(0x4F8644AF03D0E0D6ULL); // PLAYER_ID, first-seen hash
    check(pid && *pid == idx(NativeIndex::PLAYER_ID), "original hash resolves to index");
    for (const auto& m : native_mappings) { const auto i = allowed_native(m.original); check(i && crossmap[*i] == m.registration, "allowlist maps to crossmap"); }
    check(!allowed_native(0x1234) && !allowed_native(native_lookup[100].original), "only allowlisted hashes are dispatchable");

    // Frame packing.
    { CallFrame f; many(f, true, -1, 1.25f, static_cast<const char*>("s"), nullptr, uint8_t{9});
      const auto* c = f.context(); check(c->arg_count == 6 && c->args[0] == 1 && c->args[1] == 0xFFFFFFFFULL && c->args[4] == 0 && c->args[5] == 9, "scalar slots");
      check(as_f(c->args[2]) == 1.25f && c->args[2] >> 32 == 0, "float slot zero extended"); check(f.valid(), "valid frame"); }
    { CallFrame f; for (int i = 0; i < 40; ++i) check(f.push(i), "fill 40 slots"); check(!f.push(1) && !f.valid(), "41st argument rejected"); }
    { CallFrame f; ScrVector v[5]; for (int i = 0; i < 4; ++i) check(f.push(&v[i]), "four vector arguments"); check(!f.push(&v[4]) && !f.valid(), "fifth vector refused"); }

    // Resolution: the table is filled through the game's lookup, one crossmap hash at a time.
    reset_table();
    check(NativeTable::resolve(&mock_lookup) == 0 && NativeTable::entry(idx(NativeIndex::PLAYER_ID)) == 0, "nothing registered resolves to nothing");
    check(NativeTable::resolve(nullptr) == 0, "null resolver resolves nothing");
    install(NativeIndex::PLAYER_ID, h_player_id); install(NativeIndex::SET_ENTITY_HEALTH, h_health); install(NativeIndex::GET_ENTITY_COORDS, h_coords);
    install(NativeIndex::SET_ENTITY_COORDS, h_set_coords); install(NativeIndex::GET_GROUND_Z_FOR_3D_COORD, h_ground); install(NativeIndex::IS_STRING_NULL, h_string);
    install(NativeIndex::GET_MOBILE_PHONE_POSITION, h_phone); install(NativeIndex::IS_PLAYER_PLAYING, h_nested); install(NativeIndex::PLAYER_PED_ID, h_vector_leak);
    check(NativeTable::resolve(&mock_lookup) == 9, "nine registered handlers resolved");
    check(NativeTable::entry(idx(NativeIndex::PLAYER_ID)) == reinterpret_cast<uint64_t>(&h_player_id) && NativeTable::entry(idx(NativeIndex::WAIT)) == 0, "entries hold handler addresses");
    const auto summary = NativeTable::classify([](uint64_t v) { return installed.contains(v); });
    check(summary.total == native_total && summary.usable == 9 && summary.rejected == native_total - 9 && NativeTable::usable_count() == 9, "classification totals");
    check(NativeTable::usable(idx(NativeIndex::PLAYER_ID)) && !NativeTable::usable(idx(NativeIndex::WAIT)) && !NativeTable::usable(native_total), "per-entry usability");

    // Typed dispatch through mock handlers.
    check(natives::PLAYER::PLAYER_ID() == 0 && calls == 0 && NativeInvoker::last_error() == Error::disabled, "refused outside a call window");
    {
        NativeInvoker::Scope window; check(window.active(), "window opens");
        { NativeInvoker::Scope again; check(!again.active(), "windows do not nest"); }
        check(natives::PLAYER::PLAYER_ID() == 7 && calls == 1 && seen_count == 0 && NativeInvoker::last_error() == Error::ok, "zero-argument native");
        natives::ENTITY::SET_ENTITY_HEALTH(10, 150, -1, 0x1234);
        check(seen_count == 4 && seen[0] == 10 && seen[1] == 150 && seen[2] == 0xFFFFFFFFULL && seen[3] == 0x1234, "integer arguments");
        const auto pos = natives::ENTITY::GET_ENTITY_COORDS(10, 1);
        check(pos.x == 1.5f && pos.y == -2.5f && pos.z == 3.5f && seen[1] == 1, "vector return from three result slots");
        natives::ENTITY::SET_ENTITY_COORDS(10, 1.f, 2.f, 3.f, 1, 0, 1, 0);
        check(seen_count == 8 && as_f(seen[1]) == 1.f && as_f(seen[3]) == 3.f && seen[3] >> 32 == 0 && seen[6] == 1, "float arguments");
        float z = 0; check(natives::MISC::GET_GROUND_Z_FOR_3D_COORD(1.f, 2.f, 3.f, &z, 0, 0) == 1 && z == 12.5f, "pointer output argument");
        check(natives::MISC::IS_STRING_NULL("text") == 1 && natives::MISC::IS_STRING_NULL(nullptr) == 0, "string and null pointers");
        // Vector write-back.
        natives::Vector3 phone{9, 9, 9};
        natives::MOBILE::GET_MOBILE_PHONE_POSITION(&phone);
        check(NativeInvoker::last_error() == Error::ok && phone.x == 1 && phone.y == 2 && phone.z == 3, "vector write-back");
        for (int mode : {2, 3, 4}) { vector_mode = mode; phone = {9, 9, 9}; natives::MOBILE::GET_MOBILE_PHONE_POSITION(&phone);
            check(phone.x == 9 && phone.y == 9 && phone.z == 9 && NativeInvoker::last_error() == Error::backend_fault && NativeInvoker::faulted(), "hostile vector target refused"); NativeInvoker::reset_fault(); }
        vector_mode = 0; (void)natives::PLAYER::PLAYER_PED_ID();
        check(NativeInvoker::last_error() == Error::backend_fault && NativeInvoker::faulted(), "unexpected vector reference faults a non-vector native"); NativeInvoker::reset_fault();
        // Reentrancy, unresolved handlers and cell-based calls.
        check(natives::PLAYER::IS_PLAYER_PLAYING(0) == static_cast<int>(Error::reentrant), "native invoked from a native is refused");
        const auto before = calls; natives::SYSTEM::WAIT(1); check(calls == before && NativeInvoker::last_error() == Error::unknown_hash, "unresolved handler not dispatched");
        uint64_t result[10]{}; const std::array<uint64_t, 1> arg{5};
        check(NativeInvoker::call_cells(idx(NativeIndex::PLAYER_ID), arg, result) == Error::ok && result[0] == 7 && seen_count == 1 && seen[0] == 5, "raw cells");
        check(NativeInvoker::call_cells(idx(NativeIndex::PLAYER_PED_ID), {}, result) == Error::backend_fault && NativeInvoker::faulted(), "raw path refuses vector references"); NativeInvoker::reset_fault();
        check(NativeInvoker::call_cells(native_total, {}, result) == Error::unknown_hash, "index bound");
        // A faulting handler is reported once and is sticky until reset.
        NativeInvoker::set_dispatch(failing);
        check(natives::PLAYER::PLAYER_ID() == 0 && NativeInvoker::last_error() == Error::backend_fault && NativeInvoker::faulted(), "dispatch fault");
        NativeInvoker::set_dispatch(nullptr); NativeInvoker::reset_fault();
        // Another thread may not use this window.
        Error other = Error::ok; int after = calls; std::thread t([&] { (void)natives::PLAYER::PLAYER_ID(); other = NativeInvoker::last_error(); }); t.join();
        check(other == Error::wrong_thread && calls == after, "thread gate");
    }
    check(natives::PLAYER::PLAYER_ID() == 0 && NativeInvoker::last_error() == Error::disabled, "window closes");
    { Error from = Error::ok; { NativeInvoker::Scope window; std::thread t([&] { NativeInvoker::Scope refused; from = refused.active() ? Error::ok : Error::disabled; }); t.join(); }
      check(from == Error::disabled, "second thread cannot open an active window"); }

    // Classification: shared handlers are counted, not rejected.
    reset_table(); auto* e = NativeTable::data(); e[0] = e[1] = e[2] = 0x10; e[3] = 0x20; e[4] = 0;
    for (size_t i = 5; i < native_total; ++i) e[i] = 0x10000;
    const auto s = NativeTable::classify([](uint64_t v) { return v != 0 && v < 0x1000; });
    check(s.usable == 4 && s.shared == 2 && s.rejected == native_total - 4 && NativeTable::usable(3) && !NativeTable::usable(4), "shared handler accounting");
    NativeTable::resolve(&mock_lookup); check(NativeTable::entry(idx(NativeIndex::PLAYER_ID)) == 0 && NativeTable::usable_count() == 0, "resolve clears stale entries and usability");

    // Probe acceptance rules (all-or-nothing allowlist, at most one shared handler).
    {
        auto valid = [](uint64_t v) { return v >= 0x1000 && v < 0x100000; };
        auto publish = [&](size_t skip, size_t share_a, size_t share_b, size_t share_c) {
            registered.clear();
            for (size_t i = 0; i < allowed_count; ++i) {
                if (i == skip) continue;
                uint64_t address = 0x2000 + i * 0x10;
                if (i == share_a || i == share_b || i == share_c) address = 0x9000;
                registered[native_mappings[i].registration] = address;
            }
        };
        const size_t none = ~size_t{0};
        ProbeReport r{};
        publish(none, none, none, none);
        check(probe_table(&mock_lookup, valid, r) == Probe::Ready && r.validation.unique == allowed_count && r.validation.invalid == 0, "complete allowlist is ready");
        publish(3, none, none, none);
        check(probe_table(&mock_lookup, valid, r) == Probe::Unresolved && r.validation.invalid == 1, "one missing allowlisted handler blocks readiness");
        publish(none, 1, 2, none);
        check(probe_table(&mock_lookup, valid, r) == Probe::Ready && r.validation.duplicate == 1, "one shared handler is tolerated");
        publish(none, 1, 2, 4);
        check(probe_table(&mock_lookup, valid, r) == Probe::Unresolved && r.validation.duplicate == 2, "more sharing than the reference tolerates is refused");
        registered.clear();
        check(probe_table(&mock_lookup, valid, r) == Probe::Unresolved && r.validation.invalid == allowed_count && r.table.usable == 0, "empty table is unresolved, not ready");
        publish(none, none, none, none);
        check(probe_table(&mock_lookup, [](uint64_t) { return false; }, r) == Probe::Unresolved && r.table.usable == 0, "non-executable handlers are refused");
        check(probe_table(&mock_lookup, valid, r) == Probe::Ready && r.table.usable == allowed_count, "probe is repeatable");
    }

    // Retry: bounded, and a fault is terminal.
    {
        Retry retry; const auto t0 = Retry::Clock::now();
        check(retry.due(t0) && retry.unresolved_table(t0) && !retry.due(t0) && retry.due(t0 + Retry::interval), "retry spacing");
        for (unsigned i = 1; i + 1 < Retry::max_table_attempts; ++i) check(retry.unresolved_table(t0), "attempts remain");
        check(!retry.unresolved_table(t0) && retry.terminal() && !retry.due(t0 + std::chrono::hours(1)), "attempt limit is terminal");
        Retry faulted; faulted.fault(); check(faulted.terminal() && !faulted.due(t0) && !faulted.unresolved_table(t0), "fault is terminal");
    }

    // Backend: fails closed, reports only table status, keeps the Preview identity.
    {
        Backend b; const auto id = b.identity();
        check(id.target == aurora::GameTarget::GtaVLegacy && id.backend == aurora::BackendKind::Preview, "legacy identity stays preview");
        b.publish("Legacy: native handler table validated; gameplay controls not implemented", 39);
        const auto snap = b.snapshot();
        check(snap.native_count == 39 && !snap.player_valid && !snap.calls_enabled && !snap.writes_enabled && !snap.spawn_available, "snapshot reports no gameplay");
        check(!b.request_mission_hash() && !b.request_player_action({aurora::ActionKind::Heal}) && !b.request_vehicle_action({aurora::VehicleKind::Spawn}) && !b.request_stat({aurora::StatOperation::Write}), "every request fails closed");
        check(!aurora::supports(&b, "player.write") && !aurora::supports(&b, "vehicle.spawn") && aurora::supports(&b, "g_natives"), "capability flags");
    }
    std::cout << "Legacy invoker tests passed: reference parity, lookup, frame packing, handler resolution, typed wrappers, vector write-back, call window, gates, fault handling, probe rules, retry, backend\n";
}

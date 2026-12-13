// Legacy gameplay backend: backend logic against a fake NativePort, the backend wired through the real
// Legacy NativeInvoker/NativeTable against mock game handlers, and the script-hook descriptor/context logic.
#include "games/gta_v_legacy/backend.hpp"
#include "games/gta_v_legacy/native_map.hpp"
#include "games/gta_v_legacy/script_hook.hpp"
#include <array>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <map>
#include <source_location>
#include <string>
#include <thread>
#include <unordered_map>
#include <utility>

using namespace aurora;
using namespace aurora::legacy;

namespace {
void check(bool ok, const std::source_location where = std::source_location::current()) {
    if (!ok) {
        std::cerr << "Legacy gameplay assertion failed at line " << where.line() << '\n';
        std::abort();
    }
}

// ---- A tiny fake game shared by both the NativePort fake and the mock native handlers ----
struct Game {
    bool online = false, unknown = false, switching = false, vehicle = true, driver = true, refuse = false;
    int ped = 10, hp = 150, wanted = 3, hour = 12, minute = 34, writes = 0;
    bool god = false, visible = true;
    float eng = 500, body = 600, dirt = 5, heading = 42;
    int set_health_args = 0;
};
const std::uint64_t all_hashes[] = {
    hash::network_game, hash::network_session, hash::network_in_session, hash::network_started, hash::switching,
    hash::player_id, hash::playing, hash::ped_id, hash::exists, hash::is_player, hash::dead, hash::health,
    hash::max_health, hash::coords, hash::heading, hash::model, hash::visible, hash::wanted, hash::invincible,
    hash::frame, hash::timer, hash::hour, hash::minute, hash::in_vehicle, hash::vehicle, hash::is_vehicle,
    hash::driver, hash::speed, hash::engine, hash::body, hash::dirt, hash::set_health, hash::set_visible,
    hash::set_invincible, hash::clear_wanted, hash::set_heading, hash::fix, hash::set_dirt, hash::set_clock};

// Core: runs one native against `g`. Returns false for a refused write; fills r[0..2] (cells) and checks arg count.
bool run_native(Game& g, std::uint64_t h, const std::uint64_t* a, std::size_t n, std::uint64_t* r) {
    const auto i = [&](int v) { r[0] = int_cell(v); };
    const auto f = [&](float v) { r[0] = float_cell(v); };
    if (h == hash::network_game || h == hash::network_session || h == hash::network_in_session || h == hash::network_started) {
        if (g.unknown) return false;
        i(g.online);
    } else if (h == hash::switching) i(g.switching);
    else if (h == hash::player_id) i(0);
    else if (h == hash::ped_id) i(g.ped);
    else if (h == hash::playing || h == hash::exists || h == hash::is_player || h == hash::is_vehicle) i(1);
    else if (h == hash::dead) i(0);
    else if (h == hash::health) i(g.hp);
    else if (h == hash::max_health) i(200);
    else if (h == hash::model) i(1234);
    else if (h == hash::wanted) i(g.wanted);
    else if (h == hash::frame || h == hash::timer) i(60);
    else if (h == hash::visible) i(g.visible);
    else if (h == hash::invincible) i(g.god);
    else if (h == hash::in_vehicle) i(g.vehicle);
    else if (h == hash::coords) { r[0] = float_cell(1); r[1] = float_cell(2); r[2] = float_cell(3); }
    else if (h == hash::heading) f(g.heading);
    else if (h == hash::hour) i(g.hour);
    else if (h == hash::minute) i(g.minute);
    else if (h == hash::vehicle) i(20);
    else if (h == hash::driver) i(g.driver ? g.ped : 11);
    else if (h == hash::speed) f(12);
    else if (h == hash::engine) f(g.eng);
    else if (h == hash::body) f(g.body);
    else if (h == hash::dirt) f(g.dirt);
    else {
        ++g.writes;
        if (g.refuse) return false;
        if (h == hash::set_health) { g.set_health_args = int(n); g.hp = as_int(a[1]); }
        else if (h == hash::set_invincible) g.god = a[1] != 0;
        else if (h == hash::set_visible) g.visible = a[1] != 0;
        else if (h == hash::clear_wanted) g.wanted = 0;
        else if (h == hash::set_heading) g.heading = as_float(a[1]);
        else if (h == hash::set_clock) { g.hour = as_int(a[0]); g.minute = as_int(a[1]); }
        else if (h == hash::fix) { g.eng = 1000; g.body = 1000; }
        else if (h == hash::set_dirt) g.dirt = as_float(a[1]);
        else std::abort();
        r[0] = 0;
    }
    return true;
}

struct FakePort final : NativePort {
    Game g;
    std::optional<Cells> invoke(std::uint64_t h, std::initializer_list<std::uint64_t> a, unsigned c) noexcept override {
        std::uint64_t r[3]{};
        if (h == hash::coords) check(c == 3);
        if (!run_native(g, h, a.begin(), a.size(), r)) return {};
        return Cells{r[0], r[1], r[2]};
    }
};

// ---- Real invoker path: mock handlers registered in the real NativeTable ----
Game* active_game = nullptr;
template <std::size_t I> void mock_handler(ScriptCallContext* ctx) {
    auto* result = static_cast<std::uint64_t*>(ctx->result);
    std::uint64_t r[3]{};
    if (!run_native(*active_game, native_mappings[I].original, ctx->args, ctx->arg_count, r)) {
        result[0] = 0xDEAD;  // a refused write still returns; the backend's readback must catch it
        return;
    }
    result[0] = r[0]; result[1] = r[1]; result[2] = r[2];
}
std::unordered_map<std::uint64_t, std::uint64_t> registered;
std::uint64_t mock_lookup(std::uint64_t registration) noexcept {
    const auto it = registered.find(registration);
    return it == registered.end() ? 0 : it->second;
}
template <std::size_t... I> void register_all(std::index_sequence<I...>) {
    ((registered[native_mappings[I].registration] = reinterpret_cast<std::uint64_t>(&mock_handler<I>)), ...);
}

struct InvokerPort final : NativePort {
    std::uint64_t registered_count() const noexcept override { return NativeTable::usable_count(); }
    std::optional<Cells> invoke(std::uint64_t h, std::initializer_list<std::uint64_t> a, unsigned) noexcept override {
        const auto index = native_index(h);
        if (!index) return {};
        std::uint64_t result[10]{};
        if (NativeInvoker::call_cells(*index, std::span<const std::uint64_t>(a.begin(), a.size()), result) != native::Error::ok)
            return {};
        return Cells{result[0], result[1], result[2]};
    }
};

// ---- Fake process memory for the script-context check ----
struct FakeMemory final : script_hook::Memory {
    std::map<std::uintptr_t, std::uint64_t> words;  // value stored little-endian at address, up to 8 bytes
    bool read(std::uintptr_t address, void* out, std::size_t size) const noexcept override {
        if (size > 8) return false;
        const auto it = words.find(address);
        if (it == words.end()) return false;
        std::memcpy(out, &it->second, size);
        return true;
    }
};

}  // namespace

int main() {
    // 1. Every native the backend calls resolves through the Legacy crossmap to the reference registration hash.
    check(std::size(all_hashes) == std::size(native_mappings));
    for (const auto h : all_hashes) {
        bool in_map = false;
        for (const auto& m : native_mappings) in_map |= m.original == h;
        check(in_map);
    }
    for (const auto& m : native_mappings) {
        const auto index = native_index(m.original);
        check(index.has_value() && crossmap[*index] == m.registration);
    }
    check(parse_mode("native-readonly") == Mode::ReadOnly && parse_mode("native-player") == Mode::Player &&
          parse_mode("native-vehicle") == Mode::Vehicle && parse_mode("off") == Mode::Off && parse_mode("") == Mode::Off &&
          parse_mode("native-everything") == Mode::Off);

    // 2. Backend against a fake port.
    {
        FakePort n;
        Backend b;
        check(b.identity().backend == BackendKind::Preview);
        check(!b.request_player_action({ActionKind::Heal}));
        b.tick(n);  // not attached: inert
        check(n.g.writes == 0 && !b.snapshot().player_valid && b.snapshot().ticks == 0);

        b.start(true, Mode::ReadOnly);
        check(b.identity().backend == BackendKind::Native);
        b.tick(n);
        const auto s = b.snapshot();
        check(s.player_valid && s.vehicle_valid && !s.writes_enabled && s.health == 150 && s.x == 1 && s.y == 2 && s.z == 3);
        check(s.clock_valid && s.clock_hour == 12 && s.clock_minute == 34);
        check(!b.request_player_action({ActionKind::Heal}) && !b.request_vehicle_action({VehicleKind::Repair}) && n.g.writes == 0);

        b.start(true, Mode::Vehicle);
        b.tick(n);
        check(b.snapshot().writes_enabled && b.snapshot().vehicle_controls);
        check(b.request_player_action({ActionKind::Heal})); b.tick(n); check(n.g.hp == 200 && b.snapshot().action_completed == 1);
        check(n.g.set_health_args == 4);
        check(b.request_player_action({ActionKind::HealthPercent, false, 50}));
        b.tick(n); check(n.g.hp == 101);  // clamped to the living range (>100)
        check(b.request_player_action({ActionKind::God, true})); b.tick(n); check(n.g.god);
        check(b.request_player_action({ActionKind::Visible, false})); b.tick(n); check(!n.g.visible);
        check(b.request_player_action({ActionKind::ClearWanted})); b.tick(n); check(n.g.wanted == 0);
        check(b.request_player_action({ActionKind::SetClock, false, 17, 22})); b.tick(n); check(n.g.hour == 17 && n.g.minute == 22);
        check(b.request_vehicle_action({VehicleKind::Repair})); b.tick(n); check(n.g.eng == 1000 && n.g.body == 1000);
        check(b.request_vehicle_action({VehicleKind::Wash})); b.tick(n); check(n.g.dirt == 0);
        check(b.request_vehicle_action({VehicleKind::Dirt, false, 7.5f})); b.tick(n); check(n.g.dirt == 7.5f);
        check(b.snapshot().action_failed == 0 && b.snapshot().vehicle_failed == 0);

        // Unsupported or malformed requests never reach a native.
        const int writes = n.g.writes;
        check(!b.request_vehicle_action({VehicleKind::Spawn}) && !b.request_weapon_grant_all() &&
              !b.request_player_action({ActionKind::SetClock, false, 24, 0}) &&
              !b.request_player_action({ActionKind::SetClock, false, 1.5f, 0}) &&
              !b.request_player_action({ActionKind::HealthPercent, false, 0}) &&
              !b.request_player_action({ActionKind::Heading, false, 400}) &&
              !b.request_vehicle_action({VehicleKind::Dirt, false, 16}) && !b.request_mission_hash() &&
              !b.request_stat({StatOperation::Write}));
        check(n.g.writes == writes);

        // Refused write: counted as a failure, no completion.
        n.g.refuse = true;
        check(b.request_player_action({ActionKind::ClearWanted})); n.g.wanted = 2; b.tick(n);
        check(b.snapshot().action_failed == 1);
        n.g.refuse = false;

        // Online or unknown session state blocks sampling and discards queued work before any write.
        b.start(true, Mode::Vehicle); b.tick(n);
        check(b.request_player_action({ActionKind::Heal}));
        const int before = n.g.writes;
        const auto failed_before = b.snapshot().action_failed;
        n.g.online = true; b.tick(n);
        check(!b.snapshot().player_valid && n.g.writes == before && b.snapshot().action_failed == failed_before + 1);
        check(std::string_view(b.snapshot().status) == "Online or session state unknown: gameplay blocked");
        n.g.online = false; n.g.unknown = true; b.tick(n);
        check(!b.snapshot().player_valid && n.g.writes == before);
        n.g.unknown = false;
        n.g.switching = true; b.tick(n); check(!b.snapshot().player_valid);
        n.g.switching = false; b.tick(n); check(b.snapshot().player_valid);

        // Identity change between request and tick expires the request.
        check(b.request_player_action({ActionKind::Heal}));
        n.g.ped = 99; b.tick(n);
        check(n.g.writes == before && b.snapshot().action_failed == failed_before + 2);
        n.g.ped = 10; b.tick(n);

        // A passenger gets no vehicle controls.
        n.g.driver = false; b.tick(n);
        check(b.snapshot().vehicle_valid && !b.snapshot().vehicle_controls && !b.request_vehicle_action({VehicleKind::Repair}));
        n.g.driver = true;

        // Waiting/stop semantics: waiting drops the sample, stop is terminal and publish cannot revive it.
        b.tick(n);
        b.waiting("Retry pending");
        check(std::string_view(b.snapshot().status) == "Retry pending" && !b.snapshot().player_valid);
        b.tick(n); check(b.snapshot().player_valid);
        b.stop("Native fault");
        b.start(true, Mode::Vehicle); b.publish("late", 1);
        b.tick(n);
        check(std::string_view(b.snapshot().status) == "Native fault" && !b.snapshot().player_valid);
        check(b.identity().backend == BackendKind::Preview && !b.request_player_action({ActionKind::Heal}));

        // Probe diagnostics never overwrite a live sample, but do show while no sample exists.
        Backend live; live.start(true, Mode::ReadOnly);
        live.publish("probe says hello", 77);
        check(std::string_view(live.snapshot().status) == "probe says hello" && live.snapshot().native_count == 77);
        live.tick(n);
        live.publish("probe says goodbye", 78);
        check(live.snapshot().player_valid && std::string_view(live.snapshot().status) == "Legacy: read-only player ready");
    }

    // 3. Backend -> real NativeInvoker -> mock game handlers (the connection the provider makes).
    {
        Game game;
        active_game = &game;
        register_all(std::make_index_sequence<std::size(native_mappings)>{});
        NativeTable::resolve(&mock_lookup);
        const auto summary = NativeTable::classify([](std::uint64_t v) { return v != 0; });
        check(summary.usable == std::size(native_mappings));

        InvokerPort port;
        Backend b;
        b.start(true, Mode::Vehicle);

        // No call window open: the invoker refuses everything, so nothing is sampled and nothing is written.
        b.tick(port);
        check(!b.snapshot().player_valid && game.writes == 0);

        {
            NativeInvoker::Scope window;
            check(window.active());
            b.tick(port);
            check(b.snapshot().player_valid && b.snapshot().native_count == std::size(native_mappings));
            check(b.request_player_action({ActionKind::Heal}));
            b.tick(port);
            check(game.hp == 200 && b.snapshot().action_completed == 1 && game.set_health_args == 4);
            check(b.request_vehicle_action({VehicleKind::Repair}));
            b.tick(port);
            check(b.snapshot().vehicle_completed == 1 && game.eng == 1000);

            // A handler that ignores a write is caught by readback.
            game.refuse = true;
            check(b.request_player_action({ActionKind::ClearWanted}));
            b.tick(port);
            check(b.snapshot().action_failed == 1 && b.snapshot().action_completed == 1);
            game.refuse = false;

            // Another thread cannot use the window.
            bool other_thread_ok = true;
            std::thread t([&] { Backend other; other.start(true, Mode::Vehicle); other.tick(port); other_thread_ok = other.snapshot().player_valid; });
            t.join();
            check(!other_thread_ok);
        }
        const int writes = game.writes;
        check(b.request_player_action({ActionKind::Heal}));  // sample is still fresh, but the window is closed
        b.tick(port);
        check(game.writes == writes && !b.snapshot().player_valid);
        check(!NativeInvoker::faulted());

        // An unusable handler for a required native fails closed.
        NativeTable::resolve(&mock_lookup);
        NativeTable::classify([](std::uint64_t v) { return v != 0 && v != reinterpret_cast<std::uint64_t>(&mock_handler<0>); });
        {
            NativeInvoker::Scope window;
            Backend c; c.start(true, Mode::Vehicle); c.tick(port);
            check(!c.snapshot().player_valid);
        }
        active_game = nullptr;
    }

    // 4. Built-in script hook layout (from YimMenu).
    {
        namespace sh = script_hook;
        const std::uint8_t sig[] = {0x45, 0x33, 0xF6, 0x8B, 0xE9, 0x85, 0xC9, 0xB8};
        check(std::memcmp(sh::signature.data(), sig, 8) == 0 && sh::run_script_threads_back == 0x1F);
        check(sh::tls_thread_offset == 0x2A48 && sh::tls_active_offset == 0x2A50 && sh::thread_handler_offset == 0x118);

        std::array<std::uint8_t, 0x100> image{};
        std::memcpy(image.data() + 0x60, sig, 8);
        const auto* b = image.data();
        const auto always = [](std::uintptr_t) { return true; };
        const auto base = reinterpret_cast<std::uintptr_t>(b);
        auto hit = sh::scan_unique(b, b + image.size(), always);
        check(hit && *hit == base + 0x60);
        check(!sh::scan_unique(b, b + image.size(), [](std::uintptr_t) { return false; }));
        // Candidate whose function start would precede the image is skipped.
        std::array<std::uint8_t, 0x40> early{};
        std::memcpy(early.data() + 4, sig, 8);
        check(!sh::scan_unique(early.data(), early.data() + early.size(), always));
        std::memcpy(image.data() + 0xC0, sig, 8);
        check(!sh::scan_unique(b, b + image.size(), always));  // ambiguous
        const auto second = base + 0xC0 - sh::run_script_threads_back;
        const auto only = sh::scan_unique(b, b + image.size(), [&](std::uintptr_t fn) { return fn == second; });
        check(only && *only == base + 0xC0);
        check(!sh::scan_unique(b, b + 4, always) && !sh::scan_unique(nullptr, nullptr, always));

        // resolve(): rip-relative array address and run_script_threads.
        FakeMemory mem;
        const std::uintptr_t match = 0x140001000, array = 0x140200000;
        const std::int32_t disp = std::int32_t(array + sh::array_back - match);
        mem.words[match - 4] = std::uint32_t(disp);
        const auto in_image = [](std::uintptr_t p) { return p >= 0x140000000 && p < 0x140400000; };
        const auto r = sh::resolve(mem, match, in_image);
        check(r && r->run_script_threads == match - 0x1F && r->thread_array == array);
        check(!sh::resolve(mem, match, [](std::uintptr_t) { return false; }));
        mem.words.clear();
        check(!sh::resolve(mem, match, in_image));  // unreadable displacement

        // Thread array scan: only main_persistent with an id and a handler.
        const auto hash = sh::joaat("main_persistent");
        check(hash != 0 && sh::joaat("") == 0 && sh::joaat("freemode") != hash);
        const std::uintptr_t data = 0x50000, t_free = 0x60000, t_main = 0x61000, t_dead = 0x62000;
        const auto fill = [&](FakeMemory& m) {
            m.words.clear();
            m.words[array] = data;
            m.words[array + 8] = 8;
            m.words[array + 10] = 3;
            m.words[data + 0] = t_free; m.words[data + 8] = t_dead; m.words[data + 16] = t_main;
            m.words[t_free + 0x08] = 5; m.words[t_free + 0x0C] = sh::joaat("freemode"); m.words[t_free + 0x118] = 1;
            m.words[t_dead + 0x08] = 0; m.words[t_dead + 0x0C] = hash; m.words[t_dead + 0x118] = 1;  // no id
            m.words[t_main + 0x08] = 9; m.words[t_main + 0x0C] = hash; m.words[t_main + 0x118] = 0x7777;
        };
        FakeMemory threads; fill(threads);
        auto found = sh::find_story_thread(threads, array);
        check(found && *found == t_main);
        auto mutate = [&](auto&& edit) { FakeMemory m; fill(m); edit(m); return sh::find_story_thread(m, array); };
        check(!mutate([&](FakeMemory& m) { m.words[t_main + 0x118] = 0; }));        // no script handler
        check(!mutate([&](FakeMemory& m) { m.words[t_main + 0x08] = 0; }));         // dead thread
        check(!mutate([&](FakeMemory& m) { m.words[t_main + 0x0C] = sh::joaat("freemode"); }));  // never freemode
        check(!mutate([&](FakeMemory& m) { m.words[array + 10] = 600; }));          // absurd count
        check(!mutate([&](FakeMemory& m) { m.words[array + 10] = 9; }));            // count > size
        check(!mutate([&](FakeMemory& m) { m.words[array] = 0; }));                 // null data
        check(!mutate([&](FakeMemory& m) { m.words.erase(array + 10); }));          // unreadable

        // Running as the script thread: swap, run, restore; refuse nesting and unreadable TLS.
        struct FakeTls final : sh::TlsAccess {
            FakeMemory* mem; std::uintptr_t base = 0x900000; bool fail_byte = false;
            std::uintptr_t block() const noexcept override { return base; }
            bool write_pointer(std::uintptr_t a, std::uintptr_t v) noexcept override { mem->words[a] = v; return true; }
            bool write_byte(std::uintptr_t a, std::uint8_t v) noexcept override { if (fail_byte && v == 1) return false; mem->words[a] = v; return true; }
        };
        FakeMemory tm; FakeTls tls; tls.mem = &tm;
        tm.words[tls.base + sh::tls_thread_offset] = 0; tm.words[tls.base + sh::tls_active_offset] = 0;
        std::uintptr_t seen_thread = 0, seen_active = 0; bool ran = false;
        check(sh::run_as_script(tm, tls, t_main, [&] { ran = true; seen_thread = tm.words[tls.base + sh::tls_thread_offset]; seen_active = tm.words[tls.base + sh::tls_active_offset]; }));
        check(ran && seen_thread == t_main && seen_active == 1);
        check(tm.words[tls.base + sh::tls_thread_offset] == 0 && tm.words[tls.base + sh::tls_active_offset] == 0);
        tm.words[tls.base + sh::tls_thread_offset] = 0xABC; tm.words[tls.base + sh::tls_active_offset] = 1;  // already in a script
        ran = false;
        check(!sh::run_as_script(tm, tls, t_main, [&] { ran = true; }) && !ran);
        tm.words[tls.base + sh::tls_thread_offset] = 0; tm.words[tls.base + sh::tls_active_offset] = 0;
        tls.fail_byte = true; ran = false;
        check(!sh::run_as_script(tm, tls, t_main, [&] { ran = true; }) && !ran && tm.words[tls.base + sh::tls_thread_offset] == 0);
        tls.fail_byte = false;
        tm.words.erase(tls.base + sh::tls_active_offset);
        check(!sh::run_as_script(tm, tls, t_main, [&] { ran = true; }) && !ran);
        check(!sh::run_as_script(tm, tls, 0, [&] { ran = true; }));
    }
    std::cout << "Legacy gameplay backend, invoker connection and script-hook layout tests passed\n";
}

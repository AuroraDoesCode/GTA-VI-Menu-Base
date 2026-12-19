



#include "core/startup_config.hpp"
#include "games/rdr2/backend.hpp"
#include "games/rdr2/entry.hpp"
#include "games/rdr2/live/driver.hpp"
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <map>
using namespace aurora;
using namespace aurora::rdr2;
using namespace aurora::rdr2::live;
using namespace aurora::rdr2::typed;
namespace {
void check(bool ok, const char* why) { if (!ok) { std::cerr << "FAIL: " << why << '\n'; std::exit(1); } }


bool registered = true, omit_required = false;
int network = 0;
template <class T> void ret(CallContext* c, T v) { std::memcpy(c->result, &v, sizeof(v)); }
int arg(CallContext* c, unsigned i) { return static_cast<int>(c->args[i]); }
void zero(CallContext* c) { ret(c, 0); }
void online(CallContext* c) { ret(c, network); }
void get_ped(CallContext* c) { ret(c, 10); }
void exists(CallContext* c) { ret(c, int(arg(c, 0) == 10)); }
void health(CallContext* c) { (void)c; ret(c, 55); }
void max_health(CallContext* c) { ret(c, 100); }
void coords(CallContext* c) { ret(c, ScrVector{1.f, 2.f, 3.f}); }
void heading(CallContext* c) { ret(c, 45.f); }
void no(CallContext* c) { ret(c, 0); }
void fix(CallContext*) {}
NativeHandler resolve(std::int64_t hash) {
    const auto h = static_cast<std::uint64_t>(hash);
    if (h == last_registered_probe) return registered ? &zero : nullptr;
    if (!registered) return nullptr;
    const auto i = native_index(h);
    if (!i) return nullptr;
    switch (static_cast<NativeIndex>(*i)) {
    case NativeIndex::NETWORK_IS_GAME_IN_PROGRESS: case NativeIndex::NETWORK_IS_SESSION_ACTIVE: case NativeIndex::NETWORK_IS_IN_SESSION: return &online;
    case NativeIndex::PLAYER_PED_ID: return &get_ped;
    case NativeIndex::DOES_ENTITY_EXIST: return &exists;
    case NativeIndex::GET_ENTITY_HEALTH: return &health;
    case NativeIndex::GET_ENTITY_MAX_HEALTH: return &max_health;
    case NativeIndex::GET_ENTITY_COORDS: return omit_required ? nullptr : &coords;
    case NativeIndex::GET_ENTITY_HEADING: return &heading;
    case NativeIndex::IS_PED_ON_MOUNT: return &no;
    default: return nullptr;
    }
}


constexpr std::uintptr_t base = 0x140000000ULL;
class FakeMemory final : public Memory {
  public:
    std::map<std::uintptr_t, std::vector<std::uint8_t>> cells;
    bool read(std::uintptr_t a, void* out, std::size_t n) const noexcept override {
        for (const auto& [s, v] : cells) if (a >= s && a + n <= s + v.size()) { std::memcpy(out, v.data() + (a - s), n); return true; }
        return false;
    }
    template <class T> void put(std::uintptr_t a, T v) { std::vector<std::uint8_t> b(sizeof(T)); std::memcpy(b.data(), &v, sizeof(T)); cells[a] = b; }
} mem;
Located loc{};
Session probe() noexcept { return story_signal(mem, loc); }
void set_threads(bool startup, bool main_thread) {
    const std::uintptr_t data = 0x7000, t0 = 0x8000, t1 = 0x8100;
    mem.put<std::uintptr_t>(loc.script_threads, data);
    mem.put<std::uint16_t>(loc.script_threads + array_size_offset, 2);
    mem.put<std::uintptr_t>(data, t0); mem.put<std::uintptr_t>(data + 8, t1);
    mem.put<std::uint32_t>(t0 + thread_id_offset, startup ? 1 : 0); mem.put<std::uint32_t>(t0 + thread_hash_offset, hash_startup);
    mem.put<std::uint32_t>(t1 + thread_id_offset, main_thread ? 2 : 0); mem.put<std::uint32_t>(t1 + thread_hash_offset, hash_main);
}

int scope_depth = 0, scope_runs = 0;
Driver::Clock::time_point now = Driver::Clock::now();
template <class D> void run_frames(D& d, int n, std::chrono::milliseconds step = std::chrono::milliseconds(16)) {
    for (int i = 0; i < n; ++i) {
        now += step;
        d.frame(now, [](std::uintptr_t thread, auto&& body) { check(thread != 0, "run_as given a thread"); ++scope_depth; ++scope_runs; body(); --scope_depth; return true; });
    }
}
}

int main() {

    const auto dir = std::filesystem::temp_directory_path() / "aurora_rdr2_native_player_test";
    std::filesystem::create_directories(dir);
    auto setting = [&](const char* text) { std::ofstream(dir / "game_mode.txt", std::ios::binary) << text; return startup_config::read(dir / "game_mode.txt", false); };
    check(startup_config::rdr2_native_opt_in(setting("native-player\n")), "native-player file opts in");
    check(startup_config::rdr2_native_opt_in(setting("\xEF\xBB\xBF" "native-player")), "BOM tolerated");
    check(!startup_config::rdr2_native_opt_in(setting("native-vehicle")), "native-vehicle does not opt in");
    check(!startup_config::rdr2_native_opt_in(setting("native-readonly")), "native-readonly does not opt in");
    check(!startup_config::rdr2_native_opt_in(setting("native-player extra")), "trailing token is invalid, safe fallback");
    check(!startup_config::rdr2_native_opt_in(setting("NATIVE-PLAYER")), "case-sensitive");
    std::filesystem::remove(dir / "game_mode.txt");
    const auto missing = startup_config::read(dir / "game_mode.txt", false);
    check(missing.source == startup_config::Source::Default && !startup_config::rdr2_native_opt_in(missing), "no file: default never opts in");
    std::filesystem::remove_all(dir);


    const Resolver early{&resolve, &fix};
    auto story_now = []() noexcept { return Session::Story; };
    initialise_rdr2_game_bridge("composition-ui-native", nullptr);
    check(bind_rdr2_native_provider(early, +story_now), "composition-ui-native accepts a provider (attach only works in composition mode)");
    stop_rdr2_game_bridge();
    initialise_rdr2_game_bridge("native-player", nullptr);
    check(!bind_rdr2_native_provider(early, +story_now), "the raw native-player string never reaches a provider");
    stop_rdr2_game_bridge();
    initialise_rdr2_game_bridge("composition-ui-native", nullptr);


    {
        constexpr std::uint32_t code_rva = 0x1000, data_rva = 0x3000, size = 0x5000;
        std::vector<std::uint8_t> img(size, 0x90);
        std::vector<Range> code{{code_rva, 0x1000}}, data{{data_rva, 0x1000}};
        auto put = [&](std::size_t at, std::string_view sig) { auto p = *parse_pattern(sig); for (std::size_t i = 0; i < p.bytes.size(); ++i) img[at + i] = p.bytes[i]; };
        auto rel = [&](std::size_t at, std::size_t disp, std::size_t end, std::uintptr_t target) {
            const auto d = static_cast<std::int32_t>(static_cast<std::int64_t>(target) - static_cast<std::int64_t>(base + at + end)); std::memcpy(&img[at + disp], &d, 4); };
        put(0x1100, sig_get_native_handler); rel(0x1100, 1, 5, base + 0x1800);
        put(0x1200, sig_fix_vectors);
        put(0x1300, sig_script_threads); rel(0x1300, 3, 7, base + 0x3100); rel(0x1300, 8, 12, base + 0x1900);
        put(0x1400, sig_current_thread); rel(0x1400, 3, 7, base + 0x3200);
        put(0x1500, sig_session_started); rel(0x1500, 3, 7, base + 0x3300);
        check(locate(Image{img, base, code, data}, loc) == Missing::None, "image located");
    }
    mem.put<std::uintptr_t>(loc.current_thread, 0x1234);
    const Resolver resolver{&resolve, &fix};


    registered = false; mem.put<std::uint8_t>(loc.session_started, 1); set_threads(true, false);
    Driver d(mem, loc, resolver, &probe, nullptr);
    run_frames(d, 20000);
    check(!d.bound() && !d.gave_up() && d.attempts() == 0, "waiting in menus never spends the attempt budget");
    registered = true;
    run_frames(d, 2000);
    check(!d.bound() && !d.gave_up() && d.attempts() == 0, "registered but session not started: still waiting");
    mem.put<std::uint8_t>(loc.session_started, 0); set_threads(true, false);
    run_frames(d, 2000);
    check(!d.bound() && d.attempts() == 0, "flag clear but no main thread: not Story, still waiting");
    set_threads(false, true);
    run_frames(d, 2000);
    check(!d.bound() && d.attempts() == 0, "no startup thread: nothing runs");


    set_threads(true, true);
    const auto runs_before = scope_runs;
    run_frames(d, 31);
    check(d.bound() && scope_runs > runs_before && scope_depth == 0, "binds inside the script scope, scope released");
    check(NativeTable::bound() && NativeTable::usable(static_cast<std::size_t>(NativeIndex::PLAYER_PED_ID)), "native table bound");
    run_frames(d, 20);
    auto v = rdr2_backend().view();
    check(v.attached && v.fresh && v.sample.session == Session::Story && v.sample.player && v.sample.player->id == 10 &&
          v.sample.player->vitals.health == 55 && v.sample.player->z == 3.f, "telemetry flows through the live chain");


    const auto before = scope_runs;
    run_frames(d, 50, std::chrono::milliseconds(1));
    check(scope_runs - before <= 1, "ticks are throttled to the 100 ms period");


    mem.put<std::uint8_t>(loc.session_started, 1);
    run_frames(d, 20);
    check(!rdr2_backend().view().sample.player, "session-started flag withdraws telemetry");
    mem.put<std::uint8_t>(loc.session_started, 0); network = 1;
    run_frames(d, 20);
    check(!rdr2_backend().view().sample.player, "network natives withdraw telemetry");
    network = 0; run_frames(d, 20);
    check(rdr2_backend().view().sample.player.has_value(), "telemetry resumes when back in a story session");


    stop_rdr2_game_bridge();
    check(!NativeTable::bound() && !rdr2_backend().view().attached, "stop unbinds");
    initialise_rdr2_game_bridge("composition-ui-native", nullptr);
    d.restart();
    run_frames(d, 31);
    check(d.bound() && NativeTable::bound(), "restart rebinds");
    stop_rdr2_game_bridge();
    initialise_rdr2_game_bridge("composition-ui-native", nullptr);
    d.restart(); omit_required = true;
    run_frames(d, 30 * (Driver::max_bind_attempts - 1));
    check(!d.gave_up() && d.attempts() == Driver::max_bind_attempts - 1, "refusal budget not exhausted early");
    run_frames(d, 30);
    check(d.gave_up() && !d.bound() && !NativeTable::bound(), "gives up after the budget, left fully off");
    stop_rdr2_game_bridge();
    std::cout << "RDR2 native-player load chain passed\n";
}




#include "games/rdr2/live/locate.hpp"
#include <cstdlib>
#include <iostream>
#include <map>
using namespace aurora::rdr2;
using namespace aurora::rdr2::live;
namespace {
void check(bool ok, const char* msg) { if (!ok) { std::cerr << "FAIL: " << msg << '\n'; std::exit(1); } }

constexpr std::uint32_t code_rva = 0x1000, code_size = 0x1000, data_rva = 0x3000, data_size = 0x1000, image_size = 0x5000;
constexpr std::uintptr_t base = 0x140000000ULL;

struct Img {
    std::vector<std::uint8_t> bytes = std::vector<std::uint8_t>(image_size, 0x90);
    std::vector<Range> code{{code_rva, code_size}}, data{{data_rva, data_size}};
    void put(std::size_t at, std::string_view sig) {
        const auto p = *parse_pattern(sig);
        for (std::size_t i = 0; i < p.bytes.size(); ++i) bytes[at + i] = p.bytes[i];
    }
    void rel(std::size_t at, std::uintptr_t target, std::size_t insn_end) {
        const auto d = static_cast<std::int32_t>(static_cast<std::int64_t>(target) - static_cast<std::int64_t>(base + at + insn_end));
        std::memcpy(&bytes[at + (insn_end == 5 ? 1 : insn_end == 12 ? 8 : 3)], &d, 4);
    }
    Image image() const { return {bytes, base, code, data}; }
};

Img good() {
    Img i;
    i.put(0x1100, sig_get_native_handler);  i.rel(0x1100, base + 0x1800, 5);
    i.put(0x1200, sig_fix_vectors);
    i.put(0x1300, sig_script_threads);      i.rel(0x1300, base + 0x3100, 7);
    { const auto d = static_cast<std::int32_t>(static_cast<std::int64_t>(base + 0x1900) - static_cast<std::int64_t>(base + 0x1300 + 12)); std::memcpy(&i.bytes[0x1300 + 8], &d, 4); }
    i.put(0x1400, sig_current_thread);      i.rel(0x1400, base + 0x3200, 7);
    i.put(0x1500, sig_session_started);     i.rel(0x1500, base + 0x3300, 7);
    return i;
}

class FakeMemory final : public Memory {
  public:
    std::map<std::uintptr_t, std::vector<std::uint8_t>> cells;
    bool read(std::uintptr_t a, void* out, std::size_t n) const noexcept override {
        for (const auto& [start, v] : cells) if (a >= start && a + n <= start + v.size()) { std::memcpy(out, v.data() + (a - start), n); return true; }
        return false;
    }
    template <class T> void put(std::uintptr_t a, T v) { std::vector<std::uint8_t> b(sizeof(T)); std::memcpy(b.data(), &v, sizeof(T)); cells[a] = b; }
};
}

int main() {

    static_assert(joaat("startup") == joaat("STARTUP") && joaat("") == 0 && joaat("a") == 0xCA2E9442u);


    check(parse_pattern("E8 ? ? ? ? 42")->bytes.size() == 6 && !parse_pattern("E8 ? ?")->exact[1], "wildcards parse");
    check(!parse_pattern("") && !parse_pattern("? 41") && !parse_pattern("E8 XZ") && !parse_pattern("E"), "bad patterns rejected");
    check(parse_pattern("e8 0A ??")->bytes[1] == 0x0A, "lower/upper hex, ?? wildcard");


    { std::vector<std::uint8_t> b(64, 0); const auto p = *parse_pattern("AA ? CC");
      check(scan_unique(b, p).kind == Scan::None, "absent");
      b[10] = 0xAA; b[12] = 0xCC; auto r = scan_unique(b, p); check(r.kind == Scan::Unique && r.offset == 10, "unique, wildcard ignored");
      b[40] = 0xAA; b[41] = 0x77; b[42] = 0xCC; check(scan_unique(b, p).kind == Scan::Ambiguous, "two matches fail closed");
      const auto tail = *parse_pattern("AA ? CC"); std::vector<std::uint8_t> e(3); e[0] = 0xAA; e[2] = 0xCC; check(scan_unique(e, tail).kind == Scan::Unique, "match at the very end");
      std::vector<std::uint8_t> shorter(2); check(scan_unique(shorter, tail).kind == Scan::None, "image shorter than pattern"); }


    { auto i = good(); Located l; check(locate(i.image(), l) == Missing::None, "locate succeeds");
      check(l.get_native_handler == base + 0x1800, "call rel32 resolved from +1");
      check(l.fix_vectors == base + 0x1200, "FixVectors is the match address");
      check(l.script_threads == base + 0x3100 && l.run_script_threads == base + 0x1900, "lea +3 and call +8 resolved independently");
      check(l.current_thread == base + 0x3200 && l.session_started == base + 0x3300, "global references resolved"); }


    { auto i = good(); i.rel(0x1100, base + 0x1010, 5); Located l; check(locate(i.image(), l) == Missing::None && l.get_native_handler == base + 0x1010, "backwards call"); }


    { auto i = good(); i.bytes[0x1100] = 0x90; Located l; check(locate(i.image(), l) == Missing::GetNativeHandler, "missing signature"); }
    { auto i = good(); i.put(0x1700, sig_fix_vectors); Located l; check(locate(i.image(), l) == Missing::FixVectors, "ambiguous signature"); }
    { auto i = good(); i.rel(0x1100, base + 0x3000, 5); Located l; check(locate(i.image(), l) == Missing::GetNativeHandler, "call target outside code"); }
    { auto i = good(); i.rel(0x1400, base + 0x1800, 7); Located l; check(locate(i.image(), l) == Missing::CurrentThread, "global outside data"); }
    { auto i = good(); i.rel(0x1300, base + 0x3FF8, 7); Located l; check(locate(i.image(), l) == Missing::ScriptThreads, "16-byte array straddling the end of the data range is rejected"); }
    { auto i = good(); i.put(0x3100, sig_fix_vectors); Located l; check(locate(i.image(), l) == Missing::None, "signatures inside data sections are ignored (code only)"); }
    { auto i = good(); i.code = {{0x4000, 0x2000}}; Located l; check(locate(i.image(), l) == Missing::GetNativeHandler, "range beyond the image never read"); }


    Located l{}; l.script_threads = base + 0x3100; l.current_thread = base + 0x3200; l.session_started = base + 0x3300;
    FakeMemory m;
    const std::uintptr_t array = l.script_threads, data = 0x7000, t0 = 0x8000, t1 = 0x8100, t2 = 0x8200;
    m.put<std::uintptr_t>(array, data); m.put<std::uint16_t>(array + array_size_offset, 4);
    m.put<std::uintptr_t>(data, t0); m.put<std::uintptr_t>(data + 8, 0); m.put<std::uintptr_t>(data + 16, t1); m.put<std::uintptr_t>(data + 24, t2);
    auto thread = [&](std::uintptr_t t, std::uint32_t id, std::uint32_t hash) { m.put<std::uint32_t>(t + thread_id_offset, id); m.put<std::uint32_t>(t + thread_hash_offset, hash); };
    thread(t0, 5, hash_startup); thread(t1, 0, hash_main); thread(t2, 9, hash_main);
    check(find_thread(m, l, hash_startup) == t0, "finds startup");
    check(find_thread(m, l, hash_main) == t2, "skips the dead (thread id 0) slot and the null slot");
    check(find_thread(m, l, joaat("nope")) == 0, "absent thread");
    m.put<std::uint16_t>(array + array_size_offset, 9999); check(find_thread(m, l, hash_startup) == 0, "oversized array rejected");
    m.put<std::uint16_t>(array + array_size_offset, 4);
    m.put<std::uintptr_t>(data + 24, 0xDEAD0000); check(find_thread(m, l, hash_main) == 0, "unreadable thread pointer is skipped, not trusted");
    m.put<std::uintptr_t>(data + 24, t2);
    m.put<std::uintptr_t>(array, 0); check(find_thread(m, l, hash_startup) == 0, "null data pointer");
    m.put<std::uintptr_t>(array, data);


    m.put<std::uint8_t>(l.session_started, 0); check(story_signal(m, l) == Session::Story, "flag clear + main running = Story");
    m.put<std::uint8_t>(l.session_started, 1); check(story_signal(m, l) == Session::Other, "session started = Other");
    m.put<std::uint8_t>(l.session_started, 7); check(story_signal(m, l) == Session::Unknown, "non-boolean flag = Unknown");
    m.cells.erase(l.session_started); check(story_signal(m, l) == Session::Unknown, "unreadable flag = Unknown");
    m.put<std::uint8_t>(l.session_started, 0); thread(t2, 9, joaat("something_else")); check(story_signal(m, l) == Session::Unknown, "no main thread = Unknown (never inferred from the flag alone)");

    std::cout << "RDR2 live locate/scan tests passed\n";
}

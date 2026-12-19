#pragma once







#include "games/rdr2/gameplay_adapter.hpp"
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

namespace aurora::rdr2::live {


inline constexpr std::string_view sig_get_native_handler = "E8 ? ? ? ? 42 8B 9C FE";
inline constexpr std::string_view sig_fix_vectors = "8B 41 18 4C 8B C1 85";
inline constexpr std::string_view sig_script_threads = "48 8D 0D ? ? ? ? E8 ? ? ? ? EB 0B 8B 0D";
inline constexpr std::string_view sig_current_thread = "48 89 2D ? ? ? ? 48 89 2D ? ? ? ? 48 8B 04 F9";
inline constexpr std::string_view sig_session_started = "40 38 35 ? ? ? ? 74 4D";


inline constexpr std::size_t array_size_offset = 0x08;
inline constexpr std::size_t thread_id_offset = 0x08;
inline constexpr std::size_t thread_hash_offset = 0x0C;
inline constexpr std::size_t tls_running_script_offset = 0x18F0;
inline constexpr std::size_t max_threads = 512;

constexpr std::uint32_t joaat(std::string_view s) noexcept {
    std::uint32_t h = 0;
    for (char c : s) {
        h += static_cast<std::uint32_t>(c >= 'A' && c <= 'Z' ? c | 0x20 : c);
        h += h << 10;
        h ^= h >> 6;
    }
    h += h << 3;
    h ^= h >> 11;
    h += h << 15;
    return h;
}
inline constexpr std::uint32_t hash_startup = joaat("startup");
inline constexpr std::uint32_t hash_main = joaat("main");


struct Pattern {
    std::vector<std::uint8_t> bytes;
    std::vector<bool> exact;
};
inline std::optional<Pattern> parse_pattern(std::string_view text) {
    Pattern p;
    std::size_t i = 0;
    auto hex = [](char c) -> int {
        if (c >= '0' && c <= '9') return c - '0';
        if (c >= 'A' && c <= 'F') return c - 'A' + 10;
        if (c >= 'a' && c <= 'f') return c - 'a' + 10;
        return -1;
    };
    while (i < text.size()) {
        if (text[i] == ' ') { ++i; continue; }
        std::size_t j = i;
        while (j < text.size() && text[j] != ' ') ++j;
        const auto tok = text.substr(i, j - i);
        if (tok == "?" || tok == "??") { p.bytes.push_back(0); p.exact.push_back(false); }
        else if (tok.size() == 2 && hex(tok[0]) >= 0 && hex(tok[1]) >= 0) {
            p.bytes.push_back(static_cast<std::uint8_t>(hex(tok[0]) * 16 + hex(tok[1])));
            p.exact.push_back(true);
        } else return std::nullopt;
        i = j;
    }
    if (p.bytes.empty() || !p.exact.front()) return std::nullopt;
    return p;
}

enum class Scan { None, Unique, Ambiguous };
struct ScanResult {
    Scan kind = Scan::None;
    std::size_t offset = 0;
};

inline ScanResult scan_unique(std::span<const std::uint8_t> image, const Pattern& p) noexcept {
    ScanResult r;
    if (p.bytes.empty() || image.size() < p.bytes.size()) return r;
    const auto last = image.size() - p.bytes.size();
    for (std::size_t at = 0; at <= last; ++at) {
        if (image[at] != p.bytes[0]) continue;
        bool same = true;
        for (std::size_t k = 1; k < p.bytes.size() && same; ++k) same = !p.exact[k] || image[at + k] == p.bytes[k];
        if (!same) continue;
        if (r.kind == Scan::Unique) { r.kind = Scan::Ambiguous; return r; }
        r.kind = Scan::Unique;
        r.offset = at;
    }
    return r;
}


struct Range {
    std::uint32_t rva = 0, size = 0;
    constexpr bool contains(std::uint64_t value, std::uint64_t base, std::size_t width = 1) const noexcept {
        return value >= base + rva && value + width <= base + rva + size && value + width > value;
    }
};


struct Image {
    std::span<const std::uint8_t> bytes;
    std::uintptr_t base = 0;
    std::span<const Range> code, data;
    bool in_code(std::uint64_t a) const noexcept { for (auto& r : code) if (r.contains(a, base)) return true; return false; }
    bool in_data(std::uint64_t a, std::size_t w) const noexcept { for (auto& r : data) if (r.contains(a, base, w)) return true; return false; }
};

struct Located {
    std::uintptr_t get_native_handler = 0, fix_vectors = 0;
    std::uintptr_t run_script_threads = 0;
    std::uintptr_t script_threads = 0;
    std::uintptr_t current_thread = 0;
    std::uintptr_t session_started = 0;
};
enum class Missing { None, GetNativeHandler, FixVectors, ScriptThreads, CurrentThread, SessionStarted };
inline const char* missing_name(Missing m) noexcept {
    switch (m) {
    case Missing::GetNativeHandler: return "GetNativeHandler (missing, ambiguous or outside code)";
    case Missing::FixVectors: return "FixVectors (missing, ambiguous or outside code)";
    case Missing::ScriptThreads: return "ScriptThreads/RunScriptThreads (missing, ambiguous or outside image)";
    case Missing::CurrentThread: return "CurrentScriptThread (missing, ambiguous or outside image)";
    case Missing::SessionStarted: return "IsSessionStarted (missing, ambiguous or outside image)";
    default: return "none";
    }
}

inline std::int32_t rel32(const Image& im, std::size_t at) noexcept {
    std::int32_t v{};
    std::memcpy(&v, im.bytes.data() + at, sizeof(v));
    return v;
}

inline Missing locate(const Image& im, Located& out) noexcept {


    auto find = [&](std::string_view sig) -> std::optional<std::size_t> {
        const auto p = parse_pattern(sig);
        if (!p) return std::nullopt;
        std::optional<std::size_t> hit;
        for (const auto& r : im.code) {
            if (static_cast<std::uint64_t>(r.rva) + r.size > im.bytes.size()) return std::nullopt;
            const auto s = scan_unique(im.bytes.subspan(r.rva, r.size), *p);
            if (s.kind == Scan::Ambiguous || (s.kind == Scan::Unique && hit)) return std::nullopt;
            if (s.kind == Scan::Unique) hit = r.rva + s.offset;
        }
        return hit;
    };
    auto target = [&](std::size_t at, std::size_t disp_at, std::size_t insn_end) {
        return static_cast<std::uint64_t>(im.base + at + insn_end + static_cast<std::int64_t>(rel32(im, at + disp_at)));
    };
    Located l{};
    if (const auto m = find(sig_get_native_handler); m && *m + 5 <= im.bytes.size()) {
        const auto t = target(*m, 1, 5);
        if (im.in_code(t)) l.get_native_handler = static_cast<std::uintptr_t>(t);
    }
    if (!l.get_native_handler) return Missing::GetNativeHandler;
    if (const auto m = find(sig_fix_vectors); m && im.in_code(im.base + *m)) l.fix_vectors = im.base + *m;
    if (!l.fix_vectors) return Missing::FixVectors;
    if (const auto m = find(sig_script_threads); m && *m + 12 <= im.bytes.size()) {
        const auto arr = target(*m, 3, 7), fn = target(*m, 8, 12);
        if (im.in_data(arr, 16) && im.in_code(fn)) { l.script_threads = static_cast<std::uintptr_t>(arr); l.run_script_threads = static_cast<std::uintptr_t>(fn); }
    }
    if (!l.script_threads) return Missing::ScriptThreads;
    if (const auto m = find(sig_current_thread); m && *m + 7 <= im.bytes.size()) {
        const auto t = target(*m, 3, 7);
        if (im.in_data(t, 8)) l.current_thread = static_cast<std::uintptr_t>(t);
    }
    if (!l.current_thread) return Missing::CurrentThread;
    if (const auto m = find(sig_session_started); m && *m + 7 <= im.bytes.size()) {
        const auto t = target(*m, 3, 7);
        if (im.in_data(t, 1)) l.session_started = static_cast<std::uintptr_t>(t);
    }
    if (!l.session_started) return Missing::SessionStarted;
    out = l;
    return Missing::None;
}


class Memory {
  public:
    virtual ~Memory() = default;
    virtual bool read(std::uintptr_t address, void* out, std::size_t size) const noexcept = 0;
    template <class T> bool get(std::uintptr_t address, T& out) const noexcept { return address && read(address, &out, sizeof(T)); }
};



inline std::uintptr_t find_thread(const Memory& mem, const Located& l, std::uint32_t hash) noexcept {
    std::uintptr_t data = 0;
    std::uint16_t size = 0;
    if (!mem.get(l.script_threads, data) || !data || !mem.get(l.script_threads + array_size_offset, size) || size > max_threads) return 0;
    for (std::uint16_t i = 0; i < size; ++i) {
        std::uintptr_t t = 0;
        std::uint32_t id = 0, h = 0;
        if (!mem.get(data + i * sizeof(std::uintptr_t), t) || !t) continue;
        if (!mem.get(t + thread_id_offset, id) || !id || !mem.get(t + thread_hash_offset, h)) continue;
        if (h == hash) return t;
    }
    return 0;
}




inline Session story_signal(const Memory& mem, const Located& l) noexcept {
    std::uint8_t started = 0;
    const auto flag = mem.get(l.session_started, started) ? std::optional<std::uint8_t>{started} : std::nullopt;
    return GameChecks::rdr2_host_session(flag, [&] { return find_thread(mem, l, hash_main) != 0; });
}
}

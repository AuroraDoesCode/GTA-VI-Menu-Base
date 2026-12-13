#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>

// Legacy script-context support, taken from YimMenu (legacy, GPL-2.0; see THIRD_PARTY.md):
//   src/pointers.cpp                 "ST" signature -> run_script_threads and the script-thread array
//   src/hooks/script/run_script_threads.cpp   per-frame hook on the main game thread
//   src/gta_util.hpp execute_as_script        temporarily make a GtaThread the TLS script thread
//   GTAV-Classes a8c08f1 (rage::tlsContext, scrThread, scrThreadContext, atArray) for the layouts
//
// Aurora differences: only the story script `main_persistent` is ever adopted (never `freemode`), and every
// pointer/layout read below is bounds- and sanity-checked; any failure means "no context" and no native runs.
// Layouts and the signature are for the build YimMenu targeted. A different build can fail the unique-match or
// unwind checks (fail closed) but cannot be proven compatible here: verify with native-readonly first.
namespace aurora::legacy::script_hook {

// "45 33 F6 8B E9 85 C9 B8" — must match exactly one location.
inline constexpr std::array<std::uint8_t, 8> signature{0x45, 0x33, 0xF6, 0x8B, 0xE9, 0x85, 0xC9, 0xB8};
inline constexpr std::size_t run_script_threads_back = 0x1F;  // match - 0x1F = run_script_threads(uint32_t)
inline constexpr std::size_t array_disp_back = 4;             // rel32 sits 4 bytes before the match
inline constexpr std::size_t array_back = 8;                  // atArray<GtaThread*> = rip target - 8

// rage::tlsContext (packed): active thread pointer and flag, in TLS slot 0's block.
inline constexpr std::uint32_t tls_thread_offset = 0x2A48;
inline constexpr std::uint32_t tls_active_offset = 0x2A50;
// rage::scrThread / scrThreadContext.
inline constexpr std::uint32_t thread_id_offset = 0x08;       // context.m_thread_id
inline constexpr std::uint32_t thread_hash_offset = 0x0C;     // context.m_script_hash
inline constexpr std::uint32_t thread_handler_offset = 0x118; // m_handler
inline constexpr std::size_t max_threads = 512;

constexpr std::uint32_t joaat(std::string_view s) noexcept {
    std::uint32_t h = 0;
    for (const char c : s) {
        h += static_cast<unsigned char>(c);
        h += h << 10;
        h ^= h >> 6;
    }
    h += h << 3;
    h ^= h >> 11;
    h += h << 15;
    return h;
}

class Memory {
  public:
    virtual ~Memory() = default;
    virtual bool read(std::uintptr_t address, void* out, std::size_t size) const noexcept = 0;
    template <class T> bool get(std::uintptr_t address, T& out) const noexcept {
        return address && read(address, &out, sizeof(T));
    }
};

// Scans [begin, end) for the signature. `accept(function_start)` lets the caller require an executable,
// unwind-registered function start. Exactly one accepted candidate is returned (the match address); zero or
// several fail closed.
template <class Accept>
std::optional<std::uintptr_t> scan_unique(const std::uint8_t* begin, const std::uint8_t* end, Accept accept) noexcept {
    if (!begin || end < begin || static_cast<std::size_t>(end - begin) < signature.size()) return {};
    std::optional<std::uintptr_t> match;
    for (auto p = begin; p + signature.size() <= end; ++p) {
        if (*p != signature[0]) continue;
        bool same = true;
        for (std::size_t i = 1; i < signature.size() && same; ++i) same = p[i] == signature[i];
        if (!same) continue;
        const auto at = reinterpret_cast<std::uintptr_t>(p);
        if (at < reinterpret_cast<std::uintptr_t>(begin) + run_script_threads_back + array_disp_back) continue;
        if (!accept(at - run_script_threads_back)) continue;
        if (match) return {};
        match = at;
    }
    return match;
}

struct Resolved {
    std::uintptr_t run_script_threads = 0;  // function to hook
    std::uintptr_t thread_array = 0;        // address of rage::atArray<GtaThread*>
};

// Derives both addresses from the signature match. `in_image` must accept only addresses inside the game image.
template <class InImage>
std::optional<Resolved> resolve(const Memory& mem, std::uintptr_t match, InImage in_image) noexcept {
    std::int32_t disp = 0;
    if (!mem.get(match - array_disp_back, disp)) return {};
    const auto target = match - array_disp_back + 4 + static_cast<std::intptr_t>(disp);
    if (target < array_back) return {};
    Resolved r{match - run_script_threads_back, target - array_back};
    if (!in_image(r.thread_array) || !in_image(r.thread_array + 16)) return {};
    return r;
}

// Finds the story script's live thread in the game's thread array (rage::atArray: data @0, size u16 @8, count
// u16 @10). Only `main_persistent` qualifies; it must have a thread id and a script handler.
inline std::optional<std::uintptr_t> find_story_thread(const Memory& mem, std::uintptr_t array) noexcept {
    static constexpr std::uint32_t main_persistent = joaat("main_persistent");
    std::uintptr_t data = 0;
    std::uint16_t size = 0, count = 0;
    if (!mem.get(array, data) || !data || !mem.get(array + 8, size) || !mem.get(array + 10, count)) return {};
    if (!count || count > size || count > max_threads) return {};
    for (std::uint16_t i = 0; i < count; ++i) {
        std::uintptr_t thread = 0, handler = 0;
        std::uint32_t id = 0, hash = 0;
        if (!mem.get(data + i * sizeof(std::uintptr_t), thread) || !thread) continue;
        if (!mem.get(thread + thread_id_offset, id) || !id) continue;
        if (!mem.get(thread + thread_hash_offset, hash) || hash != main_persistent) continue;
        if (!mem.get(thread + thread_handler_offset, handler) || !handler) continue;
        return thread;
    }
    return {};
}

// What the provider needs to run natives "as" a script thread: the TLS block (slot 0 of the TLS array), whose
// thread pointer and active flag are swapped for the duration of one callback and then restored.
struct TlsAccess {
    virtual ~TlsAccess() = default;
    virtual std::uintptr_t block() const noexcept = 0;
    virtual bool write_pointer(std::uintptr_t address, std::uintptr_t value) noexcept = 0;
    virtual bool write_byte(std::uintptr_t address, std::uint8_t value) noexcept = 0;
};

// Runs `body` with `thread` as the TLS script thread, then restores the previous values. Returns false (and runs
// nothing) if the TLS block is unreadable, or if a script thread is already active (we never nest).
template <class Body>
bool run_as_script(const Memory& mem, TlsAccess& tls, std::uintptr_t thread, Body&& body) noexcept {
    const auto block = tls.block();
    std::uintptr_t previous = 0;
    std::uint8_t active = 0;
    if (!block || !thread || !mem.get(block + tls_thread_offset, previous) || !mem.get(block + tls_active_offset, active))
        return false;
    if (active > 1 || (active == 1 && previous != 0)) return false;
    if (!tls.write_pointer(block + tls_thread_offset, thread)) return false;
    if (!tls.write_byte(block + tls_active_offset, 1)) {
        tls.write_pointer(block + tls_thread_offset, previous);
        return false;
    }
    body();
    tls.write_pointer(block + tls_thread_offset, previous);
    tls.write_byte(block + tls_active_offset, previous != 0 ? 1 : 0);
    return true;
}
}

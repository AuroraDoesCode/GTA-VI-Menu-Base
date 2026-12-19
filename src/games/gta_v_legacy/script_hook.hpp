#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>











namespace aurora::legacy::script_hook {


inline constexpr std::array<std::uint8_t, 8> signature{0x45, 0x33, 0xF6, 0x8B, 0xE9, 0x85, 0xC9, 0xB8};
inline constexpr std::size_t run_script_threads_back = 0x1F;
inline constexpr std::size_t array_disp_back = 4;
inline constexpr std::size_t array_back = 8;


inline constexpr std::uint32_t tls_thread_offset = 0x2A48;
inline constexpr std::uint32_t tls_active_offset = 0x2A50;

inline constexpr std::uint32_t thread_id_offset = 0x08;
inline constexpr std::uint32_t thread_hash_offset = 0x0C;
inline constexpr std::uint32_t thread_handler_offset = 0x118;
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
    std::uintptr_t run_script_threads = 0;
    std::uintptr_t thread_array = 0;
};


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



struct TlsAccess {
    virtual ~TlsAccess() = default;
    virtual std::uintptr_t block() const noexcept = 0;
    virtual bool write_pointer(std::uintptr_t address, std::uintptr_t value) noexcept = 0;
    virtual bool write_byte(std::uintptr_t address, std::uint8_t value) noexcept = 0;
};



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

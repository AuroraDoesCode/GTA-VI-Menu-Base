#pragma once
#include "read_only.hpp"
#include "../stats_api.hpp"
#include <algorithm>
#include <charconv>
#include <string_view>
namespace aurora::native {
inline constexpr std::array stat_anchors{Anchor{"STAT_ID_IS_VALID", 0xE368BC003B701E68ULL, 0x04463F40},
                                         Anchor{"STAT_ID_GET_INT", 0x37FD10C1898043D5ULL, 0x04463DE0},
                                         Anchor{"STAT_ID_GET_FLOAT", 0x63953AB228519363ULL, 0x04463D80},
                                         Anchor{"STAT_ID_GET_BOOL", 0x518C0B70EE4A192DULL, 0x04463CC0},
                                         Anchor{"STAT_ID_SET_INT", 0x6A19A1115B220A20ULL, 0x044640B0},
                                         Anchor{"STAT_ID_SET_FLOAT", 0xEF3A1097B7E42095ULL, 0x04464000},
                                         Anchor{"STAT_ID_SET_BOOL", 0xCD98285EC4AEF8CAULL, 0x04463FA0}};
static_assert(sizeof(StatId) == 12);
inline bool stat_type_valid(StatType t) noexcept {
    return t == StatType::Integer || t == StatType::Float || t == StatType::Boolean;
}
inline bool stat_value_valid(StatType t, StatValue v) noexcept {
    return stat_type_valid(t) && (t != StatType::Float || std::isfinite(v.decimal));
}
inline bool stat_equal(StatType t, StatValue a, StatValue b) noexcept {
    switch (t) {
    case StatType::Integer:
        return a.integer == b.integer;
    case StatType::Float:
        return a.decimal == b.decimal;
    case StatType::Boolean:
        return a.boolean == b.boolean;
    }
    return false;
}
inline bool stat_hash(std::string_view s, std::uint32_t& v) noexcept {
    if (s.starts_with("0x") || s.starts_with("0X"))
        s.remove_prefix(2);
    if (s.empty() || s.size() > 8)
        return false;
    std::uint32_t n{};
    auto r = std::from_chars(s.data(), s.data() + s.size(), n, 16);
    if (r.ec != std::errc{} || r.ptr != s.data() + s.size())
        return false;
    v = n;
    return true;
}
inline bool stat_member(const StatsSnapshot& s, StatId id) noexcept {
    for (unsigned i = 0; i < std::min<unsigned>(s.count, s.matches.size()); ++i)
        if (s.matches[i] == id)
            return true;
    return false;
}
// CStatId layout from Menyoo; native pointer ABI is experimental.
struct alignas(16) StatArg {
    StatId id;
    std::uint32_t pad = 0;
};
inline bool read_stat(Invoker& inv, StatId id, StatType type, StatValue& result) noexcept {
    if (!id.base || !stat_type_valid(type))
        return false;
    StatArg arg{id};
    auto ptr = reinterpret_cast<std::uintptr_t>(&arg);
    auto valid = inv.invoke<bool>(stat_anchors[0].hash, ptr);
    if (!valid || !valid.value)
        return false;
    alignas(16) std::array<std::uint64_t, 4> out{};
    auto r = inv.invoke<bool>(stat_anchors[1 + static_cast<int>(type)].hash, ptr,
                              reinterpret_cast<std::uintptr_t>(out.data()));
    if (!r || !r.value)
        return false;
    StatValue v{};
    switch (type) {
    case StatType::Integer:
        std::memcpy(&v.integer, out.data(), 4);
        break;
    case StatType::Float:
        std::memcpy(&v.decimal, out.data(), 4);
        break;
    case StatType::Boolean:
        if (out[0] > 1)
            return false;
        v.boolean = out[0] != 0;
        break;
    }
    if (!stat_value_valid(type, v))
        return false;
    result = v;
    return true;
}
inline bool write_stat(Invoker& inv, StatId id, StatType t, StatValue expected, StatValue requested,
                       StatValue& actual) noexcept {
    if (!stat_value_valid(t, requested) || !read_stat(inv, id, t, actual) || !stat_equal(t, actual, expected))
        return false;
    StatArg arg{id};
    auto ptr = reinterpret_cast<std::uintptr_t>(&arg);
    Result<bool> r{};
    switch (t) {
    case StatType::Integer:
        r = inv.invoke<bool>(stat_anchors[4].hash, ptr, requested.integer, true);
        break;
    case StatType::Float:
        r = inv.invoke<bool>(stat_anchors[5].hash, ptr, requested.decimal, true);
        break;
    case StatType::Boolean:
        r = inv.invoke<bool>(stat_anchors[6].hash, ptr, requested.boolean, true);
        break;
    }
    return r && r.value && read_stat(inv, id, t, actual) && stat_equal(t, actual, requested);
}
} // namespace aurora::native

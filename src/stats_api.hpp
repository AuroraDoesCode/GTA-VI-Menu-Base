#pragma once
#include <array>
#include <cstdint>
namespace aurora {
struct StatId {
    std::uint32_t base = 0, perm = 0, prefix = 0;
    bool operator==(const StatId&) const = default;
};
enum class StatType : int { Integer, Float, Boolean };
enum class StatOperation { Find, Read, Write };
struct StatValue {
    std::int32_t integer = 0;
    float decimal = 0;
    bool boolean = false;
};
struct StatRequest {
    StatOperation op{};
    StatId id{};
    StatType type{};
    StatValue value{};
    std::uint64_t token = 0;
};
struct StatsSnapshot {
    bool available = false, busy = false, valid = false, partial = false;
    std::uint32_t base = 0;
    std::array<std::uint32_t, 5> prefixes{};
    std::array<StatId, 64> matches{};
    unsigned count = 0;
    StatId id{};
    StatType type{};
    StatValue value{};
    std::uint64_t token = 0;
    const char* status = "Stats backend unavailable";
};
} // namespace aurora

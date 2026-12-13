#pragma once
#include <algorithm>
#include <charconv>
#include <cstdint>
#include <cmath>
#include <iterator>
#include <span>
#include <string_view>
#include <vector>
#include "ui/quick_navigation.hpp"
namespace aurora::vi::reference {
struct ReferenceLabel { std::string_view name, category, detail; };
#include "reference_labels.inc"
struct MapPosition { float x, y; };
#include "location_positions.inc"
inline std::uint32_t scenario_hash(ReferenceLabel row) noexcept {
    auto value = row.name;
    std::size_t marker = value.rfind("scenario ");
    if (marker == std::string_view::npos || marker + 17 > value.size()) return 0;
    value.remove_prefix(marker + 9);
    value = value.substr(0, 8);
    std::uint32_t hash = 0;
    const auto parsed = std::from_chars(value.data(), value.data() + value.size(), hash, 16);
    return parsed.ec == std::errc{} && parsed.ptr == value.data() + value.size() ? hash : 0;
}
inline bool coordinates_confirmed(const float (&xyz)[3], bool confirmed) noexcept {
    return confirmed && std::isfinite(xyz[0]) && std::isfinite(xyz[1]) && std::isfinite(xyz[2]);
}
inline std::span<const ReferenceLabel> catalogue(int page, int tab = 0) noexcept {
    switch (page) {
    case 8: return locations;
    case 9: return wardrobe;
    case 10: return tab == 1 ? std::span<const ReferenceLabel>(animations) : std::span<const ReferenceLabel>(characters);
    default: return {};
    }
}
inline std::vector<std::string_view> categories(std::span<const ReferenceLabel> rows) {
    std::vector<std::string_view> result;
    for (auto row : rows) if (std::find(result.begin(), result.end(), row.category) == result.end()) result.push_back(row.category);
    std::sort(result.begin(), result.end());
    return result;
}
inline bool matches(ReferenceLabel row, std::string_view query, std::string_view category) noexcept {
    if (!category.empty() && row.category != category) return false;
    while (!query.empty()) {
        while (!query.empty() && ui::space(query.front())) query.remove_prefix(1);
        std::size_t n = 0;
        while (n < query.size() && !ui::space(query[n])) ++n;
        const auto term = query.substr(0,n);
        if (!term.empty() && !ui::contains(row.name,term) && !ui::contains(row.category,term) && !ui::contains(row.detail,term)) return false;
        query.remove_prefix(n);
    }
    return true;
}
inline std::vector<std::size_t> filter(std::span<const ReferenceLabel> rows, std::string_view query, std::string_view category, bool playable_only = false) {
    std::vector<std::size_t> result;
    for (std::size_t i=0; i<rows.size(); ++i) if (matches(rows[i],query,category) && (!playable_only || scenario_hash(rows[i]))) result.push_back(i);
    return result;
}
}

#pragma once
#include <array>
#include <cstddef>
#include <string>
#include <string_view>
#include <vector>
#include <algorithm>

namespace aurora::vi::weapons {
// Display-only planner. Does not contain game IDs, callbacks or inventory access.
inline constexpr std::array<std::string_view, 6> classes{
    "Pistols & Sidearms", "SMGs", "Rifles & Snipers", "Shotguns",
    "Heavy & Throwables", "Melee"};
inline constexpr std::size_t default_limit = 12;
struct Entry {
    std::string name;
    std::size_t category;
};
// Parse user-entered display names, one per line. No game identifiers or API access.
inline std::vector<Entry> parse_display_names(std::string_view lines, std::size_t category) {
    std::vector<Entry> result;
    if (category >= classes.size()) return result;
    while (!lines.empty()) {
        const auto end = lines.find('\n');
        auto name = lines.substr(0, end);
        const auto first = name.find_first_not_of(" \t\r");
        if (first != std::string_view::npos) {
            const auto last = name.find_last_not_of(" \t\r");
            result.push_back({std::string(name.substr(first, last - first + 1)), category});
        }
        if (end == std::string_view::npos) break;
        lines.remove_prefix(end + 1);
    }
    return result;
}
inline std::vector<Entry> balanced_preview(const std::vector<Entry>& catalogue,
                                          std::size_t limit = default_limit) {
    std::vector<Entry> out;
    limit = std::min(limit, catalogue.size());
    out.reserve(limit);
    // Stable, round-robin allocation across the six display classes.
    // Duplicate display labels and invalid categories are not selected.
    while (out.size() < limit) {
        const auto before = out.size();
        for (std::size_t category = 0; category < classes.size() && out.size() < limit; ++category) {
            auto entry = std::find_if(catalogue.begin(), catalogue.end(), [&](const Entry& e) {
                return e.category == category && !e.name.empty() &&
                       std::none_of(out.begin(), out.end(), [&](const Entry& selected) {
                           return e.name == selected.name;
                       });
            });
            if (entry != catalogue.end()) out.push_back(*entry);
        }
        if (before == out.size()) break;
    }
    return out;
}
}

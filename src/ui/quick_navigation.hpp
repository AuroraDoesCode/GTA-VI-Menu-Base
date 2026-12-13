#pragma once
#include <array>
#include <string_view>

namespace aurora::ui {
// Navigation only: destinations change presentation state, never game state.
struct Destination {
    std::string_view label;
    std::string_view keywords;
    int page;
    int group = -1;
    int tab = -1;
    bool vi_only = false;
    bool scripts_only = false;
};
inline constexpr std::array destinations{
    Destination{"Overview", "home dashboard session", 0},
    Destination{"Player", "character health", 1},
    Destination{"Vehicles", "car garage", 2},
    Destination{"World", "time clock weather rain", 3},
    Destination{"Lua & scripts", "extensions modules", 4},
    Destination{"Settings", "preferences theme hud", 5},
    Destination{"Stats", "statistics", 6},
    Destination{"Diagnostics", "status log information", 7},
    Destination{"Player / Status", "character overview", 1, 0, 0, true},
    Destination{"Player / Protection", "health visibility", 1, 0, 1, true},
    Destination{"Player / Teleport", "locations bookmarks", 1, 0, 2, true},
    Destination{"Player / Abilities", "movement", 1, 0, 3, true},
    Destination{"Player / Weapons", "armory ammunition loadout", 1, 1, -1, true},
    Destination{"Vehicles / Spawner", "catalogue catalog favourites recent", 2, 0, -1, true},
    Destination{"Vehicles / Health & protection", "repair wash maintenance", 2, 1, 0, true},
    Destination{"Vehicles / Doors, lights & engine", "headlights controls", 2, 1, 1, true},
    Destination{"Vehicles / Performance", "tuning speed power physics", 2, 2, -1, true},
    Destination{"Lua & scripts / Library", "files modules", 4, -1, 0, false, true},
    Destination{"Lua & scripts / Console", "runtime logs", 4, -1, 1, false, true},
    Destination{"Locations", "region district landmark interiors", 8, -1, -1, true},
    Destination{"Wardrobe", "clothing outfits cosmetics hair", 9, -1, -1, true},
    Destination{"Peds / Characters", "npc character model catalogue", 10, -1, 0, true},
    Destination{"Peds / Animations", "scenario animation pose", 10, -1, 1, true},
    Destination{"Vehicles / Garage", "saved builds design profiles paint neon", 2, 3, -1, true},
    Destination{"Vehicles / Journey", "distance speedometer peak average telemetry", 2, 4, -1, true},
    Destination{"Visuals", "hud crosshair performance recording", 11, -1, -1, true},
    Destination{"Favourites", "pinned recent shortcuts navigation", 12},
    Destination{"Locations / Saved", "bookmarks favourite positions", 8,-1,1,true}
};
constexpr const Destination* destination(std::string_view label) noexcept {
    for (const auto& d : destinations) if (d.label == label) return &d;
    return nullptr;
}
constexpr char lower(char c) noexcept { return c >= 'A' && c <= 'Z' ? char(c + ('a' - 'A')) : c; }
constexpr bool space(char c) noexcept { return c == ' ' || c == '\t' || c == '\n' || c == '\r'; }
constexpr bool contains(std::string_view text, std::string_view token) noexcept {
    if (token.size() > text.size()) return false;
    for (std::size_t i = 0; i <= text.size() - token.size(); ++i) {
        std::size_t j = 0;
        while (j < token.size() && lower(text[i+j]) == lower(token[j])) ++j;
        if (j == token.size()) return true;
    }
    return false;
}
constexpr bool matches(const Destination& d, std::string_view query, bool vi, bool scripts) noexcept {
    if ((d.vi_only && !vi) || (d.scripts_only && !scripts)) return false;
    while (!query.empty()) {
        while (!query.empty() && space(query.front())) query.remove_prefix(1);
        std::size_t n = 0;
        while (n < query.size() && !space(query[n])) ++n;
        const auto token = query.substr(0, n);
        if (!token.empty() && !contains(d.label, token) && !contains(d.keywords, token)) return false;
        query.remove_prefix(n);
    }
    return true;
}
} // namespace aurora::ui

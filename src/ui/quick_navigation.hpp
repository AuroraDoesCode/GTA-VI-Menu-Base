#pragma once
#include <array>
#include <string_view>
#include "ui/page_navigation.hpp"

namespace aurora::ui {

struct Destination {
    std::string_view label;
    std::string_view keywords;
    int page;
    int group = -1;
    int tab = -1;
    bool vi_only = false;
    bool scripts_only = false;
    bool rdr2_only = false;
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
    Destination{"Peds / Animations", "scenario animation pose", 15, -1, -1, true},
    Destination{"Peds / Appearance profiles", "metaped wardrobe clothing hair body morphology outfit import", 1, 2, 1, true},
    Destination{"Vehicles / Garage", "saved builds design profiles paint neon", 2, 3, -1, true},
    Destination{"Vehicles / Journey", "distance speedometer peak average telemetry", 2, 4, -1, true},
    Destination{"Visuals", "hud crosshair performance recording journey distance speedometer", 11},
    Destination{"Favourites", "pinned recent shortcuts navigation", 12},
    Destination{"Locations / Saved", "bookmarks favourite positions", 1,0,2,true},
    Destination{"Mounts & wagons", "horse mount wagon saddle", 2,-1,-1,false,false,true},
    Destination{"Peds & animations", "npc characters scenario animation", 10,-1,0,true},
    Destination{"Weapons", "armory firearms inventory ammunition", 13,-1,-1,false,false,true},
    Destination{"Sandbox", "black hole tornado gravity telekinesis force field shockwave meteor rain launcher", 14},
    Destination{"Sandbox / Peds & animals", "spawn NPC character model animals",14,-1,0},
    Destination{"Sandbox / Vehicles", "spawn launcher cars",14,-1,1},
    Destination{"Sandbox / Objects", "prop scene builder placement",14,-1,2},
    Destination{"Sandbox / Physics", "black hole singularity tornado gravity telekinesis force field shockwave",14,-1,3},
    Destination{"Sandbox / Disasters", "meteor rain earthquakes falling props",14,-1,4},
    Destination{"Sandbox / Entities", "spawned entity manager capture diagnostics",14,-1,5},
    Destination{"Vehicles / Auto Drive", "autopilot cruise waypoint driving style", 2,5},
    Destination{"Objects", "drawable fragment model asset",16,-1,-1,true},
    Destination{"Items", "inventory consumables equipment cigarettes food drinks give items",17,-1,-1,true},
    Destination{"Missions", "story chapter activity",18,-1,-1,true},
    Destination{"Animations", "scenario animation pose",15,-1,-1,true},
    Destination{"Anim dictionaries", "animation dictionary asset",19,-1,-1,true},
    Destination{"Player / Appearance / Wardrobe", "clothing equip",1,2,0,true},
    Destination{"Player / Appearance / Saved profiles", "metaped outfit hair physique tattoos",1,2,1,true},
    Destination{"Peds", "character models",10,-1,-1,true},
    Destination{"Vehicles / Customisation", "neon underglow rgb parts modifications",2,6,-1,true},
    Destination{"Player / Banking", "wallet cash BuckMe checking bank account money",1,0,4,true}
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
enum SandboxView : int { SandboxPeds,SandboxVehicles,SandboxObjects,SandboxPhysics,SandboxDisasters,SandboxEntities };
constexpr int sandbox_destination_view(const Destination& d,bool vi) noexcept {
    if(d.page==14)return d.tab>=0?d.tab:SandboxPhysics;
    if(vi&&d.page==10)return SandboxPeds;
    if(vi&&d.page==16)return SandboxObjects;
    return -1;
}
enum TeleportView : int { TeleportCoordinates, TeleportLocations, TeleportBookmarks };

constexpr int teleport_destination_view(const Destination& d, bool vi) noexcept {
    if (!vi) return -1;
    if (d.label == "Locations") return TeleportLocations;
    if (d.label == "Locations / Saved") return TeleportBookmarks;
    if (d.page == 1 && d.group == 0 && d.tab == 2) return TeleportCoordinates;
    return -1;
}
constexpr bool matches(const Destination& d, std::string_view query, bool vi, bool scripts, bool rdr2=false) noexcept {
    const auto* page = nav_page(d.page);
    if (!page || (!nav_visible(*page,vi,rdr2) && teleport_destination_view(d,vi) != TeleportLocations && sandbox_destination_view(d,vi)<0)) return false;
    if (d.rdr2_only && !rdr2) return false;
    if (rdr2) {

        if ((d.page == 2 && !d.rdr2_only) || d.page == 14) return false;
        if (d.vi_only && d.label != "Locations" && d.label != "Wardrobe") return false;
    } else if (d.vi_only && !vi) return false;
    if (d.scripts_only && !scripts) return false;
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
}

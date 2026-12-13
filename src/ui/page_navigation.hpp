#pragma once
#include <array>
#include <algorithm>
namespace aurora::ui {
struct NavPage { int id; const char* label; const char* short_label; int icon; int group; bool vi_only; };
// Keep existing page IDs stable. New library pages never invoke game actions.
inline constexpr std::array nav_pages{
    NavPage{0,"Overview","O",0,0,false},
    NavPage{12,"Favourites","PIN",-1,0,false},
    NavPage{1,"Player","P",2,1,false},
    NavPage{6,"Stats","S",13,1,false},
    NavPage{2,"Vehicles","V",3,1,false},
    NavPage{3,"World","W",9,1,false},
    NavPage{8,"Locations","LOC",-1,2,true},
    NavPage{9,"Wardrobe","FIT",-1,2,true},
    NavPage{10,"Peds & animations","PED",-1,2,true},
    NavPage{11,"Visuals","HUD",-1,3,true},
    NavPage{4,"Lua & scripts","L",17,3,false},
    NavPage{7,"Diagnostics","D",19,3,false},
    NavPage{5,"Settings","S",18,3,false}
};
inline constexpr const char* nav_groups[]{"GENERAL","GAMEPLAY","CATALOGUES","SYSTEM"};
constexpr bool nav_visible(const NavPage& page,bool vi) noexcept { return !page.vi_only || vi; }
constexpr const NavPage* nav_page(int id) noexcept {
    for (const auto& page : nav_pages) if (page.id == id) return &page;
    return nullptr;
}
constexpr float nav_width(float w) noexcept { return w >= 1000.f ? 182.f : std::min(86.f,w*.17f); }
}

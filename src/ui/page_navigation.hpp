#pragma once
#include <array>
#include <algorithm>
#include "ui/fontawesome_icons.hpp"
namespace aurora::ui {
struct NavPage { int id; const char* label; const char* short_label; int icon; int group; bool vi_only; const char* glyph; bool rdr2_only = false; };

inline constexpr std::array nav_pages{
    NavPage{0,"Overview","O",0,0,false,"table-cells-large"},
    NavPage{12,"Favourites","PIN",-1,0,false,"star"},
    NavPage{1,"Player","P",2,1,false,"user"},
    NavPage{6,"Stats","S",13,1,false,"chart-simple"},
    NavPage{2,"Vehicles","V",3,1,false,"car"},
    NavPage{3,"World","W",9,1,false,"globe"},
    NavPage{14,"Sandbox","SB",-1,1,false,"wand-magic-sparkles"},
    NavPage{13,"Weapons","ARM",-1,1,false,"gun",true},
    NavPage{9,"Wardrobe","FIT",-1,1,true,"shirt"},
    NavPage{10,"Peds","PED",-1,1,true,"users"},
    NavPage{17,"Items","ITM",-1,1,true,"box"},
    NavPage{8,"Locations","LOC",-1,2,true,"location-dot"},
    NavPage{15,"Animations","ANI",-1,2,true,"person-running"},
    NavPage{19,"Anim dictionaries","DICT",-1,2,true,"book"},
    NavPage{16,"Objects","OBJ",-1,2,true,"cubes"},
    NavPage{18,"Missions","MIS",-1,2,true,"list-check"},
    NavPage{11,"Visuals","HUD",-1,3,false,"eye"},
    NavPage{4,"Lua & scripts","L",17,3,false,"code"},
    NavPage{7,"Diagnostics","D",19,3,false,"circle-info"},
    NavPage{5,"Settings","S",18,3,false,"sliders"}
};
inline constexpr const char* nav_groups[]{"GENERAL","GAMEPLAY","CATALOGUES","SYSTEM"};
constexpr bool nav_visible(const NavPage& page,bool vi,bool rdr2=false) noexcept {
    if (page.id == 10 || page.id == 16) return false;
    if (page.id == 8 && !rdr2) return false;
    return rdr2 ? page.id != 14 && (!page.vi_only || page.id == 8 || page.id == 9) : (!page.rdr2_only && (!page.vi_only || vi));
}
constexpr const char* nav_label(const NavPage& page,bool rdr2) noexcept {
    return rdr2 && page.id == 2 ? "Mounts & wagons" : page.label;
}
constexpr const icons::Icon* nav_glyph(const NavPage& page,bool rdr2) noexcept {
    return icons::find(rdr2 && page.id == 2 ? "horse" : page.glyph);
}
constexpr const NavPage* nav_page(int id) noexcept {
    for (const auto& page : nav_pages) if (page.id == id) return &page;
    return nullptr;
}
constexpr float nav_width(float w) noexcept { return w >= 1000.f ? 182.f : std::min(86.f,w*.17f); }
}

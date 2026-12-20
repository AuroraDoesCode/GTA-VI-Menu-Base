#pragma once
#include "core/trainer.hpp"
#include <span>
#include <string_view>
namespace iv {
struct CatalogModel { const char* name; unsigned hash; };
struct EpisodeWeapon { const char* name; unsigned id, episodes, ammo; };
std::span<const CatalogModel> catalog(ModelKind kind);
std::optional<unsigned> parseModel(std::string_view text);
inline constexpr EpisodeWeapon episodeWeapons[] = {
    {"Pool cue",2,2,1}, {"Grenade launcher",21,6,30}, {"Automatic shotgun (TLAD)",22,2,80},
    {"Sawed-off shotgun",26,2,80}, {"Automatic pistol",27,2,200}, {"Pipe bomb",28,2,20},
    {".44 pistol",29,4,160}, {"Explosive shotgun",30,4,80}, {"Automatic shotgun (TBOGT)",31,4,80},
    {"Advanced SMG",32,4,400}, {"Gold SMG",33,4,400}, {"Advanced MG",34,4,400},
    {"Advanced sniper",35,4,60}, {"Sticky bomb",36,4,20}, {"Parachute",41,4,1}, {"Broken pool cue",24,2,1}
};
inline bool availableWeapon(const EpisodeWeapon& w,unsigned episode) {
    return episode<3 && (w.episodes & (1u<<episode)) != 0;
}
}

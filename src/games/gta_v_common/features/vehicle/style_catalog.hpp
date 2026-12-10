#pragma once
#include "games/gta_v_common/features/vehicle/saved_vehicles.hpp"
#include <string_view>
// Static customisation labels: YimMenuV2 Enhanced, src/game/gta/data/{ModNames,VehicleValues}.hpp.
namespace aurora::gta_v_common::features::vehicle {
struct StyleChoice {int id;std::string_view label;};
inline constexpr std::array<StyleChoice,13> plate_styles={{
    {0,"Blue on White 1"},
    {1,"Yellow on Black"},
    {2,"Yellow on Blue"},
    {3,"Blue on White 2"},
    {4,"Blue on White 3"},
    {5,"Yankton"},
    {6,"Ecola"},
    {7,"Las Venturas"},
    {8,"Liberty City"},
    {9,"Los Santos Car Meet"},
    {10,"Los Santos Panicc"},
    {11,"Los Santos Pounders"},
    {12,"Sprunk"},
}};
inline constexpr std::array<StyleChoice,13> wheel_styles={{
    {0,"Sport"},
    {1,"Muscle"},
    {2,"Lowrider"},
    {3,"SUV"},
    {4,"Offroad"},
    {5,"Tuner"},
    {6,"Bike Wheels"},
    {7,"High End"},
    {8,"Bennys Original"},
    {9,"Bennys Bespoke"},
    {10,"Open Wheel"},
    {11,"Street"},
    {12,"Track"},
}};
inline constexpr std::array<StyleChoice,7> window_tints={{
    {0,"None"},
    {1,"Black"},
    {2,"Dark"},
    {3,"Light"},
    {4,"Stock"},
    {5,"Limo"},
    {6,"Green"},
}};
template<std::size_t N> inline const StyleChoice* find_style(const std::array<StyleChoice,N>& choices,int id){
    for(const auto& item:choices)if(item.id==id)return &item;
    return nullptr;
}
inline bool select_styles(VehiclePreset& preset,int plate,int wheel,int tint){
    if(!find_style(plate_styles,plate)||!find_style(wheel_styles,wheel)||!find_style(window_tints,tint))return false;
    auto next=preset;next.plate_style=plate;next.wheel_type=wheel;next.tint=tint;
    if(!VehicleCodec::valid(next))return false;
    preset=std::move(next);return true;
}
}

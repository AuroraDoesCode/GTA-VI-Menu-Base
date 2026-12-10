#pragma once
#include "games/gta_v_common/features/world/world_presets.hpp"
#include <array>
#include <string_view>
// Static labels and identifiers: YimMenuV2 Enhanced, src/game/features/world/Weather.cpp.
namespace aurora::gta_v_common::features::world {
struct WeatherChoice {std::string_view label,code;};
inline constexpr std::array<WeatherChoice,17> weather_choices={{
    {"Clear","CLEAR"},
    {"Extra Sunny","EXTRASUNNY"},
    {"Clouds","CLOUDS"},
    {"Overcast","OVERCAST"},
    {"Rain","RAIN"},
    {"Clearing","CLEARING"},
    {"Thunder","THUNDER"},
    {"Smog","SMOG"},
    {"Foggy","FOGGY"},
    {"Xmas","XMAS"},
    {"Snow","SNOW"},
    {"Snow Light","SNOWLIGHT"},
    {"Blizzard","BLIZZARD"},
    {"Halloween","HALLOWEEN"},
    {"Neutral","NEUTRAL"},
    {"Rain Halloween","RAIN_HALLOWEEN"},
    {"Snow Halloween","SNOW_HALLOWEEN"},
}};
inline const WeatherChoice* find_weather(std::string_view value){
    auto q=fold(std::string(value));
    for(const auto& item:weather_choices)if(fold(std::string(item.label))==q||fold(std::string(item.code))==q)return &item;
    return nullptr;
}
inline bool select_weather(WorldPreset& preset,std::string_view value){
    auto item=find_weather(value);if(!item)return false;
    auto next=preset;next.weather=std::string(item->label);
    if(!WorldCodec::valid(next))return false;
    preset=std::move(next);return true;
}
}

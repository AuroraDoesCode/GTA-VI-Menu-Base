#pragma once
#include "games/gta_v_common/features/vehicle/style_catalog.hpp"
namespace aurora::gta_v_common::features::vehicle {
// Pure preset editing, with no runtime side effects.
inline bool set_plate(VehiclePreset& v,std::string plate){
    auto next=v;next.plate=std::move(plate);if(!VehicleCodec::valid(next))return false;
    v=std::move(next);return true;
}
inline bool set_mod(VehiclePreset& v,std::size_t slot,int selection,int available_count){
    if(slot>=v.mods.size()||available_count<0||selection< -1||selection>=available_count)return false;
    auto next=v;next.mods[slot]=selection;if(!VehicleCodec::valid(next))return false;
    v=std::move(next);return true;
}
inline bool set_custom_paint(VehiclePreset& v,RGB primary,RGB secondary,bool use_primary=true,bool use_secondary=true){
    auto next=v;next.custom_primary=primary;next.custom_secondary=secondary;next.use_custom_primary=use_primary;next.use_custom_secondary=use_secondary;
    if(!VehicleCodec::valid(next))return false;
    v=std::move(next);return true;
}
inline bool set_neon(VehiclePreset& v,RGB colour,std::array<bool,4> enabled){
    auto next=v;next.neon=colour;next.neon_enabled=enabled;if(!VehicleCodec::valid(next))return false;
    v=std::move(next);return true;
}
inline bool set_extra(VehiclePreset& v,std::size_t slot,bool enabled){
    if(slot>=v.extras.size())return false;
    auto next=v;next.extras[slot]=enabled;if(!VehicleCodec::valid(next))return false;
    v=std::move(next);return true;
}
}

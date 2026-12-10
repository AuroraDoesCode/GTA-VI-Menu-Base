#pragma once
#include "games/gta_v_common/features/player/outfits.hpp"
#include <optional>
#include <string_view>
// Slot labels and bounds-editing concept: YimMenuV2 Enhanced, src/game/backend/Outfit.hpp and Outfit.cpp.
namespace aurora::gta_v_common::features::player {
inline constexpr std::array<std::string_view,12> component_labels={"Face","Mask","Hair","Torso","Leg","Bag","Shoe","Accessory","Undershirt","Kevlar/Armor","Decals","Tops"};
inline constexpr std::array<std::string_view,8> prop_labels={"Hats","Glasses","Ears","","","","Watches","Bracelets"};
// Caller-supplied local bounds; no game queries. Returns false without mutation on invalid input.
struct VariationLimits {int drawable_max=0,texture_max=0;};
inline bool edit_component(Outfit& outfit,std::size_t slot,int drawable,int texture,int palette,VariationLimits limits){
    if(slot>=outfit.components.size()||limits.drawable_max<0||limits.drawable_max>65535||limits.texture_max<0||limits.texture_max>65535||palette<0||palette>3)return false;
    auto next=outfit;
    next.components[slot]={std::clamp(drawable,0,limits.drawable_max),std::clamp(texture,0,limits.texture_max),palette};
    if(!OutfitCodec::valid(next))return false;
    outfit=next;return true;
}
inline bool edit_prop(Outfit& outfit,std::size_t slot,int drawable,int texture,VariationLimits limits){
    if(slot>=outfit.props.size()||limits.drawable_max< -1||limits.drawable_max>65535||limits.texture_max<0||limits.texture_max>65535)return false;
    auto next=outfit;
    int d=std::clamp(drawable,-1,limits.drawable_max);
    next.props[slot]={d,d<0?0:std::clamp(texture,0,limits.texture_max)};
    if(!OutfitCodec::valid(next))return false;
    outfit=next;return true;
}
// Compose two local presets only; model-specific clothing is not interchangeable.
inline std::optional<Outfit> merge_outfit(const Outfit& base,const Outfit& incoming){
    if(base.model!=incoming.model||!OutfitCodec::valid(base)||!OutfitCodec::valid(incoming))return std::nullopt;
    auto result=incoming;
    if(!incoming.include_hair)result.components[2]=base.components[2];
    return result;
}
}

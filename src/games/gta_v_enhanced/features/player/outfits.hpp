#pragma once
#include "games/gta_v_enhanced/features/common/catalog.hpp"
#include "core/player_appearance.hpp"
#include <array>
#include <cstdint>
namespace aurora::enhanced::features::player {
using appearance::Clothing;
using appearance::Prop;
using appearance::Outfit;
struct OutfitCodec {
    static constexpr const char* kind="outfits";
    static bool valid(const Outfit& v){return appearance::valid(v);}
    static void write(std::ostream& o,const Outfit& v){o<<v.model<<' '<<int(v.include_hair);for(auto c:v.components)o<<' '<<c.drawable<<' '<<c.texture<<' '<<c.palette;for(auto p:v.props)o<<' '<<p.drawable<<' '<<p.texture;}
    static bool read(std::istream& i,Outfit& v){int hair;if(!read_model(i,v.model)||!(i>>hair)||hair<0||hair>1)return false;v.include_hair=hair!=0;for(auto& c:v.components)if(!(i>>c.drawable>>c.texture>>c.palette))return false;for(auto& p:v.props)if(!(i>>p.drawable>>p.texture))return false;return valid(v);}
};
using SavedOutfits=Catalog<Outfit,OutfitCodec>;
}

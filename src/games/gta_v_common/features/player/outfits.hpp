#pragma once
#include "games/gta_v_common/features/common/catalog.hpp"
#include <array>
#include <cstdint>
namespace aurora::gta_v_common::features::player {
struct Clothing {int drawable=0,texture=0,palette=0;bool operator==(const Clothing&)const=default;};
struct Prop {int drawable=-1,texture=0;bool operator==(const Prop&)const=default;};
struct Outfit {std::uint32_t model=0;std::array<Clothing,12> components{};std::array<Prop,8> props{};bool include_hair=true;bool operator==(const Outfit&)const=default;};
struct OutfitCodec {
    static constexpr const char* kind="outfits";
    static bool valid(const Outfit& v){
        if(!v.model)return false;
        for(auto c:v.components)if(c.drawable<0||c.drawable>65535||c.texture<0||c.texture>65535||c.palette<0||c.palette>3)return false;
        for(auto p:v.props)if(p.drawable< -1||p.drawable>65535||p.texture<0||p.texture>65535)return false;
        return true;
    }
    static void write(std::ostream& o,const Outfit& v){o<<v.model<<' '<<int(v.include_hair);for(auto c:v.components)o<<' '<<c.drawable<<' '<<c.texture<<' '<<c.palette;for(auto p:v.props)o<<' '<<p.drawable<<' '<<p.texture;}
    static bool read(std::istream& i,Outfit& v){int hair;if(!read_model(i,v.model)||!(i>>hair)||hair<0||hair>1)return false;v.include_hair=hair!=0;for(auto& c:v.components)if(!(i>>c.drawable>>c.texture>>c.palette))return false;for(auto& p:v.props)if(!(i>>p.drawable>>p.texture))return false;return valid(v);}
};
using SavedOutfits=Catalog<Outfit,OutfitCodec>;
}

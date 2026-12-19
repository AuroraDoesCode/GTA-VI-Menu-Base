#pragma once
#include <array>
#include <cstdint>
#include <cmath>
namespace aurora::appearance {

struct ClipPlayback {
 bool custom=false; int duration_ms=-1; float rate=1.f; bool loop=true;
};
inline bool valid(const ClipPlayback& p){return !p.custom||((p.duration_ms==-1||(p.duration_ms>=100&&p.duration_ms<=600000))&&std::isfinite(p.rate)&&p.rate>=.1f&&p.rate<=1.f);}
inline int clip_flags(int flags,const ClipPlayback& p){return !p.custom?flags:p.loop?(flags|1):(flags&~1);}
struct Heritage {int shape_first=0,shape_second=0,skin_first=0,skin_second=0;float shape_mix=.5f,skin_mix=.5f;};
inline bool valid(const Heritage& h){return h.shape_first>=0&&h.shape_first<=45&&h.shape_second>=0&&h.shape_second<=45&&h.skin_first>=0&&h.skin_first<=45&&h.skin_second>=0&&h.skin_second<=45&&std::isfinite(h.shape_mix)&&h.shape_mix>=0&&h.shape_mix<=1&&std::isfinite(h.skin_mix)&&h.skin_mix>=0&&h.skin_mix<=1;}
struct TattooSet {std::uint32_t model=0;unsigned count=0;std::array<unsigned,32> indices{};bool operator==(const TattooSet&)const=default;};
struct LoadoutWeapon {std::uint32_t hash=0;int ammo=0,tint=-1;unsigned count=0;std::array<std::uint32_t,8> components{};bool operator==(const LoadoutWeapon&)const=default;};
struct Loadout {unsigned count=0;std::array<LoadoutWeapon,8> weapons{};bool operator==(const Loadout&)const=default;};
struct Clothing {int drawable=0,texture=0,palette=0;bool operator==(const Clothing&)const=default;};
struct Prop {int drawable=-1,texture=0;bool operator==(const Prop&)const=default;};
struct Outfit {std::uint32_t model=0;std::array<Clothing,12> components{};std::array<Prop,8> props{};bool include_hair=true;bool operator==(const Outfit&)const=default;};
inline bool valid(const Outfit& v){
 if(!v.model)return false;
 for(auto c:v.components)if(c.drawable<0||c.drawable>65535||c.texture<0||c.texture>65535||c.palette<0||c.palette>3)return false;
 for(auto p:v.props)if(p.drawable< -1||p.drawable>65535||p.texture<0||p.texture>65535)return false;
 return true;
}
}

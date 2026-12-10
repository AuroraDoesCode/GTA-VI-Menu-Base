#pragma once
#include "games/gta_v_common/features/common/catalog.hpp"
namespace aurora::gta_v_common::features::weapons {
// Descriptive, local loadout plan; no weapon granting or game calls.
struct LoadoutProfile {
    std::string description="Standard";
    bool infinite_ammo=false,infinite_clip=false,refill_ammo=false;
    int damage_percent=100,melee_percent=100;
    bool operator==(const LoadoutProfile&) const=default;
};
struct LoadoutCodec {
    static constexpr const char* kind="campaign-loadout";
    static bool valid(const LoadoutProfile& v){return valid_label(v.description)&&v.damage_percent>=0&&v.damage_percent<=1000&&v.melee_percent>=0&&v.melee_percent<=1000;}
    static void write(std::ostream& o,const LoadoutProfile& v){o<<std::quoted(v.description)<<' '<<int(v.infinite_ammo)<<' '<<int(v.infinite_clip)<<' '<<int(v.refill_ammo)<<' '<<v.damage_percent<<' '<<v.melee_percent;}
    static bool read(std::istream& i,LoadoutProfile& v){LoadoutProfile next;int a,b,c;if(!(i>>std::quoted(next.description)>>a>>b>>c>>next.damage_percent>>next.melee_percent)||a<0||a>1||b<0||b>1||c<0||c>1||!valid(next))return false;next.infinite_ammo=a;next.infinite_clip=b;next.refill_ammo=c;v=std::move(next);return true;}
};
using LoadoutProfiles=Catalog<LoadoutProfile,LoadoutCodec>;
}

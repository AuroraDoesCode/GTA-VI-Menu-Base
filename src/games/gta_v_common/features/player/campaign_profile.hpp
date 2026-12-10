#pragma once
#include "games/gta_v_common/features/common/catalog.hpp"
namespace aurora::gta_v_common::features::player {
// Local profile preferences only. Loading a profile never alters the game.
struct CampaignProfile {
    bool god_mode=false, invisible=false, no_ragdoll=false;
    bool super_jump=false, unlimited_oxygen=false, keep_clean=false;
    int health_percent=100;
    bool operator==(const CampaignProfile&) const=default;
};
struct CampaignCodec {
    static constexpr const char* kind="campaign-player";
    static bool valid(const CampaignProfile& v){return v.health_percent>=1&&v.health_percent<=100;}
    static void write(std::ostream& o,const CampaignProfile& v){
        o<<int(v.god_mode)<<' '<<int(v.invisible)<<' '<<int(v.no_ragdoll)<<' '<<int(v.super_jump)<<' '<<int(v.unlimited_oxygen)<<' '<<int(v.keep_clean)<<' '<<v.health_percent;
    }
    static bool read(std::istream& i,CampaignProfile& v){
        int a[6]{};CampaignProfile next;
        for(auto& n:a)if(!(i>>n)||n<0||n>1)return false;
        if(!(i>>next.health_percent)||!valid(next))return false;
        next.god_mode=a[0];next.invisible=a[1];next.no_ragdoll=a[2];next.super_jump=a[3];next.unlimited_oxygen=a[4];next.keep_clean=a[5];v=next;return true;
    }
};
using CampaignProfiles=Catalog<CampaignProfile,CampaignCodec>;
}

#pragma once
#include "games/gta_v_common/features/common/catalog.hpp"
namespace aurora::gta_v_common::features::vehicle {
// Local preferences only; never applied to a live vehicle by this module.
struct VehicleCampaignProfile {
    bool god_mode=false, auto_repair=false, auto_wash=false, seatbelt=false;
    bool bulletproof_tyres=false, horn_boost=false, rocket_boost=false;
    bool reduced_stance=false, allow_hats=false;
    int dirt_percent=0, engine_health_percent=100, body_health_percent=100;
    bool operator==(const VehicleCampaignProfile&) const=default;
};
struct VehicleCampaignCodec {
    static constexpr const char* kind="campaign-vehicle";
    static bool valid(const VehicleCampaignProfile& v){
        for(int n:{v.dirt_percent,v.engine_health_percent,v.body_health_percent})if(n<0||n>100)return false;
        return true;
    }
    static void write(std::ostream& out,const VehicleCampaignProfile& v){
        for(bool b:{v.god_mode,v.auto_repair,v.auto_wash,v.seatbelt,v.bulletproof_tyres,v.horn_boost,v.rocket_boost,v.reduced_stance,v.allow_hats})out<<int(b)<<' ';
        out<<v.dirt_percent<<' '<<v.engine_health_percent<<' '<<v.body_health_percent;
    }
    static bool read(std::istream& in,VehicleCampaignProfile& v){
        VehicleCampaignProfile next;
        for(bool* b:{&next.god_mode,&next.auto_repair,&next.auto_wash,&next.seatbelt,&next.bulletproof_tyres,&next.horn_boost,&next.rocket_boost,&next.reduced_stance,&next.allow_hats}){
            int n;if(!(in>>n)||n<0||n>1)return false;*b=n!=0;
        }
        if(!(in>>next.dirt_percent>>next.engine_health_percent>>next.body_health_percent)||!valid(next))return false;
        v=next;return true;
    }
};
using VehicleCampaignProfiles=Catalog<VehicleCampaignProfile,VehicleCampaignCodec>;
}

#pragma once
#include "games/gta_v_common/features/common/catalog.hpp"
namespace aurora::gta_v_common::features::player {
// Describes a fictional scenario, not a live wanted-level request.
struct WantedProfile {
    enum class Preference : int { Default=0, None=1, Fixed=2 };
    Preference preference=Preference::Default;
    int stars=0;
    bool operator==(const WantedProfile&) const=default;
};
struct WantedCodec {
    static constexpr const char* kind="campaign-wanted";
    static bool valid(const WantedProfile& v){
        switch(v.preference){case WantedProfile::Preference::Default:case WantedProfile::Preference::None:return v.stars==0;case WantedProfile::Preference::Fixed:return v.stars>=0&&v.stars<=5;default:return false;}
    }
    static void write(std::ostream& o,const WantedProfile& v){o<<static_cast<int>(v.preference)<<' '<<v.stars;}
    static bool read(std::istream& i,WantedProfile& v){int mode=0;WantedProfile next;if(!(i>>mode>>next.stars)||mode<0||mode>2)return false;next.preference=static_cast<WantedProfile::Preference>(mode);if(!valid(next))return false;v=next;return true;}
};
using WantedProfiles=Catalog<WantedProfile,WantedCodec>;
}

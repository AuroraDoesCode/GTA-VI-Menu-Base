#pragma once
#include "games/gta_v_common/features/common/catalog.hpp"
namespace aurora::gta_v_common::features::world {
struct WorldPreset {int hour=12,minute=0,second=0;std::string weather="Clear";bool frozen_clock=false;bool operator==(const WorldPreset&)const=default;};
struct WorldCodec {
    static constexpr const char* kind="world";
    static bool valid(const WorldPreset& v){return v.hour>=0&&v.hour<24&&v.minute>=0&&v.minute<60&&v.second>=0&&v.second<60&&valid_label(v.weather);}
    static void write(std::ostream& o,const WorldPreset& v){o<<v.hour<<' '<<v.minute<<' '<<v.second<<' '<<std::quoted(v.weather)<<' '<<int(v.frozen_clock);}
    static bool read(std::istream& i,WorldPreset& v){int b;if(!(i>>v.hour>>v.minute>>v.second>>std::quoted(v.weather)>>b)||b<0||b>1)return false;v.frozen_clock=b!=0;return valid(v);}
};
using WorldPresets=Catalog<WorldPreset,WorldCodec>;
}

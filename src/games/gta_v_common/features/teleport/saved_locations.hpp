#pragma once
#include "games/gta_v_common/features/common/catalog.hpp"
#include <cmath>
#include <limits>
namespace aurora::gta_v_common::features::teleport {
struct Location {double x=0,y=0,z=0,yaw=0,pitch=0,roll=0;bool operator==(const Location&)const=default;};
struct LocationCodec {
    static constexpr const char* kind="locations";
    static bool valid(const Location& v){for(double x:{v.x,v.y,v.z,v.yaw,v.pitch,v.roll})if(!std::isfinite(x))return false;return true;}
    static void write(std::ostream& o,const Location& v){o<<std::setprecision(std::numeric_limits<double>::max_digits10)<<v.x<<' '<<v.y<<' '<<v.z<<' '<<v.yaw<<' '<<v.pitch<<' '<<v.roll;}
    static bool read(std::istream& i,Location& v){return bool(i>>v.x>>v.y>>v.z>>v.yaw>>v.pitch>>v.roll)&&valid(v);}
};
using SavedLocations=Catalog<Location,LocationCodec>;
}

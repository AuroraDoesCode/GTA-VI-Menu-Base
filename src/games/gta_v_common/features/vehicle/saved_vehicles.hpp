#pragma once
#include "games/gta_v_common/features/common/catalog.hpp"
#include <array>
#include <cstdint>
namespace aurora::gta_v_common::features::vehicle {
struct RGB {int r=0,g=0,b=0;bool operator==(const RGB&)const=default;};
struct VehiclePreset {
    std::uint32_t model=0;std::string plate;int plate_style=0,wheel_type=0,livery=-1,tint=0;
    int primary=0,secondary=0,pearlescent=0,wheel_color=0,interior=0,dash=0,headlight=-1;
    RGB custom_primary{},custom_secondary{},neon{},smoke{};
    bool use_custom_primary=false,use_custom_secondary=false,tyres_can_burst=true,drift_tyres=false;
    std::array<bool,4> neon_enabled{};std::array<bool,16> extras{};
    std::array<int,50> mods=[](){std::array<int,50> a{};a.fill(-1);return a;}();
    bool operator==(const VehiclePreset&)const=default;
};
struct VehicleCodec {
    static constexpr const char* kind="vehicles";
    static bool valid(const VehiclePreset& v){
        auto range=[](int x,int low,int high){return x>=low&&x<=high;};
        auto rgb=[&](RGB c){return range(c.r,0,255)&&range(c.g,0,255)&&range(c.b,0,255);};
        if(!v.model||v.plate.size()>8||std::any_of(v.plate.begin(),v.plate.end(),[](unsigned char c){return c<32||c>126;}))return false;
        for(int x:{v.plate_style,v.wheel_type,v.tint,v.primary,v.secondary,v.pearlescent,v.wheel_color,v.interior,v.dash})if(!range(x,0,65535))return false;
        if(!range(v.livery,-1,65535)||!range(v.headlight,-1,65535))return false;
        for(auto c:{v.custom_primary,v.custom_secondary,v.neon,v.smoke})if(!rgb(c))return false;
        for(int x:v.mods)if(!range(x,-1,65535))return false;
        return true;
    }
    static void write(std::ostream& o,const VehiclePreset& v){
        o<<v.model<<' '<<std::quoted(v.plate);for(int x:{v.plate_style,v.wheel_type,v.livery,v.tint,v.primary,v.secondary,v.pearlescent,v.wheel_color,v.interior,v.dash,v.headlight})o<<' '<<x;
        for(auto c:{v.custom_primary,v.custom_secondary,v.neon,v.smoke})o<<' '<<c.r<<' '<<c.g<<' '<<c.b;
        for(bool b:{v.use_custom_primary,v.use_custom_secondary,v.tyres_can_burst,v.drift_tyres})o<<' '<<int(b);
        for(bool b:v.neon_enabled)o<<' '<<int(b);
        for(bool b:v.extras)o<<' '<<int(b);
        for(int x:v.mods)o<<' '<<x;
    }
    static bool read(std::istream& i,VehiclePreset& v){
        if(!read_model(i,v.model)||!(i>>std::quoted(v.plate)))return false;
        for(int* x:{&v.plate_style,&v.wheel_type,&v.livery,&v.tint,&v.primary,&v.secondary,&v.pearlescent,&v.wheel_color,&v.interior,&v.dash,&v.headlight})if(!(i>>*x))return false;
        for(RGB* c:{&v.custom_primary,&v.custom_secondary,&v.neon,&v.smoke})if(!(i>>c->r>>c->g>>c->b))return false;
        auto flag=[&](bool& b){int n;if(!(i>>n)||n<0||n>1)return false;b=n!=0;return true;};
        for(bool* b:{&v.use_custom_primary,&v.use_custom_secondary,&v.tyres_can_burst,&v.drift_tyres})if(!flag(*b))return false;
        for(bool& b:v.neon_enabled)if(!flag(b))return false;
        for(bool& b:v.extras)if(!flag(b))return false;
        for(int& x:v.mods)if(!(i>>x))return false;
        return valid(v);
    }
};
using SavedVehicles=Catalog<VehiclePreset,VehicleCodec>;
}

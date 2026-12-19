#pragma once
#include "core/game_api.hpp"
#include "games/common/gta_v_black_hole.hpp"
namespace aurora::v_auto_drive {
namespace h {
inline constexpr uint64_t wander=0x480142959D337D00ULL,drive=0x158BB33F920D360CULL,
clear=0xE1EF3C1216AFF2CDULL,cruise=0x5C9B84BD7D31D908ULL,ability=0xB195FFA8042FC5C3ULL,
aggression=0xA731F608CA104E3CULL,driver=0xBB40DD2270B65366ULL,car=0x7F6DB52EEFC96DF8ULL,bike=0xB50C0B0CEDC6CE84ULL,
waypoint=0x1DD1F58F493F1DA5ULL,first_blip=0x1BEDE233E6CD2A1FULL,blip_exists=0xA6DB27D19ECBB7DAULL,blip_coords=0x586AFE3FF72D996EULL,
node=0xFF071FB798B803B0ULL,control=0xEC3C9B8D5327B563ULL;
}
inline constexpr std::array common{h::clear,h::cruise,h::ability,h::aggression,h::driver,h::car,h::bike,h::control};
inline constexpr std::array destination{h::drive,h::node};
inline constexpr std::array waypoint{h::waypoint,h::first_blip,h::blip_exists,h::blip_coords};
template<class Has> auto_drive::Capabilities capabilities(Has&& has) noexcept {
    auto all=[&](auto a){return std::all_of(a.begin(),a.end(),has);};
    const bool base=all(common), dest=base&&all(destination);
    return {base&&has(h::wander),dest,dest&&all(waypoint)};
}
template<class NativePort> struct Port {
    NativePort& n;
    using Sample=auto_drive::Sample;using Request=auto_drive::Request;using Point=auto_drive::Point;
    static uint64_t c(float f) noexcept{return v_black_hole::cell(f);}
    static uint64_t c(int i) noexcept{return v_black_hole::cell(i);}
    bool driver(Sample s) noexcept {return s.vehicle&&s.model&&(v_black_hole::number(n,h::car,{s.model})==1||v_black_hole::number(n,h::bike,{s.model})==1)&&v_black_hole::number(n,h::driver,{s.car,c(-1),0})==static_cast<int32_t>(s.ped);}
    bool stop(Sample s) noexcept {return bool(n.invoke(h::clear,{s.ped}));}
    bool speed(Sample s,float speed) noexcept {return bool(n.invoke(h::cruise,{s.ped,c(speed)}));}
    bool manual() noexcept {
        for(int key:{59,60,71,72,76}){auto v=n.invoke(h::control,{0,c(key)});if(v&&std::abs(std::bit_cast<float>(static_cast<uint32_t>((*v)[0])))>.25f)return true;}
        return false;
    }
    std::optional<Point> waypoint() noexcept {
        if(v_black_hole::number(n,h::waypoint)!=1)return {};
        auto b=v_black_hole::number(n,h::first_blip,{8});if(!b||!*b||v_black_hole::number(n,h::blip_exists,{c(*b)})!=1)return {};
        auto p=v_black_hole::vector(n,h::blip_coords,{c(*b)});if(!p)return {};return Point{p->x,p->y,p->z};
    }
    std::optional<Point> route(Sample s,Request r,Point p) noexcept {
        if(r.style==auto_drive::Style::OffRoad){if(r.mode==auto_drive::Mode::Waypoint&&std::abs(p[2])<.01f)p[2]=s.position[2];return p;}
        for(float z:{p[2],s.position[2]}){auto at=p;at[2]=z;auto q=n.auto_drive_node(at);if(q&&auto_drive::valid_point(*q)&&auto_drive::distance(p,*q)<=120.f)return q;}
        return {};
    }
    bool start(Sample s,Request r,Point p) noexcept {
        const float speed_mps=r.kmh/3.6f; const auto flags=auto_drive::flags(r.style);
        if(!n.invoke(h::ability,{s.ped,c(1.f)})||!n.invoke(h::aggression,{s.ped,c(auto_drive::aggression(r.style))}))return false;
        const bool ok=r.mode==auto_drive::Mode::Cruise?bool(n.invoke(h::wander,{s.ped,s.car,c(speed_mps),flags})):
            bool(n.invoke(h::drive,{s.ped,s.car,c(p[0]),c(p[1]),c(p[2]),c(speed_mps),flags,c(7.5f)}));
        if(!ok)return false;
        if(!speed(s,speed_mps)){stop(s);return false;}return true;
    }
};
}

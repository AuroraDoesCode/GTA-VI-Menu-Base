#pragma once
#include "games/gta_vi/natives/vehicle_actions.hpp"
namespace aurora::vi_auto_drive {
using namespace native;
inline auto_drive::Capabilities capabilities(uint32_t optional,uint32_t physics) noexcept {
    constexpr uint32_t base=(1u<<VClearPedTasks)|(1u<<VCruiseSpeed)|(1u<<VDriverAbility)|(1u<<VDriverAggressiveness);
    const bool ready=(optional&base)==base&&(physics&(1u<<VGetDriver));
    constexpr uint32_t dest=(1u<<VDriveToCoord)|(1u<<VDriveRoadNode),wp=(1u<<VWaypointActive)|(1u<<VWaypointCoords);
    const bool d=ready&&(optional&dest)==dest;
    return {ready&&bool(optional&(1u<<VWander)),d,d&&(optional&wp)==wp};
}
struct Port {
    Invoker& inv;
    bool (*manual_input)() noexcept=nullptr;
    using Sample=auto_drive::Sample;using Request=auto_drive::Request;using Point=auto_drive::Point;
    static constexpr Hash h(VehicleOptionalActionIndex id) noexcept {return vehicle_optional_action_anchors[id].hash;}
    static Guid ped(Sample s) noexcept {return {s.ped,s.ped_hi};}
    static Guid car(Sample s) noexcept {return {s.car,s.car_hi};}
    static Vec3 vec(Point p) noexcept {return {p[0],p[1],p[2],0};}
    bool driver(Sample s) noexcept {
        if(!s.vehicle||!road_vehicle_model(s.model))return false;
        auto d=inv.invoke<Guid>(vehicle_physics_anchors[VGetDriver].hash,car(s),-1);return d&&same(d.value,ped(s));
    }
    bool stop(Sample s) noexcept {return bool(inv.invoke<void>(h(VClearPedTasks),ped(s),false,false));}
    bool speed(Sample s,float mps) noexcept {return bool(inv.invoke<void>(h(VCruiseSpeed),ped(s),mps));}
    bool manual() noexcept {return manual_input&&manual_input();}
    std::optional<Point> waypoint() noexcept {
        auto active=inv.invoke<bool>(h(VWaypointActive));if(!active||!active.value)return {};
        auto q=inv.invoke<Vec3>(h(VWaypointCoords));if(!q)return {};return Point{q.value.x,q.value.y,q.value.z};
    }
    std::optional<Point> route(Sample s,Request r,Point p) noexcept {
        if(r.style==auto_drive::Style::OffRoad){if(r.mode==auto_drive::Mode::Waypoint&&std::abs(p[2])<.01f)p[2]=s.position[2];return p;}
        for(float z:{p[2],s.position[2]}){auto at=p;at[2]=z;Vec3 result{};alignas(16) float heading[4]{};
            auto ok=inv.invoke<bool>(h(VDriveRoadNode),vec(at),ptr(&result),ptr(heading),1,3.f,false);
            Point q{result.x,result.y,result.z};if(ok&&ok.value&&auto_drive::valid_point(q)&&auto_drive::distance(p,q)<=120.f)return q;}
        return {};
    }
    bool start(Sample s,Request r,Point p) noexcept {
        const auto flag=auto_drive::flags(r.style);const auto mps=r.kmh/3.6f;
        if(!inv.invoke<void>(h(VDriverAbility),ped(s),1.f)||!inv.invoke<void>(h(VDriverAggressiveness),ped(s),auto_drive::aggression(r.style)))return false;
        const bool ok=r.mode==auto_drive::Mode::Cruise?bool(inv.invoke<void>(h(VWander),ped(s),car(s),mps,flag,false)):
            bool(inv.invoke<void>(h(VDriveToCoord),ped(s),car(s),vec(p),mps,1,0u,flag,7.5f,-1.f));
        if(!ok)return false;if(!speed(s,mps)){stop(s);return false;}return true;
    }
};
}

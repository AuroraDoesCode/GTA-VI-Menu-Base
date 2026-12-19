#pragma once
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <optional>



namespace aurora::auto_drive {
using Clock=std::chrono::steady_clock;
using Point=std::array<float,3>;
enum class Mode : unsigned { Cruise, Waypoint, Coordinates };
enum class Style : unsigned { Calm, Fast, Aggressive, OffRoad };
inline constexpr const char* styles[]={"Calm (obey traffic)","Fast (avoid traffic)","Aggressive", "Off-road"};
inline constexpr std::uint32_t flags(Style s) noexcept {
    switch(s){case Style::Calm:return 786603u;case Style::Fast:return 786468u;
        case Style::Aggressive:return 1074528293u|256u|512u|2097152u;
        case Style::OffRoad:return 786468u|256u|512u|2097152u|4194304u;}
    return 786603u;
}
inline constexpr float aggression(Style s) noexcept {return s==Style::Calm?0.f:s==Style::Fast?.5f:1.f;}
inline bool valid_point(Point p) noexcept {return std::isfinite(p[0])&&std::isfinite(p[1])&&std::isfinite(p[2])&&std::abs(p[0])<=20000&&std::abs(p[1])<=20000&&std::abs(p[2])<=3000;}
inline float distance(Point a,Point b) noexcept {return std::hypot(a[0]-b[0],a[1]-b[1]);}
struct Request {bool start=true; Mode mode=Mode::Cruise; Style style=Style::Calm; float kmh=90.f; Point target{};};
inline bool valid(Request r) noexcept {return !r.start||(static_cast<unsigned>(r.mode)<=2&&static_cast<unsigned>(r.style)<=3&&std::isfinite(r.kmh)&&r.kmh>=30&&r.kmh<=200&&(r.mode!=Mode::Coordinates||valid_point(r.target)));}
struct Sample {bool ready=false,vehicle=false;std::uint64_t ped=0,ped_hi=0,car=0,car_hi=0,model=0;Point position{};float speed=0;};
struct Capabilities {bool cruise=false,destination=false,waypoint=false;};
struct Status {Capabilities caps{};bool active=false,pending=false;Mode mode=Mode::Cruise;float remaining=0;const char* message="Auto Drive unavailable";};
class Controller {
    Status st_{}; Sample owner_{}; Request plan_{}; Point target_{}, waypoint_{};
    std::optional<Request> pending_; Sample requested_owner_{};
    Clock::time_point requested_at_{},started_{},refresh_{},last_motion_{};
    float applied_speed_=0; unsigned retries_=0; bool stop_when_ready_=false;
    static bool same_ped(Sample a,Sample b) noexcept {return a.ped==b.ped&&a.ped_hi==b.ped_hi&&(a.ped||a.ped_hi);}
    static bool same_car(Sample a,Sample b) noexcept {return same_ped(a,b)&&a.vehicle&&b.vehicle&&a.car==b.car&&a.car_hi==b.car_hi&&a.model==b.model;}
    static bool supported(Capabilities c,Mode m) noexcept {return m==Mode::Cruise?c.cruise:m==Mode::Waypoint?c.waypoint:c.destination;}
    template<class Port> bool stop(Port& p,Sample s,const char* why) noexcept {
        if(st_.active&&same_ped(s,owner_)&&!p.stop(s)){st_.message="Drive task clear failed; take control manually";stop_when_ready_=true;return false;}
        st_.active=false;st_.remaining=0;st_.message=why;stop_when_ready_=false;owner_={};return true;
    }
    template<class Port> bool start(Port& p,Sample s,Request r,Point target,Clock::time_point now) noexcept {
        if(!p.start(s,r,target))return false;
        owner_=s;plan_=r;target_=target;st_.mode=r.mode;st_.active=true;st_.message="AI drive task dispatched";
        started_=last_motion_=now;refresh_=now;applied_speed_=r.kmh/3.6f;retries_=0;stop_when_ready_=false;return true;
    }
public:
    void reset() noexcept { *this=Controller{}; }


    void suspend() noexcept {pending_.reset();if(st_.active){stop_when_ready_=true;st_.message="Session unavailable; task cancellation pending";}st_.caps={};}
    Status status(bool fresh=true) const noexcept {auto s=st_;s.pending=pending_.has_value()||stop_when_ready_;if(!fresh)s.caps={};return s;}
    bool request(Request r,Sample s,bool fresh,Clock::time_point now=Clock::now()) noexcept {
        if(!r.start){if(!st_.active&&!pending_)return false;pending_.reset();if(st_.active)stop_when_ready_=true;return true;}
        if(!fresh||!s.ready||!s.vehicle||!valid(r)||!supported(st_.caps,r.mode)||pending_||stop_when_ready_)return false;
        pending_=r;requested_owner_=s;requested_at_=now;st_.message="Drive request queued";return true;
    }
    template<class Port> void tick(Port& p,Sample s,Capabilities caps,Clock::time_point now=Clock::now()) noexcept {
        st_.caps=s.ready?caps:Capabilities{};
        if(!s.ready){suspend();return;}
        if(st_.active&&!same_ped(owner_,s)){st_.active=false;owner_={};stop_when_ready_=false;st_.message="Player changed; previous task no longer controlled";}
        if(st_.active&&(stop_when_ready_||!same_car(owner_,s)||!p.driver(s))){if(!stop(p,s,"Auto Drive stopped: cancelled or driver changed"))return;}
        if(pending_){auto r=*pending_;pending_.reset();
            if(now-requested_at_>std::chrono::seconds(2)||!same_car(requested_owner_,s)||!supported(caps,r.mode)||!p.driver(s)){st_.message="Drive request expired or driver changed";return;}
            Point target=r.target;
            if(r.mode==Mode::Waypoint){auto wp=p.waypoint();if(!wp||!valid_point(*wp)){st_.message="Set a map waypoint first";return;}target=*wp;}
            auto goal=r.mode==Mode::Cruise?std::optional<Point>{Point{}}:p.route(s,r,target);
            if(!goal||!valid_point(*goal)){st_.message="No valid driving destination";return;}
            if(st_.active&&!stop(p,s,"Restarting AI drive"))return;
            if(!start(p,s,r,*goal,now)){st_.message="AI drive task refused";return;}
            waypoint_=target;
        }
        if(!st_.active)return;
        if(now-started_>=std::chrono::seconds(1)&&p.manual()){stop(p,s,"Manual control restored");return;}
        if(plan_.mode!=Mode::Cruise){
            st_.remaining=distance(s.position,target_);
            if(st_.remaining<=15.f){stop(p,s,"Destination reached");return;}
        }
        if(now<refresh_)return;refresh_=now+std::chrono::milliseconds(250);
        if(plan_.mode==Mode::Waypoint){auto wp=p.waypoint();if(!wp){stop(p,s,"Waypoint removed or unavailable");return;}
            if(valid_point(*wp)&&distance(*wp,waypoint_)>25.f){auto goal=p.route(s,plan_,*wp);if(!goal||!valid_point(*goal)||!p.start(s,plan_,*goal)){stop(p,s,"Waypoint update failed");return;}target_=*goal;waypoint_=*wp;applied_speed_=plan_.kmh/3.6f;last_motion_=now;retries_=0;}}
        float desired=plan_.kmh/3.6f;
        if(plan_.mode!=Mode::Cruise&&distance(s.position,target_)<80.f)desired=std::min(desired,40.f/3.6f);
        if(std::abs(desired-applied_speed_)>.1f){if(!p.speed(s,desired)){stop(p,s,"Speed adjustment failed");return;}applied_speed_=desired;}
        if(std::isfinite(s.speed)&&s.speed>1.f){last_motion_=now;retries_=0;}

        if(now-last_motion_>=std::chrono::seconds(45)){
            if(retries_>=3||!p.start(s,plan_,target_)){stop(p,s,"Auto Drive stopped: no progress");return;}
            ++retries_;last_motion_=now;applied_speed_=plan_.kmh/3.6f;st_.message="AI drive task retried";
        }
    }
};
}

#pragma once
#include "read_only.hpp"
#include <algorithm>
#include <limits>

namespace aurora::vi_teleport {
using native::Guid;
using native::Vec3;
using native::Invoker;
inline constexpr std::array required{
    native::Anchor{"SET_ENTITY_COORDS",0xF9F5FD94F97BC258ULL,0x3C13760},
    native::Anchor{"FREEZE_ENTITY_POSITION",0x294E68AB82610485ULL,0x3C08A00},
    native::Anchor{"_IS_ENTITY_FROZEN",0xA848BFF0F7C2B682ULL,0x3C0DE10},
    native::Anchor{"REQUEST_COLLISION_AT_COORD",0x9D5FCC36F5C8DF0EULL,0x4469E80},
    native::Anchor{"HAS_COLLISION_LOADED_AROUND_ENTITY",0xAD4630A3414E9FF6ULL,0x3C0CE60},
    native::Anchor{"GET_GROUND_Z_AND_NORMAL_FOR_3D_COORD",0x9CE61954D5D63565ULL,0x3E85910},
    native::Anchor{"GET_WATER_HEIGHT_NO_WAVES",0x5D9D3FC0230C96F5ULL,0x4A87930},
    native::Anchor{"SET_ENTITY_VELOCITY",0x91692E90E3664484ULL,0x3C14F10},
    native::Anchor{"IS_WAYPOINT_ACTIVE",0x3954A11BDFD4E440ULL,0x44C0DE0},
    native::Anchor{"_GET_WAYPOINT_COORDS",0x3C0878C4D64CF2F8ULL,0x44BE440},
    native::Anchor{"GET_VEHICLE_PED_IS_USING",0xE5D157829F6B52FEULL,0x04BF5050},
    native::Anchor{"DOES_ENTITY_EXIST",0xD1F0E9882BD42914ULL,0x03C07510},
    native::Anchor{"GET_PED_IN_VEHICLE_SEAT",0x8F49AC9944BF22DDULL,0x04A85110}
};
constexpr bool same_guid(Guid a,Guid b) noexcept {return a.low==b.low&&a.high==b.high;}
struct Mover {
    Guid ped{}, entity{};
    bool vehicle=false;
    explicit operator bool() const noexcept {return native::valid_ped(ped)&&native::valid_ped(entity);}
};
inline bool same_mover(Mover a,Mover b) noexcept {
    return a&&b&&same_guid(a.ped,b.ped)&&same_guid(a.entity,b.entity)&&a.vehicle==b.vehicle;
}
template<class API> Mover select_mover(API& api,Guid ped,bool in_vehicle) {
    if(!native::valid_ped(ped))return {};
    if(!in_vehicle)return {ped,ped,false};
    auto v=api.vehicle(ped);
    if(!v||!native::valid_ped(v.value)||same_guid(v.value,ped))return {};
    auto exists=api.exists(v.value);if(!exists||!exists.value)return {};
    auto driver=api.driver(v.value);if(!driver||!same_guid(driver.value,ped))return {};
    return {ped,v.value,true};
}
inline bool valid(Vec3 p) noexcept {return native::valid_coords(p)&&std::abs(p.x)<=20000&&std::abs(p.y)<=20000&&std::abs(p.z)<=3000;}
inline bool near(Vec3 a,Vec3 b) noexcept {return std::abs(a.x-b.x)<=.5f&&std::abs(a.y-b.y)<=.5f&&std::abs(a.z-b.z)<=.5f;}

struct Port {
    Invoker& inv;
    native::Result<Guid> vehicle(Guid ped) {return inv.invoke<Guid>(required[10].hash,ped,false);}
    native::Result<bool> exists(Guid e) {return inv.invoke<bool>(required[11].hash,e);}
    native::Result<Guid> driver(Guid e) {return inv.invoke<Guid>(required[12].hash,e,-1);}
    native::Result<bool> frozen(Guid e) {return inv.invoke<bool>(required[2].hash,e);}
    bool freeze(Guid e,bool b) {return bool(inv.invoke<void>(required[1].hash,e,b));}
    bool move(Guid e,Vec3 p) {return bool(inv.invoke<void>(required[0].hash,e,p,false,false,false,false,-1.f));}
    bool request(Vec3 p) {return bool(inv.invoke<void>(required[3].hash,p));}
    native::Result<bool> loaded(Guid e) {return inv.invoke<bool>(required[4].hash,e);}
    native::Result<Vec3> position(Guid e) {return inv.invoke<Vec3>(native::anchors[4].hash,e,true);}
    bool ground(Vec3 p,float& z) {
        Vec3 out{}, normal{}; p.z=1000.f;
        auto r=inv.invoke<bool>(required[5].hash,p,native::ptr(&out),native::ptr(&normal));
        if(!r||!r.value||!std::isfinite(out.x)||std::abs(out.x)>3000)return false;
        z=out.x;return true;
    }
    bool water(Vec3 p,float ground,float& z) {
        for(float ref:{ground+3.f,std::max(ground,0.f)+40.f}) {
            p.z=ref;Vec3 out{};auto r=inv.invoke<bool>(required[6].hash,p,native::ptr(&out));
            if(r&&r.value&&std::isfinite(out.x)&&out.x>ground+.3f&&out.x<ground+80.f&&out.x>-20.f&&out.x<300.f){z=out.x;return true;}
        }return false;
    }
    bool stop(Guid e) {return bool(inv.invoke<void>(required[7].hash,e,Vec3{}));}
    native::Result<Vec3> waypoint() {
        auto a=inv.invoke<bool>(required[8].hash);if(!a||!a.value)return {};
        return inv.invoke<Vec3>(required[9].hash);
    }
};
enum class Mode { Exact, Ground };
enum class Stage { Idle, Exact, Search, Settle, Watch, Recover };
struct Outcome { bool done=false,ok=false;const char* message="teleport pending"; };
class Controller {
    Stage stage_=Stage::Idle;
    Guid owner_{};Vec3 home_{},target_{},landing_{};
    bool was_frozen_=false, undo_=false, ground_mode_=false, vehicle_=false;
    unsigned rescues_=0;
    uint64_t start_=0, phase_=0, stable_=0;
    float surface_=0.f, floor_=0.f;
    const char* recovery_message_="teleport failed; returned to origin";
    struct Step {float height;unsigned ms;};
    static constexpr Step steps_[]={{40,1400},{140,700},{8,700},{280,600},{450,600},{650,600},{850,600}};
    static float height(uint64_t age) noexcept {age%=5200;for(auto s:steps_){if(age<s.ms)return s.height;age-=s.ms;}return 40;}
    template<class API> bool hold_at(API& api,Vec3 p) {return api.request(p)&&api.move(owner_,p);}
    template<class API> bool release(API& api) {const bool stopped=api.stop(owner_);const bool restored=api.freeze(owner_,was_frozen_);return stopped&&restored;}
    Outcome finish(bool ok,const char* msg){stage_=Stage::Idle;return {true,ok,msg};}
    template<class API> Outcome recover(API& api,uint64_t now,const char* why) {
        recovery_message_=why;stage_=Stage::Recover;phase_=now;
        if(!api.freeze(owner_,true)||!hold_at(api,home_)){release(api);return finish(false,"teleport recovery failed; check character position and freeze");}
        return {};
    }
public:
    bool active() const noexcept{return stage_!=Stage::Idle;}
    bool undo() const noexcept{return undo_;}


    template<class API> Outcome cancel(API& api) {
        if(!active())return {};
        if(stage_!=Stage::Watch){
            auto exists=api.exists(owner_);
            if(!exists||!exists.value||!api.freeze(owner_,was_frozen_))
                return finish(false,"teleport cancelled; original freeze restoration unconfirmed");
        }
        return finish(false,"teleport cancelled: player, vehicle or driver changed");
    }
    Vec3 origin() const noexcept{return home_;}
    template<class API> bool begin(API& api,Guid e,Vec3 from,Vec3 to,Mode mode,bool undo,uint64_t now,bool vehicle=false) {
        if(active()||!native::valid_ped(e)||!valid(from)||!valid(to))return false;
        auto f=api.frozen(e);if(!f)return false;
        owner_=e;home_=from;target_=to;landing_=to;was_frozen_=f.value;undo_=undo;rescues_=0;start_=phase_=stable_=now;ground_mode_=mode==Mode::Ground;vehicle_=vehicle;
        if(!api.freeze(owner_,true))return false;
        stage_=ground_mode_?Stage::Search:Stage::Exact;return true;
    }
    template<class API> Outcome tick(API& api,Guid e,bool usable,uint64_t now) {
        if(!active())return {};
        if(!same_guid(e,owner_))return cancel(api);
        if(!usable)return cancel(api);
        if(now<phase_)return cancel(api);
        auto age=now-phase_;
        if(stage_==Stage::Recover){
            if(!hold_at(api,home_)){release(api);return finish(false,"return to origin failed");}
            auto loaded=api.loaded(owner_);auto pos=api.position(owner_);
            if(age>=250&&loaded&&loaded.value&&pos&&near(pos.value,home_)){const bool ok=release(api);return finish(false,ok?recovery_message_:"origin restored; freeze restoration failed");}
            if(age>=3000){release(api);return finish(false,"return attempted; origin collision not confirmed");}return {};
        }
        if(stage_==Stage::Exact){
            if(!hold_at(api,landing_))return recover(api,now,"exact teleport failed; origin restored");
            auto loaded=api.loaded(owner_);auto pos=api.position(owner_);
            if(age>=250&&loaded&&loaded.value&&pos&&near(pos.value,landing_)){
                if(!release(api))return finish(false,"position reached; freeze restoration failed");
                if(ground_mode_){stage_=Stage::Watch;phase_=now;return {};}
                return finish(true,"exact XYZ arrival verified; normal physics resumed");
            }
            if(age>=3000){


                if(!ground_mode_&&pos&&near(pos.value,landing_)){
                    if(!release(api))return finish(false,"exact position reached; freeze restoration failed");
                    return finish(true,"exact XYZ verified; destination collision unconfirmed; normal physics resumed");
                }
                return recover(api,now,"destination collision or exact position unconfirmed; origin restored");
            }return {};
        }
        if(stage_==Stage::Search){
            Vec3 at=target_;at.z=(target_.z>1&&age<700)?target_.z+30:height(age);
            if(!hold_at(api,at))return recover(api,now,"ground search failed; origin restored");
            float g;
            if(api.ground(at,g)){surface_=g;stage_=Stage::Settle;phase_=stable_=now;return {};}
            if(age>=10000){float w;if(!vehicle_&&api.water(at,-30.f,w)){surface_=w;landing_={target_.x,target_.y,w+.5f,0};floor_=-40;stage_=Stage::Exact;phase_=now;return {};}
                return recover(api,now,"ground not found; origin restored");}return {};
        }
        if(stage_==Stage::Settle){
            Vec3 at={target_.x,target_.y,surface_+(vehicle_?1.5f:1.f),0};
            if(!hold_at(api,at))return recover(api,now,"landing failed; origin restored");
            float g;if(api.ground(at,g)&&std::abs(g-surface_)>.3f){surface_=g;stable_=now;}
            auto loaded=api.loaded(owner_);
            if(now-stable_>=200&&loaded&&loaded.value){float w;bool wet=api.water(at,surface_,w);if(vehicle_&&wet)return recover(api,now,"road vehicle destination underwater; origin restored");landing_={target_.x,target_.y,wet?w+.5f:surface_+(vehicle_?1.5f:1.f),0};floor_=wet?std::min(w,surface_)-10:surface_-4;stage_=Stage::Exact;phase_=now;return {};}
            if(age>=1500)return recover(api,now,"ground collision did not stabilise; origin restored");return {};
        }
        if(stage_==Stage::Watch){
            auto pos=api.position(owner_);
            if(!pos)return finish(false,"landing readback failed");
            if(pos.value.z<floor_&&std::abs(pos.value.x-landing_.x)<10&&std::abs(pos.value.y-landing_.y)<10){
                if(rescues_++>=2)return recover(api,now,"landing repeatedly failed; origin restored");
                if(!api.freeze(owner_,true))return finish(false,"landing rescue freeze failed");stage_=Stage::Exact;phase_=now;return {};
            }
            if(age>=2500)return finish(true,"ground landing verified");
        }return {};
    }
};
}

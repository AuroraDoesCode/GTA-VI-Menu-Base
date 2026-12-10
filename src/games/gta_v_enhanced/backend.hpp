#pragma once
#include "game_api.hpp"
#include <algorithm>
#include <array>
#include <bit>
#include <chrono>
#include <cmath>
#include <initializer_list>
#include <mutex>
#include <optional>
#include <string_view>

namespace aurora::enhanced {
// GTA V original native identifiers, mapped to Enhanced handlers by the local provider.
// Never use the VI invoker, offsets, GUIDs, or catalogs in this backend.
namespace hash {
inline constexpr uint64_t network_game=0x10FAB35428CCC9D7, network_session=0xD83C2B94E7508980,
    network_in_session=0xCA97246103B63917, network_started=0x9DE624D2FC4B603F,
    switching=0xD9D2CFFF49FAB35F, player_id=0x4F8644AF03D0E0D6, playing=0x5E9564D8246B909A,
    ped_id=0xD80958FC74E988A6, exists=0x7239B21A38F536BA, is_player=0x12534C348C6CB68B,
    dead=0x5F9532F3B5CC2551, health=0xEEF059FAD016D209, max_health=0x15D757606D170C3C,
    coords=0x3FEF770D40960D5A, heading=0xE83D4F9BA2A38914, model=0x9F47B058362C84B5,
    visible=0x47D6F43D77935C75, wanted=0xE28E54788CE8F12D, invincible=0xB721981B2B939E07,
    frame=0xFC8202EFC642E6F2, timer=0x9CD27B0045628463, hour=0x25223CA6B4D20B7F,
    minute=0x13D2B8ADD79640F2, in_vehicle=0x997ABD671D25CA0B, vehicle=0x9A9112A0FE9A4713,
    is_vehicle=0x6AC7003FA6E5575E, driver=0xBB40DD2270B65366, speed=0xD5037BA82E12416F,
    engine=0xC45D23BAF168AAB8, body=0xF271147EB7B40F12, dirt=0x8F17BC8BA08DA62B,
    set_health=0x6B76DC1F3AE6E6A3, set_visible=0xEA1C610A04DB6BBB, set_invincible=0x239528EACDC3E7DE,
    clear_wanted=0xB302540597885499, set_heading=0x8E2530AA8ADA980E, fix=0x115722B1B9C14C1C,
    set_dirt=0x79D3B596FE44EE8B, set_clock=0x47C3B5848C3E45D8;
}
using Cells=std::array<uint64_t,3>;
class NativePort {
public:
    virtual ~NativePort()=default;
    virtual uint64_t registered_count() const noexcept { return 0; }
    // Called solely by the provider's script callback. Copy return cells before the next call.
    virtual std::optional<Cells> invoke(uint64_t, std::initializer_list<uint64_t>, unsigned result_cells=1) noexcept=0;
};
inline uint64_t float_cell(float v) noexcept { return std::bit_cast<uint32_t>(v); }
inline float as_float(uint64_t v) noexcept { return std::bit_cast<float>(static_cast<uint32_t>(v)); }
inline int32_t as_int(uint64_t v) noexcept { return std::bit_cast<int32_t>(static_cast<uint32_t>(v)); }
inline uint64_t int_cell(int32_t v) noexcept { return static_cast<uint32_t>(v); }
inline std::optional<int32_t> integer(NativePort& n,uint64_t h,std::initializer_list<uint64_t> a={}) noexcept {
    const auto r=n.invoke(h,a); if(!r) return {}; return as_int((*r)[0]);
}
inline std::optional<float> real(NativePort& n,uint64_t h,std::initializer_list<uint64_t> a={}) noexcept {
    const auto r=n.invoke(h,a); if(!r) return {}; const float f=as_float((*r)[0]); if(!std::isfinite(f)) return {}; return f;
}
inline bool yes(NativePort& n,uint64_t h,std::initializer_list<uint64_t> a={}) noexcept { return integer(n,h,a)==1; }
inline bool no(NativePort& n,uint64_t h,std::initializer_list<uint64_t> a={}) noexcept { return integer(n,h,a)==0; }
inline bool story_mode(NativePort& n) noexcept {
    return no(n,hash::network_game) && no(n,hash::network_session) && no(n,hash::network_in_session) && no(n,hash::network_started);
}
enum class Mode { Off, ReadOnly, Player, Vehicle };
inline Mode parse_mode(std::string_view m) noexcept {
    if(m=="native-readonly") return Mode::ReadOnly;
    if(m=="native-player") return Mode::Player;
    if(m=="native-vehicle") return Mode::Vehicle;
    return Mode::Off;
}
inline bool writes(Mode m) noexcept { return m==Mode::Player || m==Mode::Vehicle; }
inline bool valid(PlayerAction a,const GameSnapshot& s) noexcept {
    if(!s.player_valid || !s.writes_enabled) return false;
    switch(a.kind) {
    case ActionKind::Heal: case ActionKind::God: case ActionKind::Visible: case ActionKind::ClearWanted: return true;
    case ActionKind::HealthPercent: return std::isfinite(a.x)&&a.x>=1&&a.x<=100;
    case ActionKind::Heading: return !s.in_vehicle&&std::isfinite(a.x)&&a.x>=0&&a.x<=360;
    case ActionKind::SetClock: return s.clock_valid&&std::isfinite(a.x)&&std::isfinite(a.y)&&a.x>=0&&a.x<=23&&a.y>=0&&a.y<=59&&std::floor(a.x)==a.x&&std::floor(a.y)==a.y;
    default: return false;
    }
}
inline bool valid(VehicleAction a,const GameSnapshot& s) noexcept {
    if(!s.vehicle_valid||!s.vehicle_controls) return false;
    switch(a.kind) {
    case VehicleKind::Repair: case VehicleKind::Wash: return true;
    case VehicleKind::Dirt: return std::isfinite(a.value)&&a.value>=0&&a.value<=15;
    default: return false;
    }
}
struct Sample { GameSnapshot state{}; int32_t player=-1; };
inline Sample sample(NativePort& n,Mode m) noexcept {
    Sample out; auto& s=out.state; s.native_count=n.registered_count();
    s.status="Waiting for a valid offline story-mode player";
    if(!story_mode(n)) {s.status="Online or session state unknown: gameplay blocked"; return out;}
    if(!no(n,hash::switching)) return out;
    const auto player=integer(n,hash::player_id), ped=integer(n,hash::ped_id);
    if(!player||*player<0||*player>31||!ped||!*ped||!yes(n,hash::playing,{int_cell(*player)})||!yes(n,hash::exists,{int_cell(*ped)})||!yes(n,hash::is_player,{int_cell(*ped)})||!no(n,hash::dead,{int_cell(*ped),0})) return out;
    const uint64_t p=int_cell(*ped), id=int_cell(*player);
    const auto hp=integer(n,hash::health,{p}), max=integer(n,hash::max_health,{p}), mdl=integer(n,hash::model,{p}), wanted=integer(n,hash::wanted,{id});
    const auto frame=integer(n,hash::frame), timer=integer(n,hash::timer), vis=integer(n,hash::visible,{p}), inv=integer(n,hash::invincible,{id}), riding=integer(n,hash::in_vehicle,{p,0});
    const auto pos=n.invoke(hash::coords,{p,1},3); const auto head=real(n,hash::heading,{p});
    if(!hp||!max||*hp<=0||*max<=0||*hp>*max||*max>65535||!mdl||!*mdl||!wanted||*wanted<0||*wanted>5||!frame||!timer||!vis||(*vis!=0&&*vis!=1)||!inv||(*inv!=0&&*inv!=1)||!riding||(*riding!=0&&*riding!=1)||!pos||!head) return out;
    const float x=as_float((*pos)[0]),y=as_float((*pos)[1]),z=as_float((*pos)[2]);
    if(!std::isfinite(x)||!std::isfinite(y)||!std::isfinite(z)||std::abs(x)>100000||std::abs(y)>100000||std::abs(z)>100000||*head<0||*head>360) return out;
    out.player=*player; s.ped_low=p; s.health=*hp; s.max_health=*max; s.model=static_cast<uint32_t>(*mdl); s.wanted=*wanted; s.frame=*frame; s.timer_ms=*timer;
    s.x=x;s.y=y;s.z=z;s.heading=*head;s.visible=*vis!=0;s.god_requested=*inv!=0;s.in_vehicle=*riding!=0;
    const auto h=integer(n,hash::hour),mi=integer(n,hash::minute);
    if(h&&mi&&*h>=0&&*h<=23&&*mi>=0&&*mi<=59){s.clock_valid=true;s.clock_hour=*h;s.clock_minute=*mi;}
    if(s.in_vehicle) {
        const auto v=integer(n,hash::vehicle,{p,0});
        if(v&&*v&&yes(n,hash::exists,{int_cell(*v)})&&yes(n,hash::is_vehicle,{int_cell(*v)})){
            const auto handle=int_cell(*v);const auto vm=integer(n,hash::model,{handle});
            const auto sp=real(n,hash::speed,{handle}),eng=real(n,hash::engine,{handle}),body=real(n,hash::body,{handle});
            if(vm&&*vm&&sp&&*sp>=0&&eng&&body){
                s.vehicle_low=handle;s.vehicle_model=static_cast<uint32_t>(*vm);s.vehicle_speed=*sp;s.engine_health=*eng;s.body_health=*body;s.vehicle_valid=true;
                s.vehicle_controls=m==Mode::Vehicle&&integer(n,hash::driver,{handle,int_cell(-1),0})==*ped;
            }
        }
    }
    s.player_valid=s.result_valid=s.extras_valid=s.calls_enabled=true;s.writes_enabled=writes(m);
    
    s.status=s.writes_enabled?"Enhanced: offline player ready":"Enhanced: read-only player ready";
    return out;
}
// Return true only for a successful native dispatch plus a matching immediate readback.
inline bool execute(NativePort& n,PlayerAction a,const Sample& sample) noexcept {
    const auto& s=sample.state; const uint64_t p=s.ped_low,id=int_cell(sample.player);
    if(!valid(a,s)||!story_mode(n)||integer(n,hash::ped_id)!=as_int(p)||integer(n,hash::player_id)!=sample.player||!yes(n,hash::exists,{p})||!no(n,hash::dead,{p,0})||!no(n,hash::switching))return false;
    switch(a.kind){
    case ActionKind::Heal: case ActionKind::HealthPercent:{
        const int target=a.kind==ActionKind::Heal?s.max_health:std::clamp(int(std::lround(s.max_health*a.x/100.f)),std::min(101,s.max_health),s.max_health);
        // Enhanced metadata specifies entity, health, instigator, weaponType.
        return n.invoke(hash::set_health,{p,int_cell(target),0,0})&&integer(n,hash::health,{p})==target;
    }
    case ActionKind::God:return n.invoke(hash::set_invincible,{id,a.on})&&integer(n,hash::invincible,{id})==int(a.on);
    case ActionKind::Visible:return n.invoke(hash::set_visible,{p,a.on,0})&&integer(n,hash::visible,{p})==int(a.on);
    case ActionKind::ClearWanted:return n.invoke(hash::clear_wanted,{id})&&integer(n,hash::wanted,{id})==0;
    case ActionKind::Heading:{if(!n.invoke(hash::set_heading,{p,float_cell(a.x)}))return false;const auto h=real(n,hash::heading,{p});return h&&std::abs(std::remainder(*h-a.x,360.f))<2.f;}
    case ActionKind::SetClock:return n.invoke(hash::set_clock,{int_cell(int(a.x)),int_cell(int(a.y)),0})&&integer(n,hash::hour)==int(a.x)&&integer(n,hash::minute)==int(a.y);
    default:return false;
    }
}
inline bool execute(NativePort& n,VehicleAction a,const Sample& sample) noexcept {
    const auto& s=sample.state;const auto p=s.ped_low,v=s.vehicle_low;
    if(!valid(a,s)||!story_mode(n)||integer(n,hash::ped_id)!=as_int(p)||!no(n,hash::switching)||integer(n,hash::vehicle,{p,0})!=as_int(v)||integer(n,hash::driver,{v,int_cell(-1),0})!=as_int(p)||!yes(n,hash::exists,{v}))return false;
    if(a.kind==VehicleKind::Repair){if(!n.invoke(hash::fix,{v}))return false;const auto e=real(n,hash::engine,{v}),b=real(n,hash::body,{v});return e&&b&&*e>=999&&*b>=999;}
    const float target=a.kind==VehicleKind::Wash?0.f:a.value;
    if(!n.invoke(hash::set_dirt,{v,float_cell(target)}))return false;const auto d=real(n,hash::dirt,{v});return d&&std::abs(*d-target)<.1f;
}
class Backend final:public GamePort {
    using Clock=std::chrono::steady_clock;
    struct Request {bool vehicle=false;PlayerAction p{};VehicleAction v{};uint64_t ped=0,car=0,model=0,vehicle_model=0;int32_t player=-1;Clock::time_point time{};};
    mutable std::mutex mutex_; Mode mode_=Mode::Off; bool attached_=false,stopped_=false;
    GameSnapshot state_{}; int32_t player_=-1; Clock::time_point time_{};
    std::array<Request,32> queue_{};std::size_t size_=0;uint64_t ticks_=0,done_=0,failed_=0,vdone_=0,vfailed_=0;
    const char* action_status_="No Enhanced action",*vehicle_status_="No Enhanced vehicle action";
    void fail(bool vehicle,const char* reason) noexcept {if(vehicle){++vfailed_;vehicle_status_=reason;}else{++failed_;action_status_=reason;}}
    void discard(const char* why) noexcept {for(std::size_t i=0;i<size_;++i)fail(queue_[i].vehicle,why);size_=0;}
    bool fresh() const noexcept{return state_.player_valid&&Clock::now()-time_<=std::chrono::milliseconds(500);}
public:
    GameIdentity identity() const noexcept override{std::lock_guard l(mutex_);return {GameTarget::GtaVEnhanced,attached_?BackendKind::Native:BackendKind::Preview};}
    void start(bool attached,Mode mode, const char* reason=nullptr) noexcept {
        std::lock_guard l(mutex_);if(stopped_)return;
        discard("Provider configuration reset");
        attached_=attached;mode_=attached?mode:Mode::Off;
        state_={};player_=-1;time_={};
        state_.status=reason?reason:!attached?"Enhanced native provider unavailable; UI/SDK only":mode==Mode::Off?"Enhanced gameplay disabled by configuration":"Waiting for validated Enhanced story script";
    }
    void waiting(const char* reason) noexcept {
        std::lock_guard l(mutex_);if(stopped_||mode_==Mode::Off)return;
        discard("Provider waiting");state_={};state_.status=reason;player_=-1;time_={};
    }
    void stop(const char* reason="Enhanced backend stopped by host") noexcept{
        std::lock_guard l(mutex_);if(stopped_)return;stopped_=true;attached_=false;mode_=Mode::Off;
        discard("Stopped before execution");state_={};state_.status=reason;player_=-1;time_={};
    }
    GameSnapshot snapshot() const noexcept override{
        std::lock_guard l(mutex_);auto s=state_;if(s.player_valid&&!fresh()){s={};s.status="Enhanced script sample stale";}
        if(time_!=Clock::time_point{})s.sample_age_ms=std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now()-time_).count();
        s.ticks=ticks_;s.action_completed=done_;s.action_failed=failed_;s.vehicle_completed=vdone_;s.vehicle_failed=vfailed_;s.action_status=action_status_;s.vehicle_status=vehicle_status_;return s;
    }
    bool request_mission_hash() noexcept override{return false;}
    bool request_player_action(PlayerAction a) noexcept override{
        std::lock_guard l(mutex_);if(!fresh()||!valid(a,state_)||size_==queue_.size())return false;
        queue_[size_++]={false,a,{},state_.ped_low,0,state_.model,0,player_,Clock::now()};return true;
    }
    bool request_vehicle_action(VehicleAction a) noexcept override{
        std::lock_guard l(mutex_);if(!fresh()||!valid(a,state_)||size_==queue_.size())return false;
        queue_[size_++]={true,{},a,state_.ped_low,state_.vehicle_low,state_.model,state_.vehicle_model,player_,Clock::now()};return true;
    }
    // One bounded request per script tick. Native calls never run on the renderer or Lua thread.
    void tick(NativePort& n) noexcept {
        Mode mode;{std::lock_guard l(mutex_);mode=mode_;}if(mode==Mode::Off)return;
        auto next=sample(n,mode);Request req;bool run=false;
        {std::lock_guard l(mutex_);if(mode_!=mode||stopped_)return;++ticks_;
            if(!next.state.player_valid)discard("Offline player unavailable");
            else if(state_.ped_low!=next.state.ped_low||state_.model!=next.state.model||player_!=next.player)discard("Player identity changed");
            if(size_){req=queue_[0];for(std::size_t i=1;i<size_;++i)queue_[i-1]=queue_[i];--size_;
                run=Clock::now()-req.time<=std::chrono::milliseconds(500)&&req.ped==next.state.ped_low&&req.model==next.state.model&&req.player==next.player&&(!req.vehicle||(req.car==next.state.vehicle_low&&req.vehicle_model==next.state.vehicle_model));
                if(!run)fail(req.vehicle,"Expired or changed target");}
            state_=next.state;player_=next.player;time_=Clock::now();
        }
        if(!run)return;
        {std::lock_guard l(mutex_);if(stopped_||mode_!=mode){fail(req.vehicle,"Stopped before dispatch");return;}
        const bool ok=req.vehicle?execute(n,req.v,next):execute(n,req.p,next);
        if(ok){if(req.vehicle){++vdone_;vehicle_status_="Enhanced vehicle readback matched";}else{++done_;action_status_="Enhanced action readback matched";}}else fail(req.vehicle,"Action refused or readback not matched");}
    }
};
} // namespace aurora::enhanced

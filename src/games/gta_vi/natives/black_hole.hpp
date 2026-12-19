#pragma once
#include "core/game_api.hpp"
#include "core/singularity.hpp"
#include "core/earthquake.hpp"
#include "core/native_invoker.hpp"
#include <array>
#include <chrono>
#include <limits>



namespace aurora::vi_black_hole {
using native::Guid; using native::Invoker; using native::Hash;
using black_hole::Vec3; using black_hole::Settings; using black_hole::Operation;
using Clock=std::chrono::steady_clock;
namespace h {
inline constexpr Hash peds=0x8173B594DC070A03ULL,vehicles=0x05DEF27D30079634ULL,
exists=0xD1F0E9882BD42914ULL,ped=0xD225B15A307E896EULL,vehicle=0xA03313B33C26950BULL,
mission=0xB24B442EEC7E6F09ULL,attached=0x40A63F48119529C5ULL,dead=0x18AFB44582A4E077ULL,
player=0x73934974EDACB3CBULL,group=0x2B53008BA76E353AULL,in_vehicle=0xE2DA35F466854298ULL,
driver=0x8F49AC9944BF22DDULL,passengers=0x8832864DA60C0E9AULL,own_vehicle=0xE5D157829F6B52FEULL,
coords=0x6C660BB25792A0F9ULL,velocity=0x91692E90E3664484ULL,claim=0xF7D1A79123E63D77ULL,erase=0x42E65B68B32C7387ULL,release=0xE9D4698BB68E2D07ULL,
cam=0xF467A691A6ACDFDFULL,rot=0xA7D6A859FDAD2D4AULL,ground=0x9CE61954D5D63565ULL,
ray=0x5CE1AA79C886F927ULL,ray_result=0xAEF704E212175383ULL,project=0x3374F13934AF2850ULL,light=0xF206D80B2D261FB3ULL,
fx_start=0x98DF1D7AC33CD18CULL,fx_once=0xAEF262DAD70A4BA1ULL,fx_stop=0xF774ECC4DD68F0C5ULL,
fx_remove=0x863676D6BA6A670AULL,fx_exists=0x9E1770D5622A500AULL,fx_move=0x36B017C42C5B56A0ULL,
fx_use=0x3DCB22ED5EF24F80ULL,fx_loaded=0x6EC70A299A448D0DULL,fx_request=0x43F2B1700D4DCAC4ULL,meteor=0x6256DACF8290A709ULL,explode=0x13A896288A231261ULL,entity_model=0x6DEF2C9A2589560CULL,
ragdoll_state=0xA7E3A4AAB81B1688ULL,impulse=0xCCC0F63B0EA170A2ULL,
quake_airborne=0xB68DFF497791C813ULL,quake_shake=0xAFADFAD6264CE4B9ULL,
set_health=0x742054EA53D89812ULL,set_engine=0x74B9AB107423A466ULL,attached_to=0x75A99B7EA928EC77ULL,last_vehicle=0xF4F4E615D069188DULL,vehicle_blip=0x4292902F92D3BE57ULL;
}
inline constexpr std::array required{h::peds,h::vehicles,h::exists,h::ped,h::vehicle,h::mission,h::attached,h::dead,h::player,h::group,h::in_vehicle,h::driver,h::passengers,h::own_vehicle,h::coords,h::velocity,h::claim,h::erase,h::release,h::cam,h::rot,h::ground,h::ray,h::ray_result,h::project,h::light,h::fx_start,h::fx_once,h::fx_stop,h::fx_remove,h::fx_exists,h::fx_move,h::fx_use,h::fx_loaded,h::fx_request,h::meteor,h::explode,h::entity_model,h::set_health,h::set_engine,h::attached_to,h::last_vehicle,h::vehicle_blip,h::ragdoll_state,h::impulse,h::quake_airborne,h::quake_shake};
inline bool equal(Guid a,Guid b) noexcept{return a.low==b.low&&a.high==b.high;}
inline bool valid(Guid a) noexcept{return a.low||a.high;}
inline Vec3 vec(native::Vec3 a) noexcept{return {a.x,a.y,a.z};}
inline native::Vec3 nv(Vec3 a) noexcept{return {a.x,a.y,a.z,0};}
template<class Read> bool copy_entities(uint64_t address,std::array<Guid,512>& refs,size_t& count,Read&& read) noexcept {
    count=0; if(!address||address<0x10000||address>UINT64_MAX-0x28-refs.size()*sizeof(Guid))return false;
    uint64_t n=0;
    if(!read(address+0x10,&n,sizeof(n))||n>refs.size())return false;
    if(n&&!read(address+0x28,refs.data(),static_cast<size_t>(n)*sizeof(Guid)))return false;
    count=static_cast<size_t>(n);return true;
}
class Controller {
    black_hole::Status status_{};Settings settings_{};black_hole::Emitters emitters_{};std::optional<black_hole::Request> pending_;
    Guid owner_{};uint32_t model_=0;Clock::time_point queued_{},scan_{},effect_start_{},last_fx_tick_{};uint32_t meteor_serial_=0;
    int frame_=std::numeric_limits<int>::min();
    using EntityKind=black_hole::EntityKind;using Target=black_hole::Candidate<Guid>;std::array<Target,64> targets_{};size_t count_=0;
    black_hole::FairSelection<Guid,64> selection_{};black_hole::CapturePool<Guid,64> captures_{};black_hole::TornadoCooldown<Guid> ejected_{},ped_kicks_{};earthquake::State<Guid> quake_{};bool fx_rebuild_=false;std::array<size_t,2> scan_cursor_{};
    struct Wreck{Guid id{};uint32_t model=0;Clock::time_point due{};bool cleanup=false;};
    std::array<Wreck,48> wrecks_{};
    bool tracked(Guid id) const noexcept {for(auto& w:wrecks_)if(equal(w.id,id))return true;return false;}
    void count_wrecks() noexcept {status_.queued_wrecks=0;for(auto& w:wrecks_)if(valid(w.id)&&w.cleanup)++status_.queued_wrecks;}
    bool erase(Invoker& i,Guid id,bool count=true) noexcept {auto ref=id;if(!i.invoke<void>(h::claim,id,true,false))return false;i.invoke<void>(h::erase,native::ptr(&ref));if(no(i,h::exists,id)){if(count)++status_.swallowed;return true;}ref=id;i.invoke<void>(h::release,native::ptr(&ref));return false;}
    void process_wrecks(Invoker& i,Guid self,Guid own,Clock::time_point now) noexcept {
        for(auto& w:wrecks_)if(valid(w.id)){
            if(!yes(i,h::exists,w.id)){w={};continue;}
            auto model=i.invoke<uint32_t>(h::entity_model,w.id);
            if(!model||model.value!=w.model){w={};continue;}
            if(!w.cleanup||now<w.due)continue;
            if(eligible(i,{w.id,EntityKind::Vehicle},self,own,true)&&yes(i,h::dead,w.id))erase(i,w.id);
            w.cleanup=false;
        }count_wrecks();
    }
    bool explode_vehicle(Invoker& i,Guid id,Vec3 pos,Clock::time_point now) noexcept {
        auto model=i.invoke<uint32_t>(h::entity_model,id);if(!model||!model.value)return false;
        auto slot=std::find_if(wrecks_.begin(),wrecks_.end(),[](auto& w){return !valid(w.id);});if(slot==wrecks_.end())return true;

        if(!i.invoke<void>(h::explode,id,true,false,Guid{}))return false;
        *slot={id,model.value,now+std::chrono::milliseconds(static_cast<int>(settings_.wreck_delay*1000)),black_hole::swallows(settings_)};
        ++status_.exploded;count_wrecks();
        if(settings_.extra_blast>0&&!i.invoke<void>(h::meteor,nv(pos),0,settings_.extra_blast,true,false,.4f))return false;
        return true;
    }
    void clear(const char* reason) noexcept{pending_.reset();status_.active=status_.projected=false;status_.pending=emitters_.live();status_.affected=0;captures_.reset();ejected_.reset();ped_kicks_.reset();quake_.reset();status_.fx_handles=emitters_.count();status_.fx_expected=status_.fx_moved=status_.fx_move_failures=status_.fx_readback_unknown=0;status_.fx_tick_ms=0;last_fx_tick_={};status_.fx_message=emitters_.live()?"Particles awaiting cleanup":"No visual effect active";status_.attracting=status_.crushing=status_.held=0;status_.compression=0;status_.selected={};status_.reset_scan();status_.message=reason;owner_={};model_=0;wrecks_={};status_.queued_wrecks=0;count_=0;scan_={};scan_cursor_={};frame_=std::numeric_limits<int>::min();}
    template<class... A> static bool yes(Invoker& i,Hash h,A... a) noexcept {auto r=i.invoke<bool>(h,a...);return r&&r.value;}
    template<class... A> static bool no(Invoker& i,Hash h,A... a) noexcept {auto r=i.invoke<bool>(h,a...);return r&&!r.value;}
    enum class Reason {Eligible,Protected,VehicleProtected,Unavailable};
    black_hole::VehicleProtection<Guid> personal_vehicles_{};
    bool last_vehicle_read_=false;


    Reason vehicle_protection(Invoker& i,Guid e,Guid self,Guid own) noexcept {
        if(equal(e,own)||personal_vehicles_.protected_id(e))return Reason::VehicleProtected;
        if(!last_vehicle_read_)return Reason::VehicleProtected;
        auto mission=i.invoke<bool>(h::mission,e);
        if(!mission||mission.value)return Reason::VehicleProtected;



        for(auto style:{black_hole::joaat("blip_style_personal_vehicle"),black_hole::joaat("blip_style_temporary_vehicle")}){
            auto blip=i.invoke<int>(h::vehicle_blip,e,style);
            if(!blip||(blip.value!=0&&blip.value!=-1))return Reason::VehicleProtected;
        }
        auto driver=i.invoke<Guid>(h::driver,e,-1);
        if(!driver||equal(driver.value,self))return Reason::VehicleProtected;
        if(!valid(driver.value))return settings_.mode==black_hole::Mode::BlackHole?Reason::VehicleProtected:Reason::Eligible;
        auto player=i.invoke<bool>(h::player,driver.value);
        if(!player||player.value)return Reason::VehicleProtected;
        return Reason::Eligible;
    }
    Reason eligibility(Invoker& i,Target t,Guid self,Guid own,bool allow_dead=false) noexcept {
        auto e=t.id;const bool ped=t.kind==EntityKind::Ped;
        if(t.kind==EntityKind::Prop||!valid(e)||equal(e,self)||equal(e,own)||!black_hole::affects(settings_,t.kind))return Reason::Protected;
        if(!yes(i,h::exists,e)||!yes(i,ped?h::ped:h::vehicle,e))return Reason::Unavailable;
        if(t.model){auto m=i.invoke<uint64_t>(h::entity_model,e);if(!m||m.value!=t.model)return Reason::Unavailable;}
        if(!ped){auto r=vehicle_protection(i,e,self,own);if(r!=Reason::Eligible)return r;}
        if(!black_hole::singularity(settings_)){
            if(!no(i,h::mission,e)||!no(i,h::attached,e)||(!allow_dead&&!no(i,h::dead,e)))return Reason::Protected;
            if(ped)return no(i,h::player,e)&&no(i,h::group,e,false)&&no(i,h::in_vehicle,e,false,false,false)?Reason::Eligible:Reason::Protected;
            if(settings_.mode==black_hole::Mode::BlackHole)return Reason::Eligible;
            auto d=i.invoke<Guid>(h::driver,e,-1);auto p=i.invoke<int>(h::passengers,e);return d&&p&&!valid(d.value)&&p.value==0?Reason::Eligible:Reason::Protected;
        }
        auto parent=e;
        for(unsigned depth=0;depth<8;++depth){
            auto attached=i.invoke<bool>(h::attached,parent);if(!attached)return Reason::Unavailable;
            if(!attached.value){parent={};break;}
            auto p=i.invoke<Guid>(h::attached_to,parent);if(!p||!valid(p.value)||equal(p.value,parent))return Reason::Unavailable;
            parent=p.value;if(equal(parent,self)||equal(parent,own))return Reason::Protected;
            auto vehicle=i.invoke<bool>(h::vehicle,parent);
            if(!vehicle)return Reason::Unavailable;
            if(vehicle.value&&vehicle_protection(i,parent,self,own)!=Reason::Eligible)return Reason::VehicleProtected;
        }
        if(valid(parent))return Reason::Unavailable;
        if(ped){
            auto player=i.invoke<bool>(h::player,e);if(!player)return Reason::Unavailable;if(player.value)return Reason::Protected;
            auto riding=i.invoke<Guid>(h::own_vehicle,e,false);if(!riding)return Reason::Unavailable;
            if(valid(riding.value)&&vehicle_protection(i,riding.value,self,own)!=Reason::Eligible)return Reason::VehicleProtected;
        }else{
            auto d=i.invoke<Guid>(h::driver,e,-1);if(!d)return Reason::Unavailable;if(equal(d.value,self))return Reason::Protected;
        }
        return Reason::Eligible;
    }
    bool eligible(Invoker& i,Target t,Guid self,Guid own,bool allow_dead=false) noexcept{return eligibility(i,t,self,own,allow_dead)==Reason::Eligible;}
    void rejected(Reason r) noexcept {++status_.rejected;if(r==Reason::Protected||r==Reason::VehicleProtected){++status_.protected_skips;if(r==Reason::VehicleProtected)++status_.vehicle_protection_skips;}else ++status_.unreadable_skips;}
    static std::optional<Vec3> position(Invoker& i,Target t) noexcept {auto p=i.invoke<native::Vec3>(h::coords,t.id,false);if(!p||!black_hole::finite(vec(p.value)))return {};return vec(p.value);}
    static bool steer(Invoker& i,Target t,Vec3 v) noexcept {return bool(i.invoke<void>(h::velocity,t.id,nv(v)));}
    static bool crush(Invoker& i,Target t) noexcept {
        if(t.kind==EntityKind::Ped)return bool(i.invoke<void>(h::set_health,t.id,0,Guid{},false,false));
        return t.kind==EntityKind::Vehicle&&bool(i.invoke<void>(h::set_engine,t.id,0.f));
    }
    template<class Read> bool scan(Invoker& i,Guid self,Guid own,bool ped,Read&& read,Clock::time_point now) noexcept {
        alignas(16) uint64_t out[8]{};
        auto result=ped?i.invoke<void>(h::peds,self,native::ptr(out),-1):i.invoke<void>(h::vehicles,self,native::ptr(out));
        std::array<Guid,512> refs{};size_t n=0;
        if(!result||!copy_entities(out[0],refs,n,read))return false;

        auto& cursor=scan_cursor_[ped?0:1];const size_t batch=std::min<size_t>(n,128);status_.scan_deferred+=static_cast<unsigned>(n-batch);
        for(size_t j=0;j<batch;++j){Target t{refs[(cursor+j)%n],ped?EntityKind::Ped:EntityKind::Vehicle};++status_.considered;
            if(settings_.mode==black_hole::Mode::Tornado&&ejected_.cooling(t.id,now)){++status_.rejected;++status_.cooldown_skips;continue;}
            if(captures_.contains(t.id)){++status_.rejected;++status_.held_skips;continue;}
            if(captures_.retired(t.id)){++status_.rejected;++status_.cooldown_skips;continue;}
            if(auto r=eligibility(i,t,self,own);r!=Reason::Eligible){rejected(r);continue;}
            auto p=position(i,t);if(!p){rejected(Reason::Unavailable);continue;}
            t.distance=black_hole::field_distance(settings_,status_.center,*p);
            if(t.distance>settings_.reach){++status_.rejected;++status_.range_skips;continue;}
            if(black_hole::singularity(settings_)){auto m=i.invoke<uint64_t>(h::entity_model,t.id);if(!m||!m.value){rejected(Reason::Unavailable);continue;}t.model=m.value;}
            selection_.add(t);
        }
        cursor=n?(cursor+batch)%n:0;return true;
    }
    std::optional<Vec3> place(Invoker& i,Guid self,const GameSnapshot& s) noexcept {
        if(settings_.placement==black_hole::Placement::NearPlayer)return black_hole::near_player({s.x,s.y,s.z},s.heading,settings_);
        auto from=i.invoke<native::Vec3>(h::cam);auto rot=i.invoke<native::Vec3>(h::rot,2);if(!from||!rot)return {};

        auto r=vec(rot.value),f=vec(from.value);auto d=black_hole::ahead(f,r,40,0),rad=black_hole::ahead(f,r*57.2957795f,40,0);
        if(!d||!rad)return {};
        Vec3 player{s.x,s.y,s.z+.4f};auto dp=black_hole::length(*d-player),rp=black_hole::length(*rad-player);
        if(std::abs(r.x)<=6.4f&&std::abs(r.z)<=6.4f&&rp+2<dp)r=r*57.2957795f;
        auto end=black_hole::ahead(f,r,300,0),fallback=black_hole::ahead(f,r,settings_.placement_distance,0);if(!end||!fallback)return {};
        auto ray=i.invoke<int>(h::ray,from.value,nv(*end),-1,self,7);
        if(ray&&ray.value>0){alignas(16) uint64_t hit[2]{};native::Vec3 at{},normal{};Guid entity{};
            auto res=i.invoke<int>(h::ray_result,ray.value,native::ptr(hit),native::ptr(&at),native::ptr(&normal),native::ptr(&entity),false);
            if(res&&res.value==2&&(hit[0]&0xff)&&black_hole::finite(vec(at)))return vec(at)+Vec3{0,0,black_hole::placement_height(settings_)};}
        native::Vec3 z{},normal{};auto at=*fallback;at.z=1000;
        if(yes(i,h::ground,nv(at),native::ptr(&z),native::ptr(&normal))&&std::isfinite(z.x)&&std::abs(z.x-fallback->z)<60.f)fallback->z=z.x;
        fallback->z+=black_hole::placement_height(settings_);return fallback;
    }
    void stop_fx(Invoker& i) noexcept {
        emitters_.stop([&](int id){if(no(i,h::fx_exists,id))return true;
            auto a=i.invoke<void>(h::fx_stop,id,false);auto b=i.invoke<void>(h::fx_remove,id,false);return bool(a)&&bool(b);});
        status_.pending=bool(pending_)||emitters_.live();status_.fx_handles=emitters_.count();
    }
    static constexpr auto core_asset=black_hole::joaat("core");
    bool fx_ready(Invoker& i) noexcept {
        auto loaded=i.invoke<bool>(h::fx_loaded,core_asset);
        if(loaded&&loaded.value)return true;
        const auto requested=i.invoke<void>(h::fx_request,core_asset);
        if(!requested)status_.fx_message="Particle asset request failed";
        else if(!loaded)status_.fx_message="Particle asset status unavailable";
        return false;
    }
    void visual(Invoker& i,Clock::time_point now) noexcept {
        status_.look=settings_.look;status_.mode=settings_.mode;status_.projected=false;
        const bool tornado=settings_.mode==black_hole::Mode::Tornado;
        status_.fx_tick_ms=last_fx_tick_==Clock::time_point{}?0.f:std::max(0.f,std::chrono::duration<float,std::milli>(now-last_fx_tick_).count());
        last_fx_tick_=now;status_.fx_moved=status_.fx_move_failures=status_.fx_readback_unknown=0;
        status_.fx_expected=settings_.look==black_hole::Look::Invisible?0u:tornado?19u:24u;
        if(fx_rebuild_){stop_fx(i);if(emitters_.live()){status_.fx_message="Previous emitters awaiting cleanup";return;}fx_rebuild_=false;}
        if(settings_.look==black_hole::Look::Invisible){if(emitters_.live())stop_fx(i);status_.fx_message="Invisible look selected";return;}
        status_.fx_message="Particle asset loading";
        const auto c=status_.center;const float r=settings_.core;
        if(settings_.look!=black_hole::Look::Invisible){
            if(!tornado)i.invoke<void>(h::light,nv(c),150,60,255,r*5+10,black_hole::singularity(settings_)?35.f:250.f);
            if(fx_ready(i)){emitters_.tick(settings_,c,std::max(0.f,std::chrono::duration<float>(now-effect_start_).count()),[&](const black_hole::Particle& p){
                if(!i.invoke<void>(h::fx_use,core_asset))return 0;
                auto hnd=i.invoke<int>(h::fx_start,black_hole::joaat(p.name),nv(p.position),native::Vec3{},p.scale,false,false,false,false,0);return hnd?hnd.value:0;
            },[&](int id,const black_hole::Particle& p){if(i.invoke<void>(h::fx_move,id,nv(p.position),native::Vec3{}))++status_.fx_moved;else ++status_.fx_move_failures;},
            [&](int id){auto r=i.invoke<bool>(h::fx_exists,id);if(!r){++status_.fx_readback_unknown;return true;}return r.value;},status_.compression);status_.fx_handles=emitters_.count();status_.fx_message=status_.fx_move_failures?"Particle movement request failed":status_.fx_readback_unknown?"Particle existence readback unavailable":status_.fx_handles==status_.fx_expected?"Particle handles tracked; visibility unconfirmed":status_.fx_handles?"Some particle starts did not return handles":"No particle handles returned";}
            if(!black_hole::singularity(settings_))return;
        }

    }
    template<class Read> void earthquake_tick(Invoker& i,const GameSnapshot& s,Guid self,Read& read,Clock::time_point now) noexcept {
        using black_hole::Mode;
        if(emitters_.live())stop_fx(i);
        status_.mode=Mode::Earthquake;status_.projected=false;status_.fx_expected=0;
        status_.look=settings_.quake_camera?black_hole::Look::GameEffects:black_hole::Look::Invisible;
        const Vec3 player{s.x,s.y,s.z};
        if(!black_hole::finite(player)){clear("Earthquake: player position unavailable");return;}
        if(settings_.quake_follow_player)status_.center=player;
        const float intensity=earthquake::camera_intensity(settings_,status_.center,player);
        status_.quake_camera_intensity=intensity;
        if(!settings_.quake_camera)status_.quake_camera_message="Camera shake disabled";
        else if(intensity<=0)status_.quake_camera_message="Player outside earthquake radius";
        const auto due=quake_.schedule.take(settings_,now,intensity>0);
        if(due.jolt){

            auto result=i.invoke<void>(h::quake_shake,black_hole::joaat("jolt_shake"),intensity);
            if(result){++status_.quake_camera_jolts;status_.quake_camera_message="Native camera jolt dispatched";}
            else {++status_.quake_camera_failures;status_.quake_camera_message="Native camera shake unavailable or failed";
                if(result.error==native::Error::backend_fault){clear("Earthquake camera native fault; stopped");return;}}
        }
        if(!due.pulse)return;
        ++status_.quake_pulses;status_.affected=status_.quake_peds=status_.quake_vehicles=status_.quake_airborne=status_.quake_air_unknown=status_.quake_cooldown=0;
        const auto own=i.invoke<Guid>(h::own_vehicle,self,false);
        if(!own){clear("Earthquake: player vehicle query failed");return;}
        protect_vehicle(own.value);
        const auto last=i.invoke<Guid>(h::last_vehicle);
        last_vehicle_read_=bool(last);if(last)protect_vehicle(last.value);
        count_=0;selection_.reset();status_.reset_scan();
        if((black_hole::affects(settings_,EntityKind::Ped)&&!scan(i,self,own.value,true,read,now))||
           (black_hole::affects(settings_,EntityKind::Vehicle)&&!scan(i,self,own.value,false,read,now))){clear("Earthquake: nearby entity query failed");return;}
        count_=selection_.select(targets_,status_,48);
        bool failed=false;
        for(size_t j=0;j<count_;++j){
            const auto t=targets_[j];if(!eligible(i,t,self,own.value))continue;
            if(!quake_.cooldowns.ready(t.id,now)){++status_.quake_cooldown;continue;}
            const auto p=position(i,t);if(!p)continue;
            auto impulse=earthquake::impulse(settings_,status_.center,*p,t.kind,due.serial,earthquake::seed(t.id.low,t.id.high));
            if(!impulse)continue;
            const auto air=i.invoke<bool>(h::quake_airborne,t.id);
            if(air&&air.value){++status_.quake_airborne;continue;}
            if(!air){++status_.quake_air_unknown;impulse->z=0.f;
                if(air.error==native::Error::backend_fault){clear("Earthquake air-state native fault; stopped");return;}}
            auto result=i.invoke<void>(h::impulse,t.id,1,nv(*impulse),native::Vec3{},0,false,true,true,false,true);
            if(!result){++status_.quake_force_failures;failed=true;
                if(result.error==native::Error::backend_fault){clear("Earthquake force native fault; stopped");return;}
                break;
            }
            quake_.cooldowns.record(t.id,t.kind,now);
            ++status_.affected;++status_.quake_impulses;
            if(t.kind==EntityKind::Ped)++status_.quake_peds;else ++status_.quake_vehicles;
        }
        status_.message=failed?"Earthquake: native force unavailable or failed":status_.affected?"Earthquake: native impulses dispatched":"Earthquake active: waiting for eligible ground targets";
    }

public:
    void protect_vehicle(Guid id) noexcept {personal_vehicles_.remember(id);}
    void reset() noexcept{clear("Black hole stopped");status_.available=false;}
    black_hole::Status status(bool fresh) const noexcept{auto s=status_;s.request_pending=bool(pending_);s.cleanup_pending=!s.active&&emitters_.live();s.pending=s.request_pending||s.cleanup_pending;s.available=s.available&&fresh;if(!fresh){s.projected=false;if(s.active)s.message="Session stale; field suspended";}return s;}
    bool request(black_hole::Request r,const GameSnapshot& s,bool fresh) noexcept {
        if(r.operation==Operation::Stop){clear(settings_.mode==black_hole::Mode::Earthquake||(pending_&&pending_->settings.mode==black_hole::Mode::Earthquake)?"Earthquake stopped":"Black hole stopped");return true;}
        Guid self{s.ped_low,s.ped_high};if(!fresh||!status_.available||!s.player_valid||!s.writes_enabled){status_.message="Placement unavailable: waiting for fresh gameplay";return false;}
        if(!black_hole::valid(r.settings)){status_.message="Invalid sandbox settings";return false;}
        if(r.operation!=Operation::Collapse&&r.settings.mode!=black_hole::Mode::MeteorShower&&r.settings.affects==black_hole::Affects::Props){status_.message="GTA VI prop enumeration unavailable";return false;}
        if(r.operation==Operation::Update&&
            ((r.settings.mode!=settings_.mode&&(r.settings.mode==black_hole::Mode::Tornado||settings_.mode==black_hole::Mode::Tornado||r.settings.mode==black_hole::Mode::Earthquake||settings_.mode==black_hole::Mode::Earthquake))||
             (r.settings.mode==black_hole::Mode::Earthquake&&r.settings.quake_follow_player!=settings_.quake_follow_player))){
            status_.message="Reposition field when changing Tornado or Earthquake placement";return false;
        }
        if(r.operation!=Operation::Place&&(!status_.active||!equal(owner_,self)||model_!=s.model))return false;
        if(r.operation!=Operation::Place&&r.operation!=Operation::Update&&r.operation!=Operation::Collapse)return false;
        if(pending_){status_.message="Sandbox request already queued";return false;}
        if(status_.active&&(!equal(owner_,self)||model_!=s.model)){clear("Player changed; place again after session refresh");return false;}
        pending_=r;queued_=Clock::now();status_.pending=true;status_.message="Sandbox request queued";owner_=self;model_=s.model;return true;
    }
    template<class Read> void tick(Invoker& i,const GameSnapshot& s,bool ready,Read&& read,Clock::time_point now=Clock::now()) noexcept {
        bool was=status_.available;status_.available=ready&&s.player_valid&&s.writes_enabled&&s.health>0;
        if(!status_.available){clear("Waiting for validated GTA VI gameplay and native contracts");return;}
        if(s.vehicle_valid||s.in_vehicle)protect_vehicle({s.vehicle_low,s.vehicle_high});
        Guid self{s.ped_low,s.ped_high};if((status_.active||pending_)&&(!equal(owner_,self)||model_!=s.model)){clear("Player changed; black hole stopped");return;}
        bool collapse=false;
        if(pending_){auto r=*pending_;pending_.reset();status_.pending=false;if(now-queued_>black_hole::request_timeout){clear("Black hole request expired");return;}if(r.operation!=Operation::Collapse&&(r.settings.mode!=settings_.mode||r.settings.core_behaviour!=settings_.core_behaviour||r.settings.affects!=settings_.affects||r.settings.core!=settings_.core)){captures_.reset();for(auto& w:wrecks_)w.cleanup=false;count_wrecks();}if(r.operation!=Operation::Collapse){if(settings_.mode!=r.settings.mode||black_hole::singularity(settings_)!=black_hole::singularity(r.settings)){stop_fx(i);fx_rebuild_=emitters_.live();ejected_.reset();ped_kicks_.reset();quake_.reset();effect_start_=now;last_fx_tick_={};}settings_=r.settings;}
            if(r.operation==Operation::Place){auto center=(settings_.mode==black_hole::Mode::MeteorShower||(settings_.mode==black_hole::Mode::Earthquake&&settings_.quake_follow_player))?std::optional<Vec3>{Vec3{s.x,s.y,s.z}}:place(i,self,s);if(!center){clear("Camera placement failed");return;}if(settings_.mode==black_hole::Mode::Tornado||(settings_.mode==black_hole::Mode::Earthquake&&!settings_.quake_follow_player)){
                    auto probe=nv(*center);probe.z+=100.f;native::Vec3 z{},normal{};
                    if(yes(i,h::ground,probe,native::ptr(&z),native::ptr(&normal))&&std::isfinite(z.x)&&std::abs(z.x-center->z)<60.f)center->z=z.x;
                }
                if(emitters_.live()){stop_fx(i);fx_rebuild_=emitters_.live();}effect_start_=now;last_fx_tick_={};ejected_.reset();ped_kicks_.reset();quake_.reset();status_.tornado_ejected=0;status_.reset_quake();captures_.reset();if(!status_.active){status_.swallowed=0;status_.exploded=0;status_.damage_requests=0;status_.damage_unavailable=0;status_.failed_removals=0;status_.released=0;meteor_serial_=0;}status_.active=true;++status_.applied_serial;status_.center=*center;scan_={};scan_cursor_={};frame_=std::numeric_limits<int>::min();}
            else if(r.operation==Operation::Update){++status_.applied_serial;scan_={};}else collapse=true;}
        if(!status_.active){if(emitters_.live())stop_fx(i);if(!was)status_.message="Ready to place a black hole";return;}
        if(settings_.mode==black_hole::Mode::MeteorShower){
            if(emitters_.live())stop_fx(i);
            status_.mode=settings_.mode;status_.projected=false;status_.center={s.x,s.y,s.z};
            if(collapse){clear("Meteor shower stopped");return;}
            if(now<scan_||frame_==s.frame)return;frame_=s.frame;
            scan_=now+std::chrono::milliseconds(static_cast<int>(1000.f/settings_.meteor_rate));
            auto at=black_hole::meteor_point(settings_,status_.center,meteor_serial_++);if(!at){clear("Meteor location invalid");return;}
            native::Vec3 z{},normal{},probe=nv(*at);probe.z+=100.f;
            if(yes(i,h::ground,probe,native::ptr(&z),native::ptr(&normal))&&std::isfinite(z.x)&&std::abs(z.x-at->z)<40.f)at->z=z.x;
            if(!i.invoke<void>(h::meteor,nv(*at),0,settings_.meteor_size,true,false,.4f)){clear("GTA VI meteor native unavailable or failed");return;}
            status_.affected=meteor_serial_;status_.message="Meteor shower active; explosions dispatched";return;
        }
        if(settings_.mode==black_hole::Mode::Earthquake){
            if(collapse){stop_fx(i);clear("Earthquake stopped");return;}
            if(frame_==s.frame)return;frame_=s.frame;
            earthquake_tick(i,s,self,read,now);return;
        }
        const bool singular=black_hole::singularity(settings_);
        if(singular&&collapse){stop_fx(i);clear("Singularity closed; pending consumption cancelled");return;}
        if(!collapse&&frame_==s.frame)return;frame_=s.frame;
        auto own=i.invoke<Guid>(h::own_vehicle,self,false);if(!own){clear("Player vehicle query failed");return;}
        protect_vehicle(own.value);
        const auto last=i.invoke<Guid>(h::last_vehicle);
        last_vehicle_read_=bool(last);if(last)protect_vehicle(last.value);
        if(singular&&captures_.refresh(now))scan_={};
        if(now>=scan_||collapse){
            scan_=now+std::chrono::milliseconds(100);count_=0;selection_.reset();status_.reset_scan();
            if((black_hole::affects(settings_,EntityKind::Ped)&&!scan(i,self,own.value,true,read,now))||
               (black_hole::affects(settings_,EntityKind::Vehicle)&&!scan(i,self,own.value,false,read,now))){clear("GTA VI nearby array unavailable; field stopped");return;}
            count_=selection_.select(targets_,status_,singular?targets_.size()-captures_.size():48);
        }
        if(singular){
            status_.affected=status_.attracting=0;
            size_t remaining=targets_.size()-captures_.size();
            for(size_t j=0;j<count_&&remaining;++j){
                auto t=targets_[j];if(captures_.contains(t.id)||captures_.retired(t.id)||!eligible(i,t,self,own.value))continue;
                auto p=position(i,t);if(!p)continue;
                const float distance=black_hole::length(status_.center-*p);if(distance>settings_.reach)continue;
                if(distance<=settings_.core){if(captures_.admit(t,status_.center,settings_,now))--remaining;continue;}
                if(!steer(i,t,black_hole::attraction(settings_,status_.center,*p))){clear("Singularity steering failed; field stopped");return;}
                --remaining;++status_.attracting;
            }
            if(!captures_.tick(settings_,status_.center,now,status_,
                [&](Target t){return eligible(i,t,self,own.value,true);},[&](Target t){return position(i,t);},
                [&](Target t,Vec3 v){return steer(i,t,v);},[&](Target t){return crush(i,t);},
                [&](Target t){return erase(i,t.id,false);})){clear("Singularity containment failed; field stopped");return;}
            status_.affected=status_.attracting+status_.crushing+status_.held;visual(i,now);
            status_.message="Singularity active: radial attraction / capture / containment";return;
        }
        if(!collapse)process_wrecks(i,self,own.value,now);
        status_.affected=0;for(size_t j=0;j<count_;++j){auto t=targets_[j];if((settings_.mode==black_hole::Mode::Tornado&&!collapse&&ejected_.cooling(t.id,now))||tracked(t.id)||!eligible(i,t,self,own.value))continue;auto p=i.invoke<native::Vec3>(h::coords,t.id,false);if(!p||!black_hole::finite(vec(p.value)))continue;
            if(!collapse&&black_hole::length(status_.center-vec(p.value))<settings_.core){
                if(t.kind==EntityKind::Vehicle&&black_hole::explodes(settings_)){if(!explode_vehicle(i,t.id,vec(p.value),now)){clear("Vehicle explosion dispatch failed; field stopped");return;}continue;}
                if(black_hole::swallows(settings_)){erase(i,t.id);continue;}
            }
            auto v=black_hole::velocity(settings_,status_.center,vec(p.value),collapse);if(!v)continue;
            if(!collapse&&settings_.mode==black_hole::Mode::Tornado&&t.kind==EntityKind::Ped&&!black_hole::tornado_top(settings_,status_.center,vec(p.value))&&!ped_kicks_.cooling(t.id,now)){
                ped_kicks_.add(t.id,now,std::chrono::milliseconds(600));
                auto rag=i.invoke<bool>(h::ragdoll_state,t.id);


                if(rag&&!rag.value&&i.invoke<void>(h::impulse,t.id,1,nv({v->x*.3f,v->y*.3f,6.f}),native::Vec3{},0,false,true,true,false,true)){++status_.affected;continue;}
            }
            if(!i.invoke<void>(h::velocity,t.id,nv(*v))){clear("Velocity native failed; black hole stopped");return;}++status_.affected;if(!collapse&&black_hole::tornado_top(settings_,status_.center,vec(p.value))){ejected_.add(t.id,now);++status_.tornado_ejected;}}
        if(collapse||black_hole::pulse(settings_)){stop_fx(i);if(settings_.look!=black_hole::Look::Invisible&&fx_ready(i)&&i.invoke<void>(h::fx_use,core_asset))i.invoke<int>(h::fx_once,black_hole::joaat("exp_air_grenade"),nv(status_.center),native::Vec3{},3.f,false,false,false,false,0);clear("Collapse pulse dispatched; field stopped");}else {visual(i,now);status_.message=settings_.mode==black_hole::Mode::Tornado?"Tornado active: orbit, lift and top ejection dispatched":"Active: sandbox field requests dispatched";}
    }
};
}

#pragma once
#include "core/game_api.hpp"
#include "core/singularity.hpp"
#include "core/earthquake.hpp"
#include "games/common/gta_v_entity_catalog.hpp"
#include <array>
#include <bit>
#include <chrono>
#include <initializer_list>
#include <limits>

namespace aurora::v_black_hole {


namespace h {
inline constexpr uint64_t peds=0x23F8F5FC7E8C4A6BULL, vehicles=0xCFF869CBFA210D82ULL,
    mission=0x0A7B270912999B3CULL, type=0x8ACD366038D14505ULL, attached=0xB346476EF1A64897ULL,
    group=0x5891CAC5D4ACFF74ULL, player=0x12534C348C6CB68BULL, in_vehicle=0x997ABD671D25CA0BULL,
    exists=0x7239B21A38F536BAULL, dead=0x5F9532F3B5CC2551ULL, coords=0x3FEF770D40960D5AULL,
    velocity=0x1C99BB7B6E96D16FULL, cam_pos=0x14D6F5678D8F1B37ULL, cam_rot=0x837765A25378F0BBULL,
    driver=0xBB40DD2270B65366ULL,
    passenger_count=0x24CB2137731FFE89ULL, erase=0xAE3CBE5BF394C9C9ULL, claim=0xAD738C3085FE7E11ULL, release=0xB736A491E64A32CFULL,
    ground=0xC906A7DAB05C8D2BULL, project=0x34E82F05DF2974F5ULL, light=0xF2A1B2771A01DBD4ULL,
    sphere=0x799017F9E3B10112ULL, line=0x6B7256074AE34680ULL, blast=0xE3AD2BDBAEE269ACULL,
    ray=0x377906D8A31E5586ULL, ray_result=0x3D87450E15D98694ULL,
    fx_start=0xE184F4F0DC5910E7ULL,fx_stop=0x8F75998877616996ULL,fx_remove=0xC401503DFE8D53CFULL,
    fx_exists=0x74AFEF0D2E1E409BULL,fx_move=0xF7DDEBEC43483C43ULL,fx_use=0x6C38AF3693A69A91ULL,
    ragdoll=0xAE99FB955581844AULL,ragdoll_state=0x47E4E977581C5B55ULL,
    quake_impulse=0xC5F68BE9613E2D18ULL,quake_airborne=0x886E37EC497200B6ULL,quake_shake=0xFD55E49555E017CFULL,
    fx_request=0xB80D8756B4668AB6ULL,fx_loaded=0x8702416E512EC454ULL,explode=0xBA71116ADF5B514CULL,entity_model=0x9F47B058362C84B5ULL,static_entity=0x1218E6886D3D8327ULL, set_health=0x6B76DC1F3AE6E6A3ULL,set_engine=0x45F6D8EEF34ABEF1ULL, attached_to=0x48C2BED9180FE123ULL,ped_vehicle=0x9A9112A0FE9A4713ULL,closest_object=0xE143FA2249364369ULL,last_vehicle=0xB6997A7EB3F5C8C0ULL,vehicle_blip=0xBC8DBDCA2436F7E8ULL;
}
inline constexpr std::array required{h::peds,h::vehicles,h::mission,h::type,h::attached,h::group,h::player,h::in_vehicle,h::exists,h::dead,h::coords,h::velocity,h::cam_pos,h::cam_rot,h::driver,h::passenger_count,h::erase,h::claim,h::release,h::ground,h::project,h::light,h::sphere,h::line,h::blast,h::ray,h::ray_result,h::fx_start,h::fx_stop,h::fx_remove,h::fx_exists,h::fx_move,h::fx_use,h::fx_request,h::fx_loaded,h::explode,h::entity_model,h::static_entity,h::set_health,h::set_engine,h::attached_to,h::ped_vehicle,h::closest_object,h::last_vehicle,h::vehicle_blip};
template<class T> uint64_t address(T* p) noexcept {return static_cast<uint64_t>(reinterpret_cast<uintptr_t>(p));}
struct alignas(8) ScriptVec {alignas(8) float x{};alignas(8) float y{};alignas(8) float z{};};
using Clock=std::chrono::steady_clock;
using black_hole::Vec3;
using black_hole::Settings;
using black_hole::Operation;
using black_hole::EntityKind;
inline uint64_t cell(int32_t i) noexcept {return static_cast<uint32_t>(i);}
inline uint64_t cell(float f) noexcept {return std::bit_cast<uint32_t>(f);}
inline int32_t integer_cell(uint64_t u) noexcept {return std::bit_cast<int32_t>(static_cast<uint32_t>(u));}
template<class Port> std::optional<int32_t> number(Port& n,uint64_t id,std::initializer_list<uint64_t> args={}) noexcept {
    auto r=n.invoke(id,args,1); if(!r)return {}; return integer_cell((*r)[0]);
}
template<class Port> std::optional<Vec3> vector(Port& n,uint64_t id,std::initializer_list<uint64_t> args={}) noexcept {
    auto r=n.invoke(id,args,3); if(!r)return {};
    auto f=[](uint64_t u){return std::bit_cast<float>(static_cast<uint32_t>(u));};
    Vec3 v{f((*r)[0]),f((*r)[1]),f((*r)[2])};
    if(!black_hole::finite(v))return {}; return v;
}



class Controller {
    black_hole::Status status_{};
    Settings settings_{};
    black_hole::Emitters emitters_{};
    std::optional<black_hole::Request> pending_;
    uint64_t ped_=0,model_=0;
    Clock::time_point queued_{},next_scan_{},effect_start_{},last_fx_tick_{},scan_now_{};
    uint32_t meteor_serial_=0;
    int32_t last_frame_=std::numeric_limits<int32_t>::min();
    using Target=black_hole::Candidate<uint32_t>;
    std::array<Target,48> targets_{};
    black_hole::FairSelection<uint32_t,48> selection_{};
    black_hole::CapturePool<uint32_t,48> captures_{};
    black_hole::TornadoCooldown<uint32_t> ejected_{},ped_kicks_{};earthquake::State<uint32_t> quake_{};bool fx_rebuild_=false;
    struct Prop{uint32_t id=0,model=0;uint64_t owner=0;};
    std::array<Prop,128> props_{};size_t next_prop_=0,prop_scan_cursor_=0;
    unsigned count_=0;
    struct Wreck {uint32_t id=0;int32_t model=0;Clock::time_point due{};bool cleanup=false;};
    std::array<Wreck,48> wrecks_{};
    bool tracked(uint32_t id) const noexcept {for(auto& w:wrecks_)if(w.id==id)return true;return false;}
    void count_wrecks() noexcept {status_.queued_wrecks=0;for(auto& w:wrecks_)if(w.id&&w.cleanup)++status_.queued_wrecks;}
    template<class Port> bool erase(Port& n,uint32_t id,bool count=true) noexcept {
        alignas(16) int32_t ref=static_cast<int32_t>(id);
        if(!n.invoke(h::claim,{id,1,0},1))return false;
        n.invoke(h::erase,{address(&ref)},1);
        if(number(n,h::exists,{id})==0){if(count)++status_.swallowed;return true;}
        ref=static_cast<int32_t>(id);n.invoke(h::release,{address(&ref)},1);return false;
    }
    template<class Port> void process_wrecks(Port& n,const GameSnapshot& s,Clock::time_point now) noexcept {
        for(auto& w:wrecks_)if(w.id){
            if(number(n,h::exists,{w.id})!=1||number(n,h::entity_model,{w.id})!=w.model){w={};continue;}
            if(!w.cleanup||now<w.due)continue;

            if(eligible(n,{w.id,EntityKind::Vehicle},s,true)&&number(n,h::dead,{w.id,0})==1)erase(n,w.id);

            w.cleanup=false;
        }
        count_wrecks();
    }
    template<class Port> bool explode_vehicle(Port& n,uint32_t id,Vec3 pos,Clock::time_point now) noexcept {
        auto model=number(n,h::entity_model,{id});if(!model||!*model)return false;
        auto slot=std::find_if(wrecks_.begin(),wrecks_.end(),[](auto& w){return !w.id;});if(slot==wrecks_.end())return true;
        if(!n.invoke(h::explode,{id,1,0},1))return false;
        *slot={id,*model,now+std::chrono::milliseconds(static_cast<int>(settings_.wreck_delay*1000)),black_hole::swallows(settings_)};
        ++status_.exploded;count_wrecks();
        if(settings_.extra_blast>0&&!n.invoke(h::blast,{cell(pos.x),cell(pos.y),cell(pos.z),0,cell(settings_.extra_blast),1,0,cell(.4f),0},1))return false;
        return true;
    }
    void clear(const char* reason) noexcept {
        pending_.reset(); status_.active=false;status_.pending=emitters_.live(); status_.affected=0;
        status_.projected=false; captures_.reset();ejected_.reset();ped_kicks_.reset();quake_.reset();status_.fx_handles=emitters_.count();status_.fx_expected=status_.fx_moved=status_.fx_move_failures=status_.fx_readback_unknown=0;status_.fx_tick_ms=0;last_fx_tick_={};status_.fx_message=emitters_.live()?"Particles awaiting cleanup":"No visual effect active";status_.attracting=status_.crushing=status_.held=0;status_.compression=0;status_.selected={};status_.reset_scan();wrecks_={};status_.queued_wrecks=0; count_=0; ped_=model_=0; next_scan_={}; last_frame_=std::numeric_limits<int32_t>::min(); status_.message=reason;
    }
    enum class Reason{Eligible,Protected,VehicleProtected,Unavailable,Static};
    black_hole::VehicleProtection<uint32_t> personal_vehicles_{};
    bool last_vehicle_read_=false;
    template<class Port> Reason vehicle_protection(Port& n,uint32_t id,const GameSnapshot& s) noexcept {
        if(id==s.vehicle_low||personal_vehicles_.protected_id(id)||!last_vehicle_read_)return Reason::VehicleProtected;
        const auto mission=number(n,h::mission,{id});auto blip=number(n,h::vehicle_blip,{id});
        if(!mission||*mission||!blip||*blip)return Reason::VehicleProtected;
        const auto d=number(n,h::driver,{id,cell(-1),0});
        if(!d||uint32_t(*d)==s.ped_low)return Reason::VehicleProtected;
        if(!*d)return settings_.mode==black_hole::Mode::BlackHole?Reason::VehicleProtected:Reason::Eligible;
        const auto player=number(n,h::player,{uint32_t(*d)});
        return player&&!*player?Reason::Eligible:Reason::VehicleProtected;
    }
    template<class Port> Reason eligibility(Port& n,Target t,const GameSnapshot& s,bool allow_dead=false) noexcept {
        const auto id=uint64_t(t.id);
        if(!id||id==s.ped_low||id==s.vehicle_low||!black_hole::affects(settings_,t.kind))return Reason::Protected;
        const int type=t.kind==EntityKind::Ped?1:t.kind==EntityKind::Vehicle?2:3;
        if(number(n,h::exists,{id})!=1||number(n,h::type,{id})!=type)return Reason::Unavailable;
        if(t.model&&number(n,h::entity_model,{id})!=static_cast<int32_t>(t.model))return Reason::Unavailable;
        if(t.kind==EntityKind::Vehicle){auto r=vehicle_protection(n,t.id,s);if(r!=Reason::Eligible)return r;}

        if(!black_hole::singularity(settings_)){
            if(number(n,h::mission,{id})!=0||number(n,h::attached,{id})!=0||(!allow_dead&&number(n,h::dead,{id,0})!=0))return Reason::Protected;
            if(t.kind==EntityKind::Ped)return number(n,h::player,{id})==0&&number(n,h::group,{id})==0&&number(n,h::in_vehicle,{id,0})==0?Reason::Eligible:Reason::Protected;
            if(t.kind==EntityKind::Vehicle&&settings_.mode==black_hole::Mode::BlackHole)return Reason::Eligible;
            return number(n,h::driver,{id,cell(-1),0})==0&&number(n,h::passenger_count,{id,1,1})==0?Reason::Eligible:Reason::Protected;
        }


        auto parent=id;
        for(unsigned depth=0;depth<8;++depth){
            auto attached=number(n,h::attached,{parent});
            if(!attached)return Reason::Unavailable;
            if(!*attached){parent=0;break;}
            auto next=number(n,h::attached_to,{parent});
            if(!next||!*next||uint32_t(*next)==parent)return Reason::Unavailable;
            parent=uint32_t(*next);if(parent==s.ped_low||parent==s.vehicle_low)return Reason::Protected;
            auto parent_type=number(n,h::type,{parent});if(!parent_type)return Reason::Unavailable;
            if(*parent_type==2&&vehicle_protection(n,uint32_t(parent),s)!=Reason::Eligible)return Reason::VehicleProtected;
        }
        if(parent)return Reason::Unavailable;
        if(t.kind==EntityKind::Prop){auto stationary=number(n,h::static_entity,{id});return !stationary?Reason::Unavailable:*stationary?Reason::Static:Reason::Eligible;}
        if(t.kind==EntityKind::Ped){
            auto player=number(n,h::player,{id});if(!player)return Reason::Unavailable;if(*player)return Reason::Protected;
            auto riding=number(n,h::ped_vehicle,{id,0});if(!riding)return Reason::Unavailable;
            if(*riding&&vehicle_protection(n,uint32_t(*riding),s)!=Reason::Eligible)return Reason::VehicleProtected;
        }else{

            const auto d=number(n,h::driver,{id,cell(-1),0});if(!d)return Reason::Unavailable;
            if(uint32_t(*d)==s.ped_low)return Reason::Protected;
        }

        return Reason::Eligible;
    }
    template<class Port> bool eligible(Port& n,Target t,const GameSnapshot& s,bool allow_dead=false) noexcept {return eligibility(n,t,s,allow_dead)==Reason::Eligible;}
    void rejected(Reason r) noexcept {++status_.rejected;if(r==Reason::Protected||r==Reason::VehicleProtected){++status_.protected_skips;if(r==Reason::VehicleProtected)++status_.vehicle_protection_skips;}else if(r==Reason::Static)++status_.static_skips;else ++status_.unreadable_skips;}
    template<class Port> void consider(Port& n,const GameSnapshot& s,Target t) noexcept {
        ++status_.considered;
        if(settings_.mode==black_hole::Mode::Tornado&&ejected_.cooling(t.id,scan_now_)){++status_.rejected;++status_.cooldown_skips;return;}
        if(captures_.contains(t.id)){++status_.rejected;++status_.held_skips;return;}
        if(captures_.retired(t.id)){++status_.rejected;++status_.cooldown_skips;return;}
        if(auto r=eligibility(n,t,s);r!=Reason::Eligible){rejected(r);return;}
        auto p=vector(n,h::coords,{t.id,1});
        if(!p){rejected(Reason::Unavailable);return;}
        t.distance=black_hole::field_distance(settings_,status_.center,*p);
        if(t.distance>settings_.reach){++status_.rejected;++status_.range_skips;return;}
        if(black_hole::singularity(settings_)&&!t.model){auto m=number(n,h::entity_model,{t.id});if(!m||!*m){rejected(Reason::Unavailable);return;}t.model=static_cast<uint32_t>(*m);}
        selection_.add(t);
    }
    template<class Port> bool scan_type(Port& n,const GameSnapshot& s,bool ped) noexcept {
        constexpr int capacity=64;const int limit=black_hole::singularity(settings_)?capacity:24;
        alignas(16) std::array<int32_t,capacity*2+2> arr{}; arr[0]=limit;
        auto addr=static_cast<uint64_t>(reinterpret_cast<uintptr_t>(arr.data()));
        auto result=ped?number(n,h::peds,{s.ped_low,addr,cell(-1)}):number(n,h::vehicles,{s.ped_low,addr});
        if(!result||*result<0||*result>limit)return false;

        if(*result==limit)++status_.scan_deferred;
        for(int i=0;i<*result;++i)consider(n,s,{static_cast<uint32_t>(arr[2+2*i]),ped?EntityKind::Ped:EntityKind::Vehicle});
        return true;
    }
    template<class Port> void discover_props(Port& n,const GameSnapshot& s) noexcept {


        constexpr size_t total=std::size(v_vehicle::object_models);
        for(unsigned j=0;j<12;++j){
            auto name=v_vehicle::object_models[prop_scan_cursor_++%total];
            const auto model=black_hole::joaat(name.data());
            auto id=number(n,h::closest_object,{cell(status_.center.x),cell(status_.center.y),cell(status_.center.z),cell(settings_.reach),model,0,0,0});
            if(!id||!*id)continue;
            Target t{uint32_t(*id),EntityKind::Prop,model};
            if(eligibility(n,t,s)==Reason::Eligible)register_prop(t.id,model,s.ped_low);
        }
    }
    template<class Port> bool steer(Port& n,Target t,Vec3 v) noexcept {
        return bool(n.invoke(h::velocity,{t.id,cell(v.x),cell(v.y),cell(v.z)},1));
    }
    template<class Port> bool crush(Port& n,Target t) noexcept {
        if(t.kind==EntityKind::Ped)return bool(n.invoke(h::set_health,{t.id,0,0,0},1));
        if(t.kind==EntityKind::Vehicle)return bool(n.invoke(h::set_engine,{t.id,cell(0.f)},1));
        return false;
    }
    template<class Port> std::optional<Vec3> place(Port& n,const GameSnapshot& s) noexcept {
        if(settings_.placement==black_hole::Placement::NearPlayer)return black_hole::near_player({s.x,s.y,s.z},s.heading,settings_);
        auto from=vector(n,h::cam_pos),rot=vector(n,h::cam_rot,{2});
        if(!from||!rot)return {};
        auto end=black_hole::ahead(*from,*rot,300.f,0),fallback=black_hole::ahead(*from,*rot,settings_.placement_distance,0);
        if(!end||!fallback)return {};
        auto ray=number(n,h::ray,{cell(from->x),cell(from->y),cell(from->z),cell(end->x),cell(end->y),cell(end->z),cell(-1),s.ped_low,7});
        if(ray&&*ray>0){
            if constexpr(requires { n.black_hole_hit(*ray); }){
                if(auto at=n.black_hole_hit(*ray))return *at+Vec3{0,0,black_hole::placement_height(settings_)};
            }
        }
        alignas(16) float z=0;
        if(number(n,h::ground,{cell(fallback->x),cell(fallback->y),cell(fallback->z+100.f),address(&z),0,0})==1&&std::isfinite(z)&&std::abs(z-fallback->z)<60.f)fallback->z=z;
        fallback->z+=black_hole::placement_height(settings_);return fallback;
    }
    template<class Port> void stop_fx(Port& n) noexcept {
        emitters_.stop([&](int id){if(number(n,h::fx_exists,{cell(id)})==0)return true;
            auto a=n.invoke(h::fx_stop,{cell(id),0},1);auto b=n.invoke(h::fx_remove,{cell(id),0},1);return bool(a)&&bool(b);});
        status_.pending=bool(pending_)||emitters_.live();status_.fx_handles=emitters_.count();
    }
    template<class Port> void visual(Port& n,Clock::time_point now) noexcept {
        status_.look=settings_.look;status_.mode=settings_.mode;status_.projected=false;
        const auto c=status_.center;const float r=settings_.core;
        const bool tornado=settings_.mode==black_hole::Mode::Tornado;
        status_.fx_tick_ms=last_fx_tick_==Clock::time_point{}?0.f:std::max(0.f,std::chrono::duration<float,std::milli>(now-last_fx_tick_).count());
        last_fx_tick_=now;status_.fx_moved=status_.fx_move_failures=status_.fx_readback_unknown=0;
        status_.fx_expected=settings_.look==black_hole::Look::Invisible?0u:tornado?19u:24u;
        if(fx_rebuild_){stop_fx(n);if(emitters_.live()){status_.fx_message="Previous emitters awaiting cleanup";return;}fx_rebuild_=false;}
        if(settings_.look==black_hole::Look::Invisible){if(emitters_.live())stop_fx(n);status_.fx_message="Invisible look selected";return;}
        status_.fx_message="Particle asset loading";
        if(settings_.look!=black_hole::Look::Invisible){
            if(!tornado&&!black_hole::singularity(settings_))n.invoke(h::sphere,{cell(c.x),cell(c.y),cell(c.z),cell(r),12,4,20,cell(.95f)},1);
            if(!tornado)n.invoke(h::light,{cell(c.x),cell(c.y),cell(c.z),150,60,255,cell(r*5+10),cell(black_hole::singularity(settings_)?8.f:20.f)},1);
            const float t=std::max(0.f,std::chrono::duration<float>(now-effect_start_).count());
            static constexpr char asset[]="core";
            const auto loaded=number(n,h::fx_loaded,{address(asset)});
            if(loaded==1){
                emitters_.tick(settings_,c,t,[&](const black_hole::Particle& p){
                    if(!n.invoke(h::fx_use,{address(asset)},1))return 0;
                    return number(n,h::fx_start,{address(p.name),cell(p.position.x),cell(p.position.y),cell(p.position.z),0,0,0,cell(p.scale),0,0,0,0}).value_or(0);
                },[&](int id,const black_hole::Particle& p){if(n.invoke(h::fx_move,{cell(id),cell(p.position.x),cell(p.position.y),cell(p.position.z),0,0,0},1))++status_.fx_moved;else ++status_.fx_move_failures;},
                [&](int id){auto r=number(n,h::fx_exists,{cell(id)});if(!r){++status_.fx_readback_unknown;return true;}return *r!=0;},status_.compression);status_.fx_handles=emitters_.count();status_.fx_message=status_.fx_move_failures?"Particle movement request failed":status_.fx_readback_unknown?"Particle existence readback unavailable":status_.fx_handles==status_.fx_expected?"Particle handles tracked; visibility unconfirmed":status_.fx_handles?"Some particle starts did not return handles":"No particle handles returned";
            }else if(!n.invoke(h::fx_request,{address(asset)},1))status_.fx_message="Particle asset request failed";
            else if(!loaded)status_.fx_message="Particle asset status unavailable";
            if(!tornado&&!black_hole::singularity(settings_))for(int i=0;i<16;++i){float a=t+i*.39269908f,b=a+.39269908f;float rr=r*2.2f;
                n.invoke(h::line,{cell(c.x+std::cos(a)*rr),cell(c.y+std::sin(a)*rr),cell(c.z),cell(c.x+std::cos(b)*rr),cell(c.y+std::sin(b)*rr),cell(c.z),170,60,255,190},1);}
            if(!black_hole::singularity(settings_))return;
        }

    }
    template<class Port> void earthquake_tick(Port& n,const GameSnapshot& s,Clock::time_point now) noexcept {
        using black_hole::Mode;
        if(emitters_.live())stop_fx(n);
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
            static constexpr char shake[]="JOLT_SHAKE";
            if(n.invoke(h::quake_shake,{address(shake),cell(intensity)},1)){
                ++status_.quake_camera_jolts;status_.quake_camera_message="Native camera jolt dispatched";
            }else{++status_.quake_camera_failures;status_.quake_camera_message="Native camera shake unavailable or failed";}
        }
        if(!due.pulse)return;
        ++status_.quake_pulses;status_.affected=status_.quake_peds=status_.quake_vehicles=status_.quake_airborne=status_.quake_air_unknown=status_.quake_cooldown=0;
        const auto last=number(n,h::last_vehicle);
        last_vehicle_read_=bool(last);if(last)protect_vehicle(uint32_t(*last));
        count_=0;selection_.reset();status_.reset_scan();scan_now_=now;
        if((black_hole::affects(settings_,EntityKind::Ped)&&!scan_type(n,s,true))||
           (black_hole::affects(settings_,EntityKind::Vehicle)&&!scan_type(n,s,false))){clear("Earthquake: nearby entity query failed");return;}
        count_=static_cast<unsigned>(selection_.select(targets_,status_,24));
        bool failed=false;
        for(unsigned j=0;j<count_;++j){
            const auto t=targets_[j];if(!eligible(n,t,s))continue;
            if(!quake_.cooldowns.ready(t.id,now)){++status_.quake_cooldown;continue;}
            const auto p=vector(n,h::coords,{t.id,1});if(!p)continue;
            auto impulse=earthquake::impulse(settings_,status_.center,*p,t.kind,due.serial,earthquake::seed(t.id));
            if(!impulse)continue;
            const auto air=number(n,h::quake_airborne,{t.id});
            if(air&&*air){++status_.quake_airborne;continue;}
            if(!air){++status_.quake_air_unknown;impulse->z=0.f;}

            if(!n.invoke(h::quake_impulse,{t.id,1,cell(impulse->x),cell(impulse->y),cell(impulse->z),0,0,0,0,0,1,1,0,1},1)){
                ++status_.quake_force_failures;failed=true;break;
            }
            quake_.cooldowns.record(t.id,t.kind,now);
            ++status_.affected;++status_.quake_impulses;
            if(t.kind==EntityKind::Ped){
                ++status_.quake_peds;


                if(number(n,h::ragdoll_state,{t.id})==0)number(n,h::ragdoll,{t.id,650,650,0,0,0,0});
            }else ++status_.quake_vehicles;
        }
        status_.message=failed?"Earthquake: native force unavailable or failed":status_.affected?"Earthquake: native impulses dispatched":"Earthquake active: waiting for eligible ground targets";
    }

public:
    void forget_props() noexcept {props_={};next_prop_=prop_scan_cursor_=0;}
    void register_prop(uint32_t id,uint32_t model,uint64_t owner) noexcept {
        if(!id||!model||!owner)return;
        for(auto& p:props_)if(p.id==id){p={id,model,owner};return;}
        props_[next_prop_++%props_.size()]={id,model,owner};
    }
    void protect_vehicle(uint32_t id) noexcept {personal_vehicles_.remember(id);}
    void reset(const char* reason="Black hole stopped") noexcept {clear(reason);forget_props();status_.available=false;}
    black_hole::Status status(bool fresh) const noexcept {auto out=status_;out.request_pending=bool(pending_);out.cleanup_pending=!out.active&&emitters_.live();out.pending=out.request_pending||out.cleanup_pending;out.available=out.available&&fresh;if(!fresh){out.projected=false;if(out.active)out.message="Session sample stale; field suspended";}return out;}
    bool request(black_hole::Request r,const GameSnapshot& s,bool fresh) noexcept {
        if(r.operation==Operation::Stop){clear(settings_.mode==black_hole::Mode::Earthquake||(pending_&&pending_->settings.mode==black_hole::Mode::Earthquake)?"Earthquake stopped":"Black hole stopped");return true;}
        if(!fresh||!s.player_valid||!s.writes_enabled||!status_.available){status_.message="Placement unavailable: waiting for fresh gameplay";return false;}
        if(!black_hole::valid(r.settings)){status_.message="Invalid sandbox settings";return false;}
        if(r.operation==Operation::Update&&
            ((r.settings.mode!=settings_.mode&&(r.settings.mode==black_hole::Mode::Tornado||settings_.mode==black_hole::Mode::Tornado||r.settings.mode==black_hole::Mode::Earthquake||settings_.mode==black_hole::Mode::Earthquake))||
             (r.settings.mode==black_hole::Mode::Earthquake&&r.settings.quake_follow_player!=settings_.quake_follow_player))){
            status_.message="Reposition field when changing Tornado or Earthquake placement";return false;
        }
        if(r.operation!=Operation::Place&&(!status_.active||ped_!=s.ped_low||model_!=s.model))return false;
        if(r.operation!=Operation::Place&&r.operation!=Operation::Update&&r.operation!=Operation::Collapse)return false;
        if(pending_){status_.message="Sandbox request already queued";return false;}
        if(status_.active&&(ped_!=s.ped_low||model_!=s.model)){clear("Player changed; place again after session refresh");return false;}
        pending_=r;queued_=Clock::now();status_.pending=true;status_.message="Sandbox request queued";ped_=s.ped_low;model_=s.model;return true;
    }
    template<class Port> void tick(Port& n,const GameSnapshot& s,bool ready,Clock::time_point now=Clock::now()) noexcept {
        const bool was_available=status_.available;
        status_.available=ready&&s.player_valid&&s.writes_enabled&&(!s.in_vehicle||s.vehicle_valid);
        if(!status_.available){if(!s.player_valid||!s.writes_enabled)forget_props();clear("Waiting for gameplay and black hole natives");return;}
        if(s.vehicle_valid||s.in_vehicle)protect_vehicle(uint32_t(s.vehicle_low));
        if((status_.active||pending_)&&(ped_!=s.ped_low||model_!=s.model)){clear("Player changed; black hole stopped");return;}
        bool collapse=false;
        if(pending_){
            const auto r=*pending_; pending_.reset();status_.pending=false;
            if(now-queued_>black_hole::request_timeout){clear("Black hole request expired");return;}
            if(r.operation!=Operation::Collapse&&(r.settings.mode!=settings_.mode||r.settings.core_behaviour!=settings_.core_behaviour||r.settings.affects!=settings_.affects||r.settings.core!=settings_.core)){captures_.reset();for(auto& w:wrecks_)w.cleanup=false;count_wrecks();}
            if(r.operation!=Operation::Collapse){if(settings_.mode!=r.settings.mode||black_hole::singularity(settings_)!=black_hole::singularity(r.settings)){stop_fx(n);fx_rebuild_=emitters_.live();ejected_.reset();ped_kicks_.reset();quake_.reset();effect_start_=now;last_fx_tick_={};}settings_=r.settings;}
            if(r.operation==Operation::Place){
                auto center=(settings_.mode==black_hole::Mode::MeteorShower||(settings_.mode==black_hole::Mode::Earthquake&&settings_.quake_follow_player))?std::optional<Vec3>{Vec3{s.x,s.y,s.z}}:place(n,s);
                if(!center){clear("Camera position unavailable; placement refused");return;}
                if(settings_.mode==black_hole::Mode::Tornado||(settings_.mode==black_hole::Mode::Earthquake&&!settings_.quake_follow_player)){
                    alignas(16) float z=0;
                    if(number(n,h::ground,{cell(center->x),cell(center->y),cell(center->z+100.f),address(&z),0,0})==1&&std::isfinite(z)&&std::abs(z-center->z)<60.f)center->z=z;
                }
                if(emitters_.live()){stop_fx(n);fx_rebuild_=emitters_.live();}effect_start_=now;last_fx_tick_={};ejected_.reset();ped_kicks_.reset();quake_.reset();status_.tornado_ejected=0;status_.reset_quake();captures_.reset();if(!status_.active){status_.swallowed=0;status_.exploded=0;status_.damage_requests=0;status_.damage_unavailable=0;status_.failed_removals=0;status_.released=0;meteor_serial_=0;}status_.active=true;++status_.applied_serial;status_.center=*center;next_scan_={};last_frame_=std::numeric_limits<int32_t>::min();
            }else if(r.operation==Operation::Update){++status_.applied_serial;next_scan_={};}
            else if(r.operation==Operation::Collapse){collapse=true;}
        }
        if(!status_.active){if(emitters_.live())stop_fx(n);if(!was_available)status_.message="Ready to place a black hole";return;}
        if(settings_.mode==black_hole::Mode::MeteorShower){
            if(emitters_.live())stop_fx(n);
            status_.mode=settings_.mode;status_.projected=false;status_.center={s.x,s.y,s.z};
            if(collapse){clear("Meteor shower stopped");return;}
            if(now<next_scan_||last_frame_==s.frame)return;last_frame_=s.frame;
            next_scan_=now+std::chrono::milliseconds(static_cast<int>(1000.f/settings_.meteor_rate));
            auto at=black_hole::meteor_point(settings_,status_.center,meteor_serial_++);if(!at){clear("Meteor location invalid");return;}
            alignas(16) float z=0;
            if(number(n,h::ground,{cell(at->x),cell(at->y),cell(at->z+100.f),address(&z),0,0})==1&&std::isfinite(z)&&std::abs(z-at->z)<40.f)at->z=z;
            if(!n.invoke(h::blast,{cell(at->x),cell(at->y),cell(at->z),0,cell(settings_.meteor_size),1,0,cell(.4f),0},1)){clear("Meteor explosion dispatch failed");return;}
            status_.affected=meteor_serial_;status_.message="Meteor shower active; explosions dispatched";return;
        }
        if(settings_.mode==black_hole::Mode::Earthquake){
            if(collapse){stop_fx(n);clear("Earthquake stopped");return;}
            if(last_frame_==s.frame)return;last_frame_=s.frame;
            earthquake_tick(n,s,now);return;
        }
        if(black_hole::singularity(settings_)&&collapse){stop_fx(n);clear("Singularity closed; pending consumption cancelled");return;}
        if(!collapse&&last_frame_==s.frame)return;
        last_frame_=s.frame;
        const auto last=number(n,h::last_vehicle);last_vehicle_read_=bool(last);if(last)protect_vehicle(uint32_t(*last));
        const bool singular=black_hole::singularity(settings_);
        if(singular&&captures_.refresh(now))next_scan_={};
        if(now>=next_scan_||collapse){
            scan_now_=now;next_scan_=now+std::chrono::milliseconds(100);count_=0;selection_.reset();status_.reset_scan();
            if((black_hole::affects(settings_,EntityKind::Ped)&&!scan_type(n,s,true))||
               (black_hole::affects(settings_,EntityKind::Vehicle)&&!scan_type(n,s,false))){clear("Nearby entity query failed; black hole stopped");return;}
            if(black_hole::affects(settings_,EntityKind::Prop))discover_props(n,s);
            if(black_hole::affects(settings_,EntityKind::Prop))for(auto& prop:props_)if(prop.id&&prop.owner==s.ped_low){
                if(number(n,h::exists,{prop.id})!=1||number(n,h::entity_model,{prop.id})!=static_cast<int32_t>(prop.model)){prop={};continue;}
                consider(n,s,{prop.id,EntityKind::Prop,prop.model});
            }
            count_=static_cast<unsigned>(selection_.select(targets_,status_,singular?targets_.size()-captures_.size():24));
        }
        if(singular){
            status_.affected=status_.attracting=0;
            size_t remaining=targets_.size()-captures_.size();
            for(unsigned j=0;j<count_&&remaining;++j){
                auto t=targets_[j];if(captures_.contains(t.id)||captures_.retired(t.id)||!eligible(n,t,s))continue;
                auto p=vector(n,h::coords,{t.id,1});if(!p)continue;
                const float distance=black_hole::length(status_.center-*p);
                if(distance>settings_.reach)continue;
                if(distance<=settings_.core){if(captures_.admit(t,status_.center,settings_,now))--remaining;continue;}
                if(!steer(n,t,black_hole::attraction(settings_,status_.center,*p))){clear("Singularity steering failed; field stopped");return;}
                --remaining;++status_.attracting;
            }
            if(!captures_.tick(settings_,status_.center,now,status_,
                [&](Target t){return eligible(n,t,s,true);},
                [&](Target t){return vector(n,h::coords,{t.id,1});},
                [&](Target t,Vec3 v){return steer(n,t,v);},
                [&](Target t){return crush(n,t);},
                [&](Target t){return erase(n,t.id,false);})){clear("Singularity containment failed; field stopped");return;}
            status_.affected=status_.attracting+status_.crushing+status_.held;visual(n,now);
            status_.message="Singularity active: radial attraction / capture / containment";return;
        }
        if(!collapse)process_wrecks(n,s,now);
        status_.affected=0;
        for(unsigned i=0;i<count_;++i){
            const auto t=targets_[i]; if((settings_.mode==black_hole::Mode::Tornado&&!collapse&&ejected_.cooling(t.id,now))||tracked(t.id)||!eligible(n,t,s))continue;
            auto p=vector(n,h::coords,{t.id,1}); if(!p)continue;
            if(!collapse&&black_hole::length(status_.center-*p)<settings_.core){
                if(t.kind==EntityKind::Vehicle&&black_hole::explodes(settings_)){if(!explode_vehicle(n,t.id,*p,now)){clear("Vehicle explosion dispatch failed; field stopped");return;}continue;}
                if(black_hole::swallows(settings_)){erase(n,t.id);continue;}
            }
            const auto v=black_hole::velocity(settings_,status_.center,*p,collapse); if(!v)continue;
            if(!collapse&&settings_.mode==black_hole::Mode::Tornado&&t.kind==EntityKind::Ped&&!black_hole::tornado_top(settings_,status_.center,*p)&&!ped_kicks_.cooling(t.id,now)){
                ped_kicks_.add(t.id,now,std::chrono::milliseconds(600));
                if(number(n,h::ragdoll_state,{t.id})==0)number(n,h::ragdoll,{t.id,750,750,0,0,0,0});
            }
            if(!n.invoke(h::velocity,{t.id,cell(v->x),cell(v->y),cell(v->z)},1)){clear("Velocity request failed; black hole stopped");return;}
            ++status_.affected;if(!collapse&&black_hole::tornado_top(settings_,status_.center,*p)){ejected_.add(t.id,now);++status_.tornado_ejected;}
        }
        if(collapse||black_hole::pulse(settings_)){stop_fx(n);const auto c=status_.center;
            if(settings_.mode!=black_hole::Mode::Shockwave||settings_.look!=black_hole::Look::Invisible)n.invoke(h::blast,{cell(c.x),cell(c.y),cell(c.z),2,cell(0.f),1,0,cell(1.5f),1},1);
            clear("Collapse pulse dispatched; field stopped");}
        else {visual(n,now);status_.message=settings_.mode==black_hole::Mode::Tornado?"Tornado active: orbit, lift and top ejection dispatched":"Active: sandbox field requests dispatched";}
    }
};
}

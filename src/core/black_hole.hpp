#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <chrono>
#include <cstdint>
#include <optional>
#include <limits>



namespace aurora::black_hole {
struct Vec3 { float x=0,y=0,z=0; };
inline Vec3 operator+(Vec3 a,Vec3 b) noexcept { return {a.x+b.x,a.y+b.y,a.z+b.z}; }
inline Vec3 operator-(Vec3 a,Vec3 b) noexcept { return {a.x-b.x,a.y-b.y,a.z-b.z}; }
inline Vec3 operator*(Vec3 a,float f) noexcept { return {a.x*f,a.y*f,a.z*f}; }
inline bool finite(Vec3 a) noexcept { return std::isfinite(a.x)&&std::isfinite(a.y)&&std::isfinite(a.z); }
inline float length(Vec3 a) noexcept { return std::hypot(a.x,a.y,a.z); }
enum class Affects : unsigned { Both, Peds, Vehicles, All, Props };
enum class EntityKind : unsigned { Ped, Vehicle, Prop };
enum class CoreBehaviour : unsigned { Swallow, Explode, ExplodeAndSwallow, Accumulate, Eject, CrushAndConsume };
inline constexpr const char* core_names[]={"Swallow","Explode","Explode & swallow","Accumulate","Eject","Crush & consume"};
enum class Placement : unsigned { Camera, NearPlayer };
inline constexpr auto request_timeout = std::chrono::seconds(2);
enum class Look : unsigned { GameEffects, ScreenDrawing, Invisible };
enum class Mode : unsigned { BlackHole, Tornado, Telekinesis, GravityInverter, ForceField, Shockwave, Earthquake, LowGravityCars, MeteorShower };
inline constexpr const char* mode_names[]={"Black hole","Tornado","Telekinesis (fixed target)","Gravity inverter","Force field","Shockwave","Earthquake","Low-gravity cars","Meteor shower"};
struct Settings {
    float reach=50.f,pull=20.f,swirl=.3f,height=8.f,core=3.f;
    Affects affects=Affects::All;
    CoreBehaviour core_behaviour=CoreBehaviour::CrushAndConsume;
    float crush_seconds=.75f,hold_seconds=3.f;
    float wreck_delay=3.f;
    float extra_blast=0.f;
    Look look=Look::GameEffects;
    Mode mode=Mode::BlackHole;
    Placement placement=Placement::Camera;
    float placement_distance=40.f;
    float tornado_radius=18.f,tornado_height=35.f,tornado_lift=12.f;
    float quake_strength=4.f,quake_rate=5.f;
    bool quake_follow_player=true,quake_camera=true;
    float meteor_radius=60.f,meteor_safe=15.f,meteor_rate=1.5f,meteor_size=1.f;
};
inline bool valid(Settings s) noexcept {
    const auto range=[](float v,float lo,float hi){return std::isfinite(v)&&v>=lo&&v<=hi;};
    return range(s.reach,5,120)&&range(s.pull,2,80)&&range(s.swirl,0,1.5f)&&range(s.height,0,40)&&
           range(s.core,1,10)&&s.core<=s.reach&&static_cast<unsigned>(s.core_behaviour)<=5&&range(s.crush_seconds,.25f,3.f)&&range(s.hold_seconds,.5f,15.f)&&range(s.wreck_delay,.5f,15.f)&&range(s.extra_blast,0.f,2.f)&&static_cast<unsigned>(s.affects)<=4&&static_cast<unsigned>(s.look)<=2&&static_cast<unsigned>(s.mode)<=8&&static_cast<unsigned>(s.placement)<=1&&range(s.placement_distance,5,120)&&range(s.tornado_radius,2,40)&&range(s.tornado_height,8,60)&&range(s.tornado_lift,2,30)&&range(s.quake_strength,.5f,10.f)&&range(s.quake_rate,2.f,8.f)&&range(s.meteor_radius,20,120)&&range(s.meteor_safe,12,60)&&s.meteor_safe<s.meteor_radius&&range(s.meteor_rate,.25f,3.f)&&range(s.meteor_size,.1f,2.f);
}
inline std::optional<Vec3> meteor_point(Settings s,Vec3 player,uint32_t serial) noexcept {
    if(!valid(s)||s.mode!=Mode::MeteorShower||!finite(player))return {};

    auto mix=[](uint32_t n){n^=n>>16;n*=0x7feb352du;n^=n>>15;n*=0x846ca68bu;n^=n>>16;return n;};
    const float a=float(mix(serial+1)&0xffffffu)/16777216.f*6.2831853f;
    const float u=float(mix(serial+0x9e3779b9u)&0xffffffu)/16777216.f;
    const float r=std::sqrt(s.meteor_safe*s.meteor_safe+u*(s.meteor_radius*s.meteor_radius-s.meteor_safe*s.meteor_safe));
    auto p=player+Vec3{std::cos(a)*r,std::sin(a)*r,0};return finite(p)?std::optional<Vec3>{p}:std::nullopt;
}
inline bool singularity(Settings s) noexcept {return s.mode==Mode::BlackHole&&(s.core_behaviour==CoreBehaviour::CrushAndConsume||s.core_behaviour==CoreBehaviour::Accumulate);}
inline bool affects(Settings s,EntityKind kind) noexcept {
    if(s.mode==Mode::LowGravityCars)return kind==EntityKind::Vehicle && (s.affects==Affects::All||s.affects==Affects::Both||s.affects==Affects::Vehicles);
    if(kind==EntityKind::Prop)return singularity(s)&&(s.affects==Affects::All||s.affects==Affects::Props);
    return s.affects==Affects::All||s.affects==Affects::Both||(kind==EntityKind::Ped?s.affects==Affects::Peds:s.affects==Affects::Vehicles);
}
inline bool affects(Settings s,bool ped) noexcept {return affects(s,ped?EntityKind::Ped:EntityKind::Vehicle);}


inline Vec3 attraction(Settings s,Vec3 center,Vec3 pos) noexcept {
    const Vec3 d=center-pos;const float dist=length(d);
    if(!finite(d)||!std::isfinite(dist)||dist<.001f)return {};
    const float speed=std::min(s.pull,std::sqrt(2.f*std::max(4.f,s.pull)*dist));
    return d*(std::min(speed,dist*3.f)/dist);
}
inline Vec3 containment(Settings s,Vec3 anchor,Vec3 pos) noexcept {
    const auto d=anchor-pos;const float dist=length(d);
    if(!finite(d)||!std::isfinite(dist)||dist<.001f)return {};
    return d*(std::min({s.pull,dist*5.f,12.f})/dist);
}
inline bool swallows(Settings s) noexcept {return s.mode==Mode::BlackHole&&(s.core_behaviour==CoreBehaviour::Swallow||s.core_behaviour==CoreBehaviour::ExplodeAndSwallow);}
inline bool explodes(Settings s) noexcept {return s.mode==Mode::BlackHole&&(s.core_behaviour==CoreBehaviour::Explode||s.core_behaviour==CoreBehaviour::ExplodeAndSwallow);}
inline bool ejects(Settings s) noexcept {return s.mode==Mode::BlackHole&&s.core_behaviour==CoreBehaviour::Eject;}
inline Vec3 core_eject(Settings s,Vec3 center,Vec3 position) noexcept {
    auto d=position-center;const float dist=length(d);return (dist>.001f?d*(s.pull/dist):Vec3{0,0,s.pull})+Vec3{0,0,s.pull*.5f};
}
inline bool pulse(Settings s) noexcept {return s.mode==Mode::Shockwave;}

inline float placement_height(Settings s) noexcept {return s.mode==Mode::Tornado||s.mode==Mode::Earthquake?0.f:s.height;}
inline float tornado_width(Settings s) noexcept {return std::min(s.tornado_radius,s.reach*.85f);}
inline float tornado_ring(Settings s,float share) noexcept {return tornado_width(s)*(.22f+.65f*std::clamp(share,0.f,1.f));}
inline float tornado_spin(Settings s) noexcept {return std::min(70.f,s.pull*(.9f+s.swirl));}

inline float field_distance(Settings s,Vec3 center,Vec3 pos) noexcept {
    auto d=pos-center;
    if(!finite(d))return std::numeric_limits<float>::infinity();
    if(s.mode!=Mode::Tornado)return length(d);
    if(d.z< -5.f||d.z>s.tornado_height+6.f)return std::numeric_limits<float>::infinity();
    return std::hypot(d.x,d.y);
}
inline bool tornado_top(Settings s,Vec3 center,Vec3 pos) noexcept {
    return s.mode==Mode::Tornado&&pos.z-center.z>=s.tornado_height;
}
inline Vec3 tornado_velocity(Settings s,Vec3 c,Vec3 p) noexcept {
    const auto d=p-c;const float radius=std::hypot(d.x,d.y);
    const Vec3 outward=radius>.01f?Vec3{d.x/radius,d.y/radius,0}:Vec3{1,0,0};
    const Vec3 tangent{-outward.y,outward.x,0};
    const float spin=tornado_spin(s);
    if(tornado_top(s,c,p))return outward*std::max(6.f,spin*.8f)+tangent*(spin*.25f)+Vec3{0,0,4.f};
    const float desired=tornado_ring(s,d.z/s.tornado_height);
    const float radial=std::clamp((desired-radius)*1.7f,-s.pull,s.pull*.6f);
    return outward*radial+tangent*spin+Vec3{0,0,s.tornado_lift};
}

inline std::optional<Vec3> velocity(Settings s,Vec3 center,Vec3 pos,bool collapse=false) noexcept {
    if(!valid(s)||s.mode==Mode::MeteorShower||s.mode==Mode::Earthquake||!finite(center)||!finite(pos))return {};
    const Vec3 d=center-pos; const float dist=field_distance(s,center,pos);
    if(!std::isfinite(dist)||dist>s.reach)return {};
    if(!collapse&&s.mode==Mode::Tornado)return tornado_velocity(s,center,pos);
    if(singularity(s))return collapse?std::optional<Vec3>{}:std::optional<Vec3>{attraction(s,center,pos)};
    if(!collapse&&ejects(s)&&dist<s.core)return core_eject(s,center,pos);
    if(dist<.001f) return collapse||s.mode==Mode::Shockwave?Vec3{0,0,s.mode==Mode::Shockwave?s.pull*.4f:12.f}:Vec3{};
    const float radial_length=length(d);
    const Vec3 u=radial_length>.001f?d*(1.f/radial_length):Vec3{0,0,0};
    if(s.mode==Mode::Shockwave){
        const float speed=s.pull*(1.f-.5f*dist/s.reach);
        const float flat=std::hypot(d.x,d.y);
        const Vec3 away=flat>.001f?Vec3{-d.x/flat,-d.y/flat,0}:Vec3{0,0,0};
        return away*speed+Vec3{0,0,speed*.4f};
    }
    if(collapse)return u*(-80.f*(1.f-.5f*dist/s.reach))+Vec3{0,0,40.f};
    const float fade=std::clamp(1.f-dist/s.reach,0.f,1.f);
    switch(s.mode){
    case Mode::Tornado:return tornado_velocity(s,center,pos);
    case Mode::Telekinesis:return d*std::min(2.f,s.pull/std::max(dist,.1f));
    case Mode::GravityInverter:return Vec3{0,0,s.pull*fade};
    case Mode::ForceField:return u*(-s.pull*fade);
    case Mode::LowGravityCars:return Vec3{0,0,s.pull*.15f*fade};
    default:break;
    }
    if(dist<=s.core)return d*(std::min(3.f,s.pull/s.core));
    const float speed=s.pull*(1.f-.6f*dist/s.reach)+2.f;
    Vec3 v=u*speed+Vec3{-u.y,u.x,0}*(speed*s.swirl);
    const float magnitude=length(v);
    const float limit=(s.pull+2.f)*std::hypot(1.f,s.swirl);
    if(magnitude>limit)v=v*(limit/magnitude);
    return v;
}

inline std::optional<Vec3> ahead(Vec3 from,Vec3 degrees,float distance,float height) noexcept {
    if(!finite(from)||!finite(degrees)||!std::isfinite(distance)||distance<1||distance>300||!std::isfinite(height))return {};
    constexpr float rad=3.14159265358979323846f/180.f;
    const float p=degrees.x*rad,y=degrees.z*rad;
    const auto at=from+Vec3{-std::sin(y)*std::cos(p),std::cos(y)*std::cos(p),std::sin(p)}*distance+Vec3{0,0,height};
    if(!finite(at)||std::abs(at.x)>100000||std::abs(at.y)>100000||std::abs(at.z)>100000)return {};
    return at;
}

struct Particle {const char* name; Vec3 position; float scale;};
inline std::array<Particle,24> particles(Vec3 c,float core,float t) noexcept {
    std::array<Particle,24> result{};
    constexpr float tau=6.28318530718f;
    for(unsigned j=0;j<8;++j){float a=t*(3.8f+.21f*j)+tau*j/8,tilt=.45f*j, r=core*(.45f+.025f*j);
        result[j]={"veh_engine_smoke_plane",c+Vec3{r*std::cos(a),r*std::sin(a)*std::cos(tilt),r*std::sin(a)*std::sin(tilt)},1.5f+core*.4f};}
    for(unsigned j=0;j<10;++j){float r=(core*2.5f+2.f)*(.85f+.03f*j),a=t*(2.2f-.05f*j)+tau*j/10;
        result[8+j]={j%3==2?"ent_amb_electric_sparks_lrg":"veh_engine_smoke_plane",c+Vec3{r*std::cos(a),r*std::sin(a),.6f*std::sin(a*2)},j%3==2?1.5f:2.f};}
    for(unsigned j=0;j<6;++j){float a=t*.9f+tau*j/6,b=(static_cast<float>(j)-2.5f)*.35f,r=core*1.1f;
        result[18+j]={j%2?"ent_anm_electric_sparks_burst_loop":"ent_amb_electric_crackle",c+Vec3{r*std::cos(a)*std::cos(b),r*std::sin(a)*std::cos(b),r*std::sin(b)},1.f+core*.3f};}
    return result;
}
inline std::array<Particle,24> singularity_particles(Vec3 c,float core,float t,float compression) noexcept {
    auto result=particles(c,core,t);
    constexpr float tau=6.28318530718f;
    for(unsigned j=0;j<result.size();++j){
        const float a=t*(j<8?.6f:1.3f)+tau*j/result.size();
        const float phase=std::fmod(t*.5f+float(j)*.127f,1.f);
        const float r=j<8?core*1.15f:core*(2.7f-2.3f*phase);
        const float tilt=(float(j%5)-2.f)*.13f;
        const float factor=1.f-.15f*std::clamp(compression,0.f,1.f);
        result[j]={j<8?"ent_amb_electric_crackle":j%3==0?"ent_amb_electric_sparks_lrg":"veh_engine_smoke_plane",
            c+Vec3{std::cos(a)*r,std::sin(a)*r,std::sin(a)*r*tilt}*factor,
            j<8?.7f+core*.14f:std::max(.2f,(1.f-phase)*(.8f+core*.2f))};
    }
    return result;
}


inline std::array<Particle,24> tornado_particles(Settings s,Vec3 c,float t) noexcept {
    std::array<Particle,24> result{};
    constexpr float tau=6.28318530718f;
    constexpr unsigned levels=6,arms=3;
    for(unsigned j=0;j<levels*arms;++j){
        const unsigned level=j/arms,arm=j%arms;
        const float share=.04f+.90f*float(level)/float(levels-1);
        const float r=tornado_ring(s,share);
        const float a=t*tornado_spin(s)/std::max(1.f,r)+tau*float(arm)/arms+share*2.f;
        const float bob=std::sin(t*1.7f+float(j)*2.399963f)*s.tornado_height*.065f;
        const float z=std::clamp(share*s.tornado_height+bob,.5f,s.tornado_height);
        result[j]={"veh_engine_smoke_plane",c+Vec3{std::cos(a)*r,std::sin(a)*r,z},2.f+1.5f*share};
    }
    result[18]={"veh_air_downwash_dirt",c+Vec3{0,0,.5f},std::max(1.f,tornado_width(s)/8.f)};
    return result;
}
constexpr uint32_t joaat(const char* s) noexcept {uint32_t h=0;while(*s){h+=static_cast<unsigned char>(*s++);h+=h<<10;h^=h>>6;}h+=h<<3;h^=h>>11;h+=h<<15;return h;}
struct Emitters {
    std::array<int,24> handles{};
    unsigned count() const noexcept {unsigned n=0;for(int h:handles)if(h>0)++n;return n;}
    bool live() const noexcept {return count()!=0;}
    template<class Stop> void stop(Stop&& fn) noexcept {for(int& h:handles)if(h>0&&fn(h))h=0;}
    template<class Start,class Move,class Exists> void tick_points(const std::array<Particle,24>& points,Start&& start,Move&& move,Exists&& exists) noexcept {
        for(size_t j=0;j<handles.size();++j){auto& h=handles[j];const auto& p=points[j];
            if(!p.name)continue;
            if(h>0&&!exists(h))h=0;
            if(h>0)move(h,p);else h=start(p);
        }
    }
    template<class Start,class Move,class Exists> void tick(Vec3 c,float radius,float t,Start&& start,Move&& move,Exists&& exists,bool singular=false,float compression=0.f) noexcept {
        tick_points(singular?singularity_particles(c,radius,t,compression):particles(c,radius,t),start,move,exists);
    }
    template<class Start,class Move,class Exists> void tick(Settings s,Vec3 c,float t,Start&& start,Move&& move,Exists&& exists,float compression=0.f) noexcept {
        tick_points(s.mode==Mode::Tornado?tornado_particles(s,c,t):singularity(s)?singularity_particles(c,s.core,t,compression):particles(c,s.core,t),start,move,exists);
    }
};

inline std::optional<Vec3> near_player(Vec3 p,float heading,Settings s) noexcept {
    if (!valid(s)) return {};
    return ahead(p,{0,0,heading},s.placement_distance,placement_height(s));
}
enum class Operation { Place, Update, Stop, Collapse };
struct Request { Operation operation=Operation::Stop; Settings settings{}; };
struct Status {
    bool available=false,active=false,pending=false;
    bool request_pending=false,cleanup_pending=false;
    std::uint64_t applied_serial=0;
    Vec3 center{};
    unsigned affected=0,swallowed=0,exploded=0,queued_wrecks=0;
    unsigned attracting=0,crushing=0,held=0,damage_requests=0,damage_unavailable=0,failed_removals=0;
    unsigned considered=0,rejected=0,budget_limited=0;
    unsigned released=0,protected_skips=0,vehicle_protection_skips=0,unreadable_skips=0,range_skips=0,static_skips=0,cooldown_skips=0,held_skips=0,scan_deferred=0;
    void reset_scan() noexcept {considered=rejected=budget_limited=protected_skips=vehicle_protection_skips=unreadable_skips=range_skips=static_skips=cooldown_skips=held_skips=scan_deferred=0;selected={};}
    std::array<unsigned,3> selected{};
    unsigned fx_handles=0,fx_expected=0,fx_moved=0,fx_move_failures=0,fx_readback_unknown=0,tornado_ejected=0;
    unsigned quake_pulses=0,quake_impulses=0,quake_peds=0,quake_vehicles=0,quake_airborne=0,quake_air_unknown=0,quake_cooldown=0,quake_force_failures=0,quake_camera_jolts=0,quake_camera_failures=0;
    float quake_camera_intensity=0.f;
    const char* quake_camera_message="No earthquake active";
    void reset_quake() noexcept {quake_pulses=quake_impulses=quake_peds=quake_vehicles=quake_airborne=quake_air_unknown=quake_cooldown=quake_force_failures=quake_camera_jolts=quake_camera_failures=0;quake_camera_intensity=0;quake_camera_message="No earthquake active";}
    float fx_tick_ms=0.f;
    const char* fx_message="No visual effect active";
    float compression=0.f;
    bool projected=false;
    float screen_x=0,screen_y=0,screen_radius=0;
    Look look=Look::GameEffects;
    Mode mode=Mode::BlackHole;
    const char* message="No black hole adapter for this edition";
};
}

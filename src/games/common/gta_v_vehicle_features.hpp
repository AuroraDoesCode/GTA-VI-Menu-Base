#pragma once
#include "core/game_api.hpp"
#include <array>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <optional>
#include <string_view>
#include <initializer_list>
#include <bit>
namespace aurora::v_vehicle {

namespace hash {
inline constexpr uint64_t mod_kit=0x1F2AA07F00B3217AULL, kit_count=0x33F2E3FE70EAAE1DULL,
    mod_count=0xE38E9162A2500646ULL, set_mod=0x6AF0636DDEDCB6DDULL, get_mod=0x772960298DA26FDBULL,
    toggle_mod=0x2A1F4F37F95BAD08ULL, get_toggle=0x84B233A8C8FC8AE7ULL,
    set_tint=0x57C51E6BAD752696ULL, get_tint=0x0EE21293DAD47C95ULL,
    set_wheels=0x487EB21CC7295BA1ULL, get_wheels=0xB3ED1BFB4BE636DCULL,
    set_livery=0x60BF608F1B8CD1B6ULL, get_livery=0x2BB9230590DA5E8AULL, livery_count=0x87B63E25A529D526ULL,
    model_exists=0x35B9E0803292B641ULL, model_vehicle=0x19AAC8F07BFEC53EULL,
    model_car=0x7F6DB52EEFC96DF8ULL, model_bike=0xB50C0B0CEDC6CE84ULL,
    request_model=0x963D27A58DF860ACULL, loaded=0x98A4EB5D89A0C952ULL, release=0xE532F5D78798DAABULL,
    create=0xAF35D0D2583051B0ULL, ground=0x49733E92263139D1ULL,
    model_valid=0xC0296A2EDF545E92ULL, model_ped=0x75816577FEA6DAD5ULL, create_ped=0xD49F9B0955C367DEULL, create_object=0x509D5878EB39E842ULL, entity_type=0x8ACD366038D14505ULL,
    get_variation=0xB3924ECD70E095DCULL,
    get_plate=0xF11BC2DD9A3E7195ULL, set_plate=0x9088EB5A43FFB0A1ULL,
    extra_on=0xD2E6822DBFD6C8BDULL, set_extra=0x7EE3A3C5E4A40CC9ULL, extra_exists=0x1262D55792428154ULL,
    get_colours=0xA19435F193E081ACULL, set_colours=0x4F1D4BE3A7F24601ULL,
    get_extra_colours=0x3BC4245933A166F7ULL, set_extra_colours=0x2036F561ADD12E33ULL,
    velocity=0x1C99BB7B6E96D16FULL,
    exists=0x7239B21A38F536BAULL, model=0x9F47B058362C84B5ULL, occupied=0xADCDE75E1C60F32DULL;
}
inline constexpr bool slot_valid(int slot) noexcept {return slot>=0&&slot<50&&(slot<17||slot>22);}
inline bool tuning_action(VehicleAction a) noexcept {
    switch(a.kind){
    case VehicleKind::ModSlot:return slot_valid(a.slot)&&a.selection>=-1&&a.selection<=1024;
    case VehicleKind::Turbo:return true;
    case VehicleKind::PlateStyle:return a.selection>=0&&a.selection<=12;
    case VehicleKind::VehicleExtra:return a.slot>=0&&a.slot<=20;
    case VehicleKind::ToggleVehicleMod:return a.slot==20||a.slot==22;
    case VehicleKind::PaintColours:case VehicleKind::ExtraColours:return a.slot>=0&&a.slot<=255&&a.selection>=0&&a.selection<=255;
    case VehicleKind::WindowTint:return a.selection>=0&&a.selection<=6;
    case VehicleKind::WheelType:return a.selection>=0&&a.selection<=12;
    case VehicleKind::Livery:return a.selection>=0&&a.selection<=1024;
    case VehicleKind::MaxPerformance:return true;
    default:return false;
    }
}
inline constexpr bool spawn_action(VehicleKind k) noexcept {return k==VehicleKind::Spawn||k==VehicleKind::SpawnPed||k==VehicleKind::SpawnObject;}
inline bool scene_position_valid(const std::array<float,3>& pos,const GameSnapshot& s) noexcept {
    if(!std::isfinite(s.x)||!std::isfinite(s.y)||!std::isfinite(s.z))return false;
    for(auto v:pos)if(!std::isfinite(v)||std::abs(v)>20000.f)return false;
    if(std::abs(pos[2])>3000.f)return false;
    const float dx=pos[0]-s.x,dy=pos[1]-s.y,dz=pos[2]-s.z;
    const float d2=dx*dx+dy*dy+dz*dz;return d2>=16.f&&d2<=6400.f;
}
inline bool spawn_valid(VehicleAction a,const GameSnapshot& s) noexcept {
    if(!spawn_action(a.kind)||!s.spawn_available||!s.player_valid||!s.writes_enabled||s.in_vehicle||!a.model||a.model>0xffffffffULL||!std::isfinite(a.value))return false;
    switch(a.placement){
    case SpawnPlacement::Nearby:return a.spawn_count==1;
    case SpawnPlacement::SceneObject:return a.kind==VehicleKind::SpawnObject&&a.spawn_count==1&&scene_position_valid(a.position,s);
    case SpawnPlacement::Launch:return a.kind==VehicleKind::Spawn&&a.spawn_count==1&&a.value>=10&&a.value<=100;
    case SpawnPlacement::Rain:return (a.kind==VehicleKind::Spawn||a.kind==VehicleKind::SpawnPed||a.kind==VehicleKind::SpawnObject)&&a.spawn_count>=1&&a.spawn_count<=8&&a.value>=10&&a.value<=40;
    }
    return false;
}

template<class Int> std::optional<std::array<int,2>> read_colours(uint64_t h,uint64_t v,Int integer) noexcept {
    alignas(8) int a=-1;alignas(8) int b=-1;
    auto r=integer(h,{v,reinterpret_cast<uint64_t>(&a),reinterpret_cast<uint64_t>(&b)});
    if(!r||a<0||a>255||b<0||b>255)return {};
    return std::array<int,2>{a,b};
}

template<class Call,class Int,class Cell>
bool tune(VehicleAction a,uint64_t v,Call call,Int integer,Cell cell) noexcept {
    if(!tuning_action(a))return false;
    if(a.kind==VehicleKind::PlateStyle)return call(hash::set_plate,{v,cell(a.selection)})&&integer(hash::get_plate,{v})==a.selection;
    if(a.kind==VehicleKind::VehicleExtra)return integer(hash::extra_exists,{v,cell(a.slot)})==1&&call(hash::set_extra,{v,cell(a.slot),!a.on})&&integer(hash::extra_on,{v,cell(a.slot)})==int(a.on);
    if(a.kind==VehicleKind::PaintColours||a.kind==VehicleKind::ExtraColours){
        const bool extra=a.kind==VehicleKind::ExtraColours;
        if(!call(extra?hash::set_extra_colours:hash::set_colours,{v,cell(a.slot),cell(a.selection)}))return false;
        return read_colours(extra?hash::get_extra_colours:hash::get_colours,v,integer)==std::array<int,2>{a.slot,a.selection};
    }
    if(a.kind==VehicleKind::WindowTint)return call(hash::set_tint,{v,cell(a.selection)})&&integer(hash::get_tint,{v})==a.selection;
    if(a.kind==VehicleKind::WheelType)return call(hash::set_wheels,{v,cell(a.selection)})&&integer(hash::get_wheels,{v})==a.selection;
    if(a.kind==VehicleKind::Livery){const auto count=integer(hash::livery_count,{v});return count&&a.selection<*count&&call(hash::set_livery,{v,cell(a.selection)})&&integer(hash::get_livery,{v})==a.selection;}
    const auto kits=integer(hash::kit_count,{v});if(!kits||*kits<=0||!call(hash::mod_kit,{v,0}))return false;
    const auto mod=[&](int slot,int selection,bool custom=false){const auto count=integer(hash::mod_count,{v,cell(slot)});const bool wheel=(slot==23||slot==24)&&selection>=0;return count&&*count>0&&selection<*count&&call(hash::set_mod,{v,cell(slot),cell(selection),wheel&&custom})&&integer(hash::get_mod,{v,cell(slot)})==selection&&(!wheel||integer(hash::get_variation,{v,cell(slot)})==int(custom));};
    if(a.kind==VehicleKind::ModSlot)return mod(a.slot,a.selection,a.on);
    if(a.kind==VehicleKind::Turbo||a.kind==VehicleKind::ToggleVehicleMod){const auto slot=a.kind==VehicleKind::Turbo?18:a.slot;return call(hash::toggle_mod,{v,cell(slot),a.on})&&integer(hash::get_toggle,{v,cell(slot)})==int(a.on);}
    if(a.kind==VehicleKind::MaxPerformance){bool any=false,ok=true;for(int slot:{11,12,13,15,16}){const auto count=integer(hash::mod_count,{v,cell(slot)});if(!count){ok=false;continue;}if(*count>0){any=true;ok=mod(slot,*count-1)&&ok;}}return any&&ok;}
    return false;
}
template<class Int,class Cell>
ModReadback inspect(const GameSnapshot& s,Int integer,Cell cell) noexcept {
    ModReadback out;out.counts.fill(-1);out.selections.fill(-2);
    const auto v=s.vehicle_low;if(!v||!s.vehicle_model||!s.vehicle_valid)return out;
    auto read=[&](uint64_t h,std::initializer_list<uint64_t> args,int lo,int hi,int fallback){auto n=integer(h,args);return n&&*n>=lo&&*n<=hi?*n:fallback;};
    out.vehicle=v;out.model=s.vehicle_model;
    for(int slot=0;slot<50;++slot){if(!slot_valid(slot))continue;
        const int n=read(hash::mod_count,{v,cell(slot)},0,1025,-1);out.counts[slot]=n;
        if(n>0)out.selections[slot]=read(hash::get_mod,{v,cell(slot)},-1,n-1,-2);
    }
    out.wheels=read(hash::get_wheels,{v},0,12,-1);out.tint=read(hash::get_tint,{v},0,6,-1);
    const int lc=read(hash::livery_count,{v},0,1025,-1);if(lc>0)out.livery=read(hash::get_livery,{v},-1,lc-1,-2);
    out.turbo=read(hash::get_toggle,{v,18},0,1,-1);
    out.tyre_smoke=read(hash::get_toggle,{v,20},0,1,-1);out.xenon=read(hash::get_toggle,{v,22},0,1,-1);
    out.plate=read(hash::get_plate,{v},0,12,-1);
    for(int slot=23;slot<=24;++slot)if(out.selections[slot]>=0)out.wheel_variation[slot-23]=read(hash::get_variation,{v,cell(slot)},0,1,-1);
    for(int i=0;i<=20;++i)if(integer(hash::extra_exists,{v,cell(i)})==1)out.extras[i]=read(hash::extra_on,{v,cell(i)},0,1,-1);
    if(auto c=read_colours(hash::get_colours,v,integer)){out.primary=(*c)[0];out.secondary=(*c)[1];}
    if(auto c=read_colours(hash::get_extra_colours,v,integer)){out.pearl=(*c)[0];out.wheel_colour=(*c)[1];}
    out.valid=out.wheels>=0||out.tint>=0||std::any_of(out.counts.begin(),out.counts.end(),[](int n){return n>0;});
    return out;
}
struct SpawnJob {
    using Clock=std::chrono::steady_clock;
    uint32_t model=0; uint64_t ped=0; uint32_t player_model=0; int player=-1; bool requested=false,ground=true;
    Clock::time_point deadline{};
    VehicleKind kind=VehicleKind::Spawn;
    SpawnPlacement placement=SpawnPlacement::Nearby;
    unsigned count=1,created=0;
    float magnitude=0;
    Clock::time_point next{};
    std::array<float,3> position{};
    bool busy() const noexcept{return model!=0;}
    void clear() noexcept{*this={};}
};
enum class SpawnResult { Pending, Success, Failed };

struct SpawnObserver {void operator()(uint32_t,uint32_t,VehicleKind) const noexcept {}};
template<class Call,class Int,class Float,class Cell,class Observer=SpawnObserver>
SpawnResult advance(SpawnJob& j,const GameSnapshot& s,int player,Call call,Int integer,Float f,Cell cell,Observer observe={}) noexcept {
    if(!j.busy())return SpawnResult::Failed;
    const auto m=uint64_t(j.model);
    auto finish=[&](SpawnResult result){if(j.requested)call(hash::release,{m});j.clear();return result;};

    if(!s.player_valid||!s.writes_enabled||!s.spawn_available){j.clear();return SpawnResult::Failed;}
    if(s.in_vehicle||s.ped_low!=j.ped||s.model!=j.player_model||player!=j.player||SpawnJob::Clock::now()>j.deadline)return finish(SpawnResult::Failed);
    if(j.placement==SpawnPlacement::SceneObject&&(j.kind!=VehicleKind::SpawnObject||j.count!=1||!scene_position_valid(j.position,s)))return finish(SpawnResult::Failed);
    if(j.next!=SpawnJob::Clock::time_point{}&&SpawnJob::Clock::now()<j.next)return SpawnResult::Pending;
    if(!j.requested){
        if(integer(hash::model_exists,{m})!=1)return finish(SpawnResult::Failed);
        if(j.kind==VehicleKind::Spawn){if(integer(hash::model_vehicle,{m})!=1||(integer(hash::model_car,{m})!=1&&integer(hash::model_bike,{m})!=1))return finish(SpawnResult::Failed);}
        else if(j.kind==VehicleKind::SpawnPed){if(integer(hash::model_valid,{m})!=1||integer(hash::model_ped,{m})!=1)return finish(SpawnResult::Failed);}
        else if(j.kind==VehicleKind::SpawnObject){if(integer(hash::model_valid,{m})!=1||integer(hash::model_ped,{m})!=0||integer(hash::model_vehicle,{m})!=0)return finish(SpawnResult::Failed);}
        else return finish(SpawnResult::Failed);
        if(!call(hash::request_model,{m}))return finish(SpawnResult::Failed);j.requested=true;
    }
    const auto ready=integer(hash::loaded,{m});if(!ready)return finish(SpawnResult::Failed);if(*ready!=1)return SpawnResult::Pending;
    const float angle=s.heading*0.01745329252f;
    float x=s.x-6.f*std::sin(angle),y=s.y+6.f*std::cos(angle),z=s.z;
    if(j.placement==SpawnPlacement::SceneObject){x=j.position[0];y=j.position[1];z=j.position[2];}
    if(j.placement==SpawnPlacement::Launch){x=s.x-10.f*std::sin(angle);y=s.y+10.f*std::cos(angle);z=s.z+2.f;}
    if(j.placement==SpawnPlacement::Rain){const float a=angle+float(j.created)*2.39996323f;const float r=12.f+float(j.created%3)*3.f;x=s.x-r*std::sin(a);y=s.y+r*std::cos(a);z=s.z+j.magnitude;}
    if(!std::isfinite(x)||!std::isfinite(y)||!std::isfinite(z))return finish(SpawnResult::Failed);
    if(integer(hash::occupied,{f(x),f(y),f(z),f(3.f),0,1,1,0,0,cell(0),0})!=0)return finish(SpawnResult::Failed);
    const auto handle=j.kind==VehicleKind::SpawnPed?integer(hash::create_ped,{4,m,f(x),f(y),f(z),f(s.heading),0,0}):
        j.kind==VehicleKind::SpawnObject?integer(hash::create_object,{m,f(x),f(y),f(z),0,0,1}):integer(hash::create,{m,f(x),f(y),f(z),f(s.heading),0,0,0});
    if(!handle||!*handle)return finish(SpawnResult::Failed);
    const auto v=cell(*handle);
    if(integer(hash::exists,{v})!=1||integer(hash::model,{v})!=std::bit_cast<int32_t>(j.model))return finish(SpawnResult::Failed);
    if(j.kind!=VehicleKind::Spawn&&integer(hash::entity_type,{v})!=(j.kind==VehicleKind::SpawnPed?1:3))return finish(SpawnResult::Failed);
    observe(static_cast<uint32_t>(*handle),j.model,j.kind);
    if(j.placement==SpawnPlacement::Launch){if(!call(hash::velocity,{v,f(-std::sin(angle)*j.magnitude),f(std::cos(angle)*j.magnitude),f(2.f)}))return finish(SpawnResult::Failed);}
    else if(j.kind==VehicleKind::Spawn&&j.ground&&j.placement==SpawnPlacement::Nearby)call(hash::ground,{v,f(5.f)});
    ++j.created;
    if(j.created<j.count){j.next=SpawnJob::Clock::now()+std::chrono::milliseconds(350);return SpawnResult::Pending;}
    return finish(SpawnResult::Success);
}
inline constexpr uint32_t model_hash(std::string_view s) noexcept {
    uint32_t h=0;for(unsigned char c:s){if(c>='A'&&c<='Z')c+=32;h+=c;h+=h<<10;h^=h>>6;}h+=h<<3;h^=h>>11;h+=h<<15;return h;
}
}

#pragma once
#include "core/custom_underglow.hpp"
#include "core/native_invoker.hpp"
#include <algorithm>
#include <cmath>
#include <limits>
namespace aurora::vi_custom_underglow {
using custom_underglow::Settings; using custom_underglow::Status; using custom_underglow::Effect;
using native::Guid; using native::Vec3;
inline constexpr native::Hash offset_hash=0x4F1ED7B7E7660CD7ULL, light_hash=0xF206D80B2D261FB3ULL, dimensions_hash=0x2FAB58182347222AULL;
inline constexpr std::array hashes{offset_hash,light_hash,dimensions_hash};
inline bool same_owner(Guid a,Guid b) noexcept {return a.low==b.low&&a.high==b.high;}
inline bool valid_guid(Guid a) noexcept {return a.low||a.high;}
inline bool finite(Vec3 p) noexcept {return std::isfinite(p.x)&&std::isfinite(p.y)&&std::isfinite(p.z)&&std::abs(p.x)<1e7f&&std::abs(p.y)<1e7f&&std::abs(p.z)<1e7f;}
inline bool valid(Settings s) noexcept {
    auto between=[](float f,float a,float b){return std::isfinite(f)&&f>=a&&f<=b;};
    return s.mask>0&&s.mask<=15&&between(s.intensity,.1f,1000.f)&&between(s.radius,.25f,30.f)&&between(s.height,.05f,1.5f)&&between(s.width_scale,.4f,2.f)&&between(s.length_scale,.4f,2.f)&&between(s.speed,.1f,5.f)&&static_cast<unsigned>(s.effect)<=3&&static_cast<unsigned>(s.density)<=2;
}
struct Footprint {float half_width=1.f, half_length=2.3f, bottom=-.8f; bool measured=false;};
inline Footprint footprint(Vec3 mn,Vec3 mx) noexcept {
    const float w=mx.x-mn.x,l=mx.y-mn.y,h=mx.z-mn.z;
    if(!finite(mn)||!finite(mx)||w<.3f||w>6.f||l<.5f||l>20.f||h<.3f||h>8.f||mn.z>=0||mn.z< -4.f||std::abs(mn.x)>4.f||std::abs(mx.x)>4.f||std::abs(mn.y)>12.f||std::abs(mx.y)>12.f)return {};
    return {std::max(std::abs(mn.x),std::abs(mx.x)),std::max(std::abs(mn.y),std::abs(mx.y)),mn.z,true};
}
struct Point {Vec3 pos{};unsigned channel=0;};
struct PointLayout {std::array<Point,custom_underglow::max_lights> values{};unsigned count=0;};
inline PointLayout points(Footprint f,Settings s) noexcept {
    PointLayout out;
    if(!valid(s))return out;
    const float x=f.half_width*.82f*s.width_scale,y=f.half_length*.72f*s.length_scale,z=f.bottom+s.height;
    const unsigned sides=custom_underglow::side_count(s.density),ends=custom_underglow::end_count(s.density);
    auto along=[](unsigned j,unsigned n,float extent){return n==1?0.f:extent*(2.f*static_cast<float>(j)/static_cast<float>(n-1)-1.f);};
    auto add=[&](float px,float py,unsigned ch){out.values[out.count++]={{px,py,z,0},ch};};
    if(s.mask&1u)for(unsigned j=0;j<sides;++j)add(-x,along(j,sides,y),1);
    if(s.mask&2u)for(unsigned j=0;j<sides;++j)add(x,along(j,sides,y),2);

    if(s.mask&4u)for(unsigned j=0;j<ends;++j)add(along(j,ends,x*.75f),y,4);
    if(s.mask&8u)for(unsigned j=0;j<ends;++j)add(along(j,ends,x*.75f),-y,8);
    return out;
}
inline std::array<std::uint8_t,3> colour(Settings s,double sec) noexcept {
    if(s.effect!=Effect::Rainbow)return s.rgb;
    const double h=std::fmod(sec*s.speed*.2,1.0)*6.0;
    auto v=[&](double n){return static_cast<std::uint8_t>(std::lround(255.*std::clamp(std::abs(std::fmod(h+n,6.)-3.)-1.,0.,1.)));};
    return {v(0),v(4),v(2)};
}
inline float intensity(Settings s,double sec) noexcept {
    const double phase=sec*s.speed*6.283185307179586;
    if(s.effect==Effect::Pulse)return s.intensity*(std::sin(phase)>0?1.f:.15f);
    if(s.effect==Effect::Breathing)return s.intensity*static_cast<float>(.25+.75*(.5+.5*std::sin(phase)));
    return s.intensity;
}
class Controller {
    Settings settings_{}; Status status_{}; Guid ped_{},vehicle_{}; std::uint64_t model_=0,start_=0;
    int frame_=std::numeric_limits<int>::min(); bool dimensions_checked_=false; Footprint footprint_{};
public:
    Status status(bool available) const noexcept {auto s=status_;s.available=available;if(!available){s.active=false;s.lights=0;s.requested_lights=0;s.message="Custom underglow native contracts unavailable";}return s;}
    bool active() const noexcept{return status_.active;}
    bool needs_frame(int frame) const noexcept{return active()&&frame_!=frame;}
    void stop(const char* why="Custom underglow off") noexcept {status_={};status_.message=why;ped_={};vehicle_={};model_=0;dimensions_checked_=false;footprint_={};frame_=std::numeric_limits<int>::min();}
    bool start(Settings s,Guid ped,Guid vehicle,std::uint64_t model,std::uint64_t now) noexcept {
        if(!valid(s)||!valid_guid(ped)||!valid_guid(vehicle)||!model)return false;
        if(!status_.active||!same_owner(ped_,ped)||!same_owner(vehicle_,vehicle)||model_!=model){stop();start_=now;}
        settings_=s;status_.lights=0;status_.requested_lights=custom_underglow::light_count(s.density,s.mask);ped_=ped;vehicle_=vehicle;model_=model;status_.active=true;status_.message="Custom underglow waiting for frame";return true;
    }
    void pause() noexcept {status_.lights=0; if(status_.active){++status_.cadence.paused;status_.message="Custom underglow waiting for live vehicle";}}
    void duplicate_frame() noexcept {++status_.cadence.duplicates;}
    void wrong_thread() noexcept {++status_.cadence.wrong_thread;}
    void tick(native::Invoker& inv,Guid ped,Guid vehicle,std::uint64_t model,int frame,std::uint64_t now,bool dims) noexcept {
        if(!active())return;
        if(!same_owner(ped_,ped)||!same_owner(vehicle_,vehicle)||model_!=model){stop("Custom underglow stopped: vehicle or character changed");return;}
        if(frame_==frame){duplicate_frame();return;}frame_=frame;
        if(!dimensions_checked_){dimensions_checked_=true;if(dims){alignas(16) std::array<float,8> mn{},mx{};
            if(inv.invoke<void>(dimensions_hash,model,native::ptr(mn.data()),native::ptr(mx.data())))footprint_=footprint({mn[0],mn[1],mn[2],0},{mx[0],mx[1],mx[2],0});}}
        status_.measured_dimensions=footprint_.measured;
        const double t=now>=start_?static_cast<double>(now-start_)/1000.:0.; const auto rgb=colour(settings_,t);
        std::array<Vec3,custom_underglow::max_lights> world{};unsigned count=0;
        const auto layout=points(footprint_,settings_);


        bool affine=false; Vec3 origin{},x{},y{},z{};
        if(layout.count>4){
            auto a=inv.invoke<Vec3>(offset_hash,vehicle,Vec3{0,0,0,0});
            auto b=inv.invoke<Vec3>(offset_hash,vehicle,Vec3{1,0,0,0});
            auto c=inv.invoke<Vec3>(offset_hash,vehicle,Vec3{0,1,0,0});
            auto d=inv.invoke<Vec3>(offset_hash,vehicle,Vec3{0,0,1,0});
            if(a&&b&&c&&d&&finite(a.value)&&finite(b.value)&&finite(c.value)&&finite(d.value)){
                origin=a.value;auto sub=[&](Vec3 v){return Vec3{v.x-origin.x,v.y-origin.y,v.z-origin.z,0};};
                x=sub(b.value);y=sub(c.value);z=sub(d.value);
                auto dot=[](Vec3 a,Vec3 b){return a.x*b.x+a.y*b.y+a.z*b.z;};
                auto unit=[&](Vec3 a){return std::abs(dot(a,a)-1.f)<.04f;};
                affine=unit(x)&&unit(y)&&unit(z)&&std::abs(dot(x,y))<.04f&&std::abs(dot(x,z))<.04f&&std::abs(dot(y,z))<.04f;
            }
        }
        for(unsigned k=0;k<layout.count;++k){const auto& p=layout.values[k];
            if(affine){Vec3 v{origin.x+x.x*p.pos.x+y.x*p.pos.y+z.x*p.pos.z,origin.y+x.y*p.pos.x+y.y*p.pos.y+z.y*p.pos.z,origin.z+x.z*p.pos.x+y.z*p.pos.y+z.z*p.pos.z,0};
                if(!finite(v)){stop("Custom underglow stopped: light placement failed");return;}world[count++]=v;}
            else {auto r=inv.invoke<Vec3>(offset_hash,vehicle,p.pos);if(!r||!finite(r.value)){stop("Custom underglow stopped: light placement failed");return;}world[count++]=r.value;}
        }
        for(unsigned j=0;j<count;++j)if(!inv.invoke<void>(light_hash,world[j],int(rgb[0]),int(rgb[1]),int(rgb[2]),settings_.radius,intensity(settings_,t))){stop("Custom underglow stopped: draw native failed");return;}
        status_.lights=count;status_.cadence.submitted_frame(frame,now);status_.message="Custom underglow draw calls submitted";
    }
};
}

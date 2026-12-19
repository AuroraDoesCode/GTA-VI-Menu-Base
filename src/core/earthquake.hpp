#pragma once

#include "core/black_hole.hpp"
#include "core/singularity.hpp"




namespace aurora::earthquake {
using black_hole::EntityKind;
using black_hole::Settings;
using black_hole::Time;
using black_hole::Vec3;

constexpr uint32_t mix(uint32_t n) noexcept {
    n ^= n >> 16; n *= 0x7feb352du;
    n ^= n >> 15; n *= 0x846ca68bu;
    return n ^ (n >> 16);
}
constexpr float unit(uint32_t seed) noexcept {return float(mix(seed)&0x00ffffffu)/16777216.f;}
constexpr uint32_t seed(uint64_t low,uint64_t high=0) noexcept {
    return mix(uint32_t(low)^mix(uint32_t(low>>32))^mix(uint32_t(high))^mix(uint32_t(high>>32)));
}
inline float attenuation(Settings s,Vec3 epicentre,Vec3 pos) noexcept {
    if(!black_hole::valid(s)||s.mode!=black_hole::Mode::Earthquake||!black_hole::finite(epicentre)||!black_hole::finite(pos))return 0.f;
    const auto d=black_hole::length(pos-epicentre);
    if(!std::isfinite(d)||d>s.reach)return 0.f;
    return 1.f-.6f*std::clamp(d/s.reach,0.f,1.f);
}
inline float camera_intensity(Settings s,Vec3 epicentre,Vec3 player) noexcept {
    if(!s.quake_camera)return 0.f;
    return std::min(1.5f,s.quake_strength*.15f*attenuation(s,epicentre,player));
}



inline std::optional<Vec3> impulse(Settings s,Vec3 epicentre,Vec3 pos,EntityKind kind,uint32_t pulse,uint32_t entity) noexcept {
    const float fade=attenuation(s,epicentre,pos);
    if(fade<=0||kind==EntityKind::Prop||!black_hole::affects(s,kind))return {};
    const bool ped=kind==EntityKind::Ped;
    const float strength=s.quake_strength*fade;
    const uint32_t key=mix(entity^mix(pulse+0x9e3779b9u));
    const float chance=ped?std::clamp(.065f*strength,.04f,.45f):std::clamp(.24f+.03f*strength,.2f,.54f);
    if(unit(key)>chance)return {};
    constexpr float tau=6.28318530718f;
    const float wave=unit(pulse/2u+0x5ea1b123u)*tau+(pulse%2u?3.14159265359f:0.f);
    const float angle=wave+(unit(key+1)-.5f)*1.4f;
    const float slide=strength*(ped?.50f:.32f)*(.65f+.35f*unit(key+2));
    const float hop=std::min(ped?3.8f:3.4f,strength*(ped?.65f:.40f)*(.70f+.30f*unit(key+3)));
    return Vec3{std::cos(angle)*slide,std::sin(angle)*slide,hop};
}
struct Due {bool pulse=false,jolt=false;uint32_t serial=0;};
class Schedule {
    Time next_pulse_{},next_camera_{};
    uint32_t serial_=0,camera_serial_=0;
public:
    void reset() noexcept {*this={};}

    Due take(Settings s,Time now,bool shake) noexcept {
        Due result{};
        if(!black_hole::valid(s)||s.mode!=black_hole::Mode::Earthquake)return result;
        if(now>=next_pulse_){
            result.pulse=true;result.serial=++serial_;
            const float jitter=.85f+.30f*unit(serial_+0xa28f1531u);
            next_pulse_=now+std::chrono::milliseconds(static_cast<int>(1000.f*jitter/s.quake_rate));
        }
        if(shake&&s.quake_camera&&now>=next_camera_){
            result.jolt=true;
            next_camera_=now+std::chrono::milliseconds(350+static_cast<int>(300.f*unit(++camera_serial_+0x559a23u)));
        }
        return result;
    }
};



template<class Id,size_t N=128> class Cooldowns {
    struct Entry {Id id{};Time until{};};
    std::array<Entry,N> entries_{};
public:
    void reset() noexcept {entries_={};}
    bool ready(Id id,Time now) const noexcept {
        bool free=false;
        for(const auto& e:entries_){
            if(e.until<=now)free=true;
            else if(black_hole::same_id(e.id,id))return false;
        }
        return free;
    }
    void record(Id id,EntityKind kind,Time now) noexcept {
        for(auto& e:entries_)if(e.until<=now){
            e={id,now+std::chrono::milliseconds(kind==EntityKind::Ped?950:850)};return;
        }
    }
};
template<class Id> struct State {
    Schedule schedule;
    Cooldowns<Id> cooldowns;
    void reset() noexcept {schedule.reset();cooldowns.reset();}
};
}

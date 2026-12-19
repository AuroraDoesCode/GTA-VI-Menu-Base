#pragma once
#include "core/game_api.hpp"
#include <cmath>
namespace aurora {
inline bool valid_fuel_fraction(float fraction) noexcept {
    return std::isfinite(fraction)&&fraction>=0.f&&fraction<=1.f;
}


inline void attach_speedometer_fuel(GameSnapshot& speed,const GameSnapshot& source,std::uint64_t source_age_ms) noexcept {
    speed.vehicle_fuel_fraction=-1.f;
    if(source_age_ms>500||!source.player_valid||!source.vehicle_valid||!source.in_vehicle||
       !speed.player_valid||!speed.vehicle_valid||!speed.in_vehicle||
       (!speed.vehicle_low&&!speed.vehicle_high)||(!speed.ped_low&&!speed.ped_high)||
       speed.vehicle_low!=source.vehicle_low||speed.vehicle_high!=source.vehicle_high||
       speed.ped_low!=source.ped_low||speed.ped_high!=source.ped_high||
       !valid_fuel_fraction(source.vehicle_fuel_fraction))return;
    speed.vehicle_fuel_fraction=source.vehicle_fuel_fraction;
}

struct SpeedometerFeed {
    GameSnapshot value{};
    std::uint64_t stamp{}, sequence{};
    bool published{};
    void clear() noexcept { value = {}; stamp = 0; published = false; }
    void publish(GameSnapshot sample, std::uint64_t now) noexcept {
        sample.ticks = ++sequence;
        sample.sample_age_ms = 0;
        value = sample;
        stamp = now;
        published = true;
    }
    GameSnapshot read(std::uint64_t now) const noexcept {
        if (!published || now < stamp) return {};
        auto sample = value;
        sample.sample_age_ms = now - stamp;
        if (sample.sample_age_ms > 2000) sample.player_valid = false;
        return sample;
    }
};
struct SpeedometerFrameGate {
    std::int32_t last{};
    bool seen{};
    bool accept(std::int32_t frame) noexcept {
        if (seen && frame == last) return false;
        last = frame; seen = true; return true;
    }
};
}

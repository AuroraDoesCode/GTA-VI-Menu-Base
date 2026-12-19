#pragma once
#include "core/vehicle_tuning.hpp"
#include "neon.hpp"
namespace aurora::vi_neon {


struct Follow {
    vehicle_tuning::Target target{};
    std::uint64_t packed=0,since=0;
    bool valid=false,illuminate=false,attempted=false;
    void remember(vehicle_tuning::Target t,std::uint64_t p,bool light) noexcept {
        if(!t.valid()||!vi_neon::valid(p))return;
        if(!(p>>24)){*this={};return;}
        target=t;packed=p;illuminate=light;valid=true;attempted=true;since=0;
    }
    bool due(vehicle_tuning::Target t,std::uint64_t now,bool enabled) noexcept {
        if(!valid||!enabled)return false;
        if(!t.valid()){

            target.low=target.high=target.model=0;attempted=false;since=0;return false;
        }
        if(t.ped_low!=target.ped_low||t.ped_high!=target.ped_high){*this={};return false;}
        if(t!=target){target=t;since=now;attempted=false;return false;}
        if(attempted||now-since<300)return false;
        attempted=true;return true;
    }
};
}

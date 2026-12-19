#include "core/earthquake.hpp"
#include "core/native_context.hpp"
#include <cassert>
#include <cmath>
#include <iostream>

using namespace aurora;
namespace bh=black_hole;
namespace eq=earthquake;
using namespace std::chrono_literals;

int main(){
    bh::Settings s;s.mode=bh::Mode::Earthquake;s.reach=60;s.quake_strength=4;s.quake_rate=5;
    assert(bh::valid(s)&&bh::placement_height(s)==0);
    assert(!bh::velocity(s,{}, {1,2,3})&&!bh::velocity(s,{}, {1,2,3},true));
    auto invalid=s;invalid.quake_strength=NAN;assert(!bh::valid(invalid));invalid=s;invalid.quake_rate=0;assert(!bh::valid(invalid));
    assert(eq::attenuation(s,{},{})==1.f);
    assert(std::abs(eq::attenuation(s,{}, {60,0,0})-.4f)<.001f);
    assert(eq::attenuation(s,{}, {61,0,0})==0.f);
    assert(std::abs(eq::camera_intensity(s,{},{})-.6f)<.001f);
    assert(eq::camera_intensity(s,{}, {100,0,0})==0.f);
    invalid=s;invalid.quake_camera=false;assert(eq::camera_intensity(invalid,{},{})==0.f);
    auto strongest=s;strongest.quake_strength=10;
    assert(eq::camera_intensity(strongest,{},{})==1.5f);


    for(auto kind:{bh::EntityKind::Ped,bh::EntityKind::Vehicle}){
        unsigned count=0,shared=0;bool pos=false,neg=false;
        for(uint32_t n=1;n<=500;++n){
            auto f=eq::impulse(strongest,{},{},kind,n,eq::seed(77,123));
            auto far=eq::impulse(strongest,{}, {60,0,0},kind,n,eq::seed(77,123));
            if(f){++count;pos|=f->x>0;neg|=f->x<0;
                assert(bh::finite(*f)&&f->z>0&&f->z<=3.8f&&std::hypot(f->x,f->y)<=5.f+.001f);}
            if(f&&far){++shared;assert(std::hypot(far->x,far->y)<std::hypot(f->x,f->y)&&far->z<=f->z);}
            assert(!eq::impulse(strongest,{}, {61,0,0},kind,n,77));
            assert(!eq::impulse(strongest,{},{},bh::EntityKind::Prop,n,77));
        }
        assert(count>20&&count<500&&shared>10&&pos&&neg);
    }
    s.affects=bh::Affects::Peds;
    for(uint32_t n=1;n<100;++n)assert(!eq::impulse(s,{},{},bh::EntityKind::Vehicle,n,123));

    eq::Schedule clock;const auto start=bh::Time{}+1s;
    auto due=clock.take(s,start,true);assert(due.pulse&&due.jolt&&due.serial==1);
    due=clock.take(s,start,true);assert(!due.pulse&&!due.jolt);
    due=clock.take(s,start+20ms,true);assert(!due.pulse&&!due.jolt);
    due=clock.take(s,start+250ms,true);assert(due.pulse&&!due.jolt&&due.serial==2);

    due=clock.take(s,start+60s,true);assert(due.pulse&&due.jolt&&due.serial==3);
    due=clock.take(s,start+60s,true);assert(!due.pulse&&!due.jolt);
    clock.reset();s.quake_camera=false;due=clock.take(s,start,true);assert(due.pulse&&!due.jolt&&due.serial==1);

    eq::Cooldowns<native::Guid,2> cooldown;
    native::Guid a{1,7},b{1,8},c{1,9};
    assert(cooldown.ready(a,start));cooldown.record(a,bh::EntityKind::Ped,start);
    assert(!cooldown.ready(a,start+900ms)&&cooldown.ready(b,start));
    cooldown.record(b,bh::EntityKind::Vehicle,start);
    assert(!cooldown.ready(c,start+100ms)&&cooldown.ready(c,start+850ms));
    assert(!cooldown.ready(a,start+900ms)&&cooldown.ready(a,start+950ms));
    cooldown.reset();assert(cooldown.ready(a,start));
    std::cout<<"Earthquake: pulse and jolt schedules, force bounds, falloff, no backlog, full-identity cooldowns passed\n";
}

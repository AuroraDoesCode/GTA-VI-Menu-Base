#include "ui/hud_tools.hpp"
#include "ui/frame_pacing.hpp"
#include "core/speedometer_feed.hpp"
#include <cassert>
#include <cmath>
#include <limits>
#include <iostream>
#include <string_view>
using namespace aurora;
int main(){
    ui::Journey j;
    GameSnapshot s; s.player_valid=s.vehicle_valid=s.in_vehicle=true;
    s.vehicle_low=1; s.vehicle_model=100; s.vehicle_speed=10;
    j.observe(s,.1f); j.observe(s,.1f);
    assert(std::abs(j.distance_m-1.)<.0001 && std::abs(j.average_mps()-10)<.0001);
    s.vehicle_speed=20; j.observe(s,.1f); assert(std::abs(j.distance_m-2.5)<.0001 && j.peak_mps==20.f);
    s.sample_age_ms=501; j.observe(s,.1f); assert(!j.tracking);
    s.sample_age_ms=0; j.observe(s,.1f); assert(j.tracking && std::abs(j.distance_m-2.5)<.0001);
    j.observe(s,1.f); assert(std::abs(j.distance_m-2.5)<.0001);
    s.vehicle_low=2; j.observe(s,.1f); assert(j.distance_m==0. && j.peak_mps==20.f);
    s.vehicle_speed=std::numeric_limits<float>::quiet_NaN(); j.observe(s,.1f); assert(!j.tracking);
    j.reset(); assert(j.peak_mps==0 && !j.tracking);
    assert(std::abs(ui::display_speed(10,0)-36.f)<.001f && std::abs(ui::display_speed(10,1)-22.36936f)<.001f && ui::display_speed(10,2)==10.f);

    GameSnapshot fast{},full{};
    fast.player_valid=fast.vehicle_valid=fast.in_vehicle=true;
    fast.ped_low=10;fast.ped_high=11;fast.vehicle_low=20;fast.vehicle_high=21;
    fast.vehicle_speed=5.f;fast.ticks=1;
    full=fast;full.vehicle_fuel_fraction=.72f;
    attach_speedometer_fuel(fast,full,200);assert(fast.vehicle_fuel_fraction==.72f);
    ui::SpeedometerState fuel_hud;fuel_hud.observe(fast,GameTarget::GtaVI,0.,true);
    assert(fuel_hud.visible&&fuel_hud.fuel_fraction==.72f);
    full.vehicle_fuel_fraction=0.f;attach_speedometer_fuel(fast,full,500);
    assert(fast.vehicle_fuel_fraction==0.f);++fast.ticks;fuel_hud.observe(fast,GameTarget::GtaVI,.2,true);
    assert(fuel_hud.fuel_fraction==0.f);
    attach_speedometer_fuel(fast,full,501);assert(fast.vehicle_fuel_fraction<0);
    ++fast.ticks;fuel_hud.observe(fast,GameTarget::GtaVI,.3,true);
    assert(fuel_hud.visible&&fuel_hud.fuel_fraction<0);
    full.vehicle_fuel_fraction=1.f;++full.vehicle_high;attach_speedometer_fuel(fast,full,0);
    assert(fast.vehicle_fuel_fraction<0);--full.vehicle_high;++full.ped_high;
    attach_speedometer_fuel(fast,full,0);assert(fast.vehicle_fuel_fraction<0);--full.ped_high;
    full.vehicle_fuel_fraction=std::numeric_limits<float>::quiet_NaN();attach_speedometer_fuel(fast,full,0);
    assert(fast.vehicle_fuel_fraction<0);full.vehicle_fuel_fraction=1.f;
    attach_speedometer_fuel(fast,full,0);++fast.ticks;fuel_hud.observe(fast,GameTarget::GtaVI,.4,true);
    assert(fuel_hud.fuel_fraction==1.f);fast.sample_age_ms=501;
    fuel_hud.observe(fast,GameTarget::GtaVI,.95,true);assert(fuel_hud.visible&&fuel_hud.stale&&fuel_hud.fuel_fraction<0);
    fast.sample_age_ms=0;fast.in_vehicle=false;attach_speedometer_fuel(fast,full,0);
    assert(fast.vehicle_fuel_fraction<0);
    ui::SpeedometerState hud;
    GameSnapshot h; h.player_valid=h.vehicle_valid=h.in_vehicle=true; h.vehicle_speed=12.f; h.ticks=1;
    hud.observe(h,GameTarget::GtaVI,0.,true); assert(hud.visible && !hud.stale && hud.speed==12.f);
    h.vehicle_valid=false; ++h.ticks; hud.observe(h,GameTarget::GtaVI,.3,true); assert(hud.visible && hud.stale && hud.speed==12.f);
    h.vehicle_valid=true; h.sample_age_ms=501; hud.observe(h,GameTarget::GtaVI,.7,true); assert(hud.visible && hud.stale);
    h.sample_age_ms=0; h.vehicle_speed=15; ++h.ticks; hud.observe(h,GameTarget::GtaVI,1.,true); assert(hud.visible && !hud.stale && hud.speed==15.f);

    h.in_vehicle=false; h.vehicle_valid=false; ++h.ticks;
    hud.observe(h,GameTarget::GtaVI,1.1,true); assert(hud.visible && hud.stale);
    h.sample_age_ms=300; hud.observe(h,GameTarget::GtaVI,1.4,true); assert(hud.visible && hud.exit_samples==1);
    h.sample_age_ms=0; h.in_vehicle=h.vehicle_valid=true; ++h.ticks;
    hud.observe(h,GameTarget::GtaVI,1.5,true); assert(hud.visible && !hud.stale && hud.exit_samples==0);
    assert(std::string_view(hud.last_interruption)=="Awaiting confirmed vehicle exit");

    h.in_vehicle=h.vehicle_valid=false; ++h.ticks; hud.observe(h,GameTarget::GtaVI,1.6,true);
    ++h.ticks; hud.observe(h,GameTarget::GtaVI,1.95,true); assert(hud.visible);
    ++h.ticks; hud.observe(h,GameTarget::GtaVI,2.3,true); assert(!hud.visible);
    assert(std::string_view(hud.reason)=="Confirmed vehicle exit");
    h.in_vehicle=h.vehicle_valid=true; ++h.ticks; hud.observe(h,GameTarget::GtaVI,3.,true); assert(hud.visible);


    hud.observe({},GameTarget::GtaVI,4.6,true); assert(hud.visible && hud.stale);
    hud.observe({},GameTarget::GtaVI,6.01,true); assert(!hud.visible);
    assert(std::string_view(hud.reason)=="Display hold expired");
    ++h.ticks; h.vehicle_speed=0.f; hud.observe(h,GameTarget::GtaVI,6.02,true); assert(hud.visible && !hud.stale && hud.speed==0.f);
    assert(std::string_view(hud.last_hide)=="Display hold expired");
    h.vehicle_valid=false; hud.observe(h,GameTarget::GtaVEnhanced,6.1,true); assert(!hud.visible);
    h.vehicle_valid=true; hud.observe(h,GameTarget::GtaVEnhanced,6.2,true); assert(hud.visible);
    h.in_vehicle=h.vehicle_valid=false; hud.observe(h,GameTarget::GtaVEnhanced,6.3,true); assert(hud.visible);
    hud.observe(h,GameTarget::GtaVEnhanced,6.6,true); assert(!hud.visible);
    h.in_vehicle=h.vehicle_valid=true; hud.observe(h,GameTarget::GtaVEnhanced,6.7,true); assert(hud.visible);
    hud.observe(h,GameTarget::GtaVEnhanced,6.8,false); assert(!hud.visible);
    ui::Journey vi_j;
    GameSnapshot v; v.player_valid=v.vehicle_valid=v.in_vehicle=true;
    v.vehicle_low=7; v.vehicle_high=8; v.vehicle_speed=10; v.ticks=1;
    vi_j.observe_published(v,0.,true);
    v.sample_age_ms=100; vi_j.observe_published(v,.1,true); assert(vi_j.distance_m==0.);
    v.sample_age_ms=0; ++v.ticks; v.vehicle_speed=20; vi_j.observe_published(v,.2,true);
    assert(std::abs(vi_j.distance_m-3.)<.0001 && vi_j.peak_mps==20.f);
    vi_j.observe_published({},.3,true); assert(!vi_j.tracking);
    ++v.ticks; vi_j.observe_published(v,.4,true); assert(std::abs(vi_j.distance_m-3.)<.0001);

    v.vehicle_model=42; v.ticks=100; vi_j.observe_published(v,.5,false);
    assert(std::abs(vi_j.distance_m-3.)<.0001 && vi_j.model==42);
    v.vehicle_model=0; v.ticks=4; vi_j.observe_published(v,.6,true);
    assert(std::abs(vi_j.distance_m-3.)<.0001 && vi_j.model==42);
    ++v.ticks; vi_j.observe_published(v,1.2,true); assert(std::abs(vi_j.distance_m-3.)<.0001);
    ++v.vehicle_low; ++v.ticks; vi_j.observe_published(v,1.3,true); assert(vi_j.distance_m==0.);
    using namespace std::chrono;
    assert(ui::remaining_frame_sleep(milliseconds(0)).count()==16);
    assert(ui::remaining_frame_sleep(milliseconds(10)).count()==6);
    assert(ui::remaining_frame_sleep(milliseconds(17)).count()==0);
    assert(ui::remaining_frame_sleep(milliseconds(33)).count()==0);
    ui::SpeedTelemetryMonitor meter;
    h.player_valid=h.vehicle_valid=h.in_vehicle=true; h.sample_age_ms=0; h.ticks=1;
    meter.observe(h,GameTarget::GtaVI,0.);
    for (int i=1;i<=60;++i) {
        h.ticks=1+i/3; h.sample_age_ms=0;
        meter.observe(h,GameTarget::GtaVI,double(i)/60.);
    }
    assert(meter.measured && std::abs(meter.hz-20.)<.0001);
    h.sample_age_ms=1100;
    meter.observe(h,GameTarget::GtaVI,2.);
    assert(meter.measured && meter.hz==0. && !meter.valid && meter.age_ms==1100);
    meter.observe(h,GameTarget::GtaVLegacy,2.1);
    assert(meter.age_known && !meter.measured && !meter.valid);
    h.sample_age_ms=0;
    hud.observe(h,GameTarget::GtaVLegacy,5.,true); assert(hud.visible);
    h.sample_age_ms=600;
    hud.observe(h,GameTarget::GtaVLegacy,5.6,true); assert(hud.visible && hud.stale);
    h.sample_age_ms=1600;
    hud.observe(h,GameTarget::GtaVLegacy,6.6,true); assert(!hud.visible);
    SpeedometerFeed feed;
    SpeedometerFrameGate gate;
    assert(!feed.read(0).player_valid);
    ui::SpeedTelemetryMonitor fast_meter;
    h.player_valid=h.vehicle_valid=h.in_vehicle=true; h.vehicle_speed=0.f;
    for (int i=0;i<=60;++i) {
        assert(gate.accept(i)); assert(!gate.accept(i));
        h.vehicle_speed=float(i);
        const auto now=std::uint64_t(i)*1000/60;
        feed.publish(h,now);
        const auto sample=feed.read(now);
        assert(sample.ticks==std::uint64_t(i+1) && sample.vehicle_speed==float(i));
        fast_meter.observe(sample,GameTarget::GtaVI,double(i)/60.);
    }
    assert(fast_meter.measured && std::abs(fast_meter.hz-60.)<.0001);
    assert(feed.read(1300).sample_age_ms==300 && !feed.read(3001).player_valid);
    hud.reset();
    hud.observe(feed.read(1000),GameTarget::GtaVI,10.,true);
    hud.observe(feed.read(1490),GameTarget::GtaVI,10.49,true);
    hud.observe(feed.read(1501),GameTarget::GtaVI,10.501,true);
    assert(hud.visible && hud.stale);
    hud.observe(feed.read(2501),GameTarget::GtaVI,11.501,true);
    assert(hud.visible && hud.stale);
    hud.observe(feed.read(4001),GameTarget::GtaVI,13.001,true);
    assert(!hud.visible);
    feed.clear(); assert(!feed.read(2501).player_valid);
    feed.publish(h,2502); assert(feed.read(2502).ticks==62);
    ui::FrameHistory frames; frames.push(.02f); frames.push(.01f); frames.push(0); frames.push(2.f);
    assert(frames.count==2 && std::abs(frames.average_ms()-15.f)<.001f);
    for(int i=0;i<150;++i) frames.push(.01f);
    assert(frames.count==120 && std::abs(frames.fps()-100.f)<.001f);
    for(int w:{640,1280,1920,3840}) for(int h:{360,720,1080,2160}) for(int i=0;i<3;++i){
        auto r=ui::visual_layout(w,h,i); assert(r.x>=0 && r.y>=0 && r.w>0 && r.h>0 && r.x+r.w<=w && r.y+r.h<=h);
    }
    assert(ui::visual_layout(639,360,0).w==0);
    std::cout<<"Journey, speed units, frame history and HUD layout checks passed\n";
}

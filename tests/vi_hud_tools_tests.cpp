#include "ui/vi_hud_tools.hpp"
#include "ui/frame_pacing.hpp"
#include "core/speedometer_feed.hpp"
#include <cassert>
#include <cmath>
#include <limits>
#include <iostream>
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
    ui::SpeedometerState hud;
    GameSnapshot h; h.player_valid=h.vehicle_valid=h.in_vehicle=true; h.vehicle_speed=12.f;
    hud.observe(h,GameTarget::GtaVI,0.,true); assert(hud.visible && !hud.stale && hud.speed==12.f);
    h.vehicle_valid=false; hud.observe(h,GameTarget::GtaVI,.3,true); assert(hud.visible && hud.stale && hud.speed==12.f);
    h.vehicle_valid=true; h.sample_age_ms=501; hud.observe(h,GameTarget::GtaVI,.7,true); assert(hud.visible && hud.stale);
    h.sample_age_ms=0; h.vehicle_speed=15; hud.observe(h,GameTarget::GtaVI,1.,true); assert(hud.visible && !hud.stale && hud.speed==15.f);
    h.in_vehicle=false; h.vehicle_valid=false; hud.observe(h,GameTarget::GtaVI,1.1,true); assert(hud.visible);
    hud.observe(h,GameTarget::GtaVI,1.4,true); assert(!hud.visible);
    h.in_vehicle=h.vehicle_valid=true; hud.observe(h,GameTarget::GtaVI,2.,true); assert(hud.visible);
    h.player_valid=false; hud.observe(h,GameTarget::GtaVI,3.6,true); assert(!hud.visible);
    h.player_valid=true; hud.observe(h,GameTarget::GtaVI,4.,true); assert(hud.visible);
    h.vehicle_valid=false; hud.observe(h,GameTarget::GtaVEnhanced,4.1,true); assert(!hud.visible);
    h.vehicle_valid=true; hud.observe(h,GameTarget::GtaVEnhanced,4.2,true); assert(hud.visible);
    hud.observe(h,GameTarget::GtaVEnhanced,4.3,false); assert(!hud.visible);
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
    assert(!meter.age_known && !meter.measured);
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
    assert(!hud.visible); // grace measured from actual sample time, not last render.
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

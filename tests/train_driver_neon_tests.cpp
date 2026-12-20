#include "core/trainer.hpp"
#include "core/train_driver.hpp"
#include "core/neon.hpp"
#include <cmath>
#include <cstdlib>
#include <iostream>
#include <limits>
using namespace iv;
namespace {
int checks{};
void expect(bool condition,const char* label) {
    if(!condition){std::cerr<<"FAIL: "<<label<<'\n';std::exit(1);}
    ++checks;
}
bool close(float a,float b){return std::abs(a-b)<.001f;}
}
int main() {
    ManualTrain d;
    TrainKeys keys{true,true};
    for(int i=0;i<20;++i) {
        auto w=d.step(keys,.25f,d.speed);
        expect(close(w.cruise,(i+1)*.5f)&&w.immediate&&close(*w.immediate,w.cruise),"throttle ramp");
    }
    keys.throttle=false;
    expect(close(d.step(keys,.25f,10).cruise,10),"released throttle retains requested speed");
    keys.throttle=keys.brake=true;
    for(int i=0;i<10;++i) {
        auto w=d.step(keys,.25f,d.speed);
        expect(close(w.cruise,9-i),"brake overrides throttle and reaches zero");
    }
    expect(d.step(keys,.25f,0).cruise==0,"brake does not reverse");
    keys={true,false,false,false,true};
    expect(d.step(keys,.25f,2).cruise==0&&!d.reverse,"no reversal if live speed moving");
    keys.reverse=false;d.step(keys,.01f,0);
    keys.reverse=true;d.step(keys,.01f,std::nullopt);
    expect(!d.reverse,"no reversal without live telemetry");
    keys.reverse=false;d.step(keys,.01f,0);
    keys.reverse=true;d.step(keys,.01f,0);
    expect(d.reverse,"reverse allowed when stationary");
    d.step(keys,.01f,0);expect(d.reverse,"holding reverse does not repeat");
    keys={true,true};
    expect(close(d.step(keys,.25f,0).cruise,-.5f),"reverse throttle negative");
    keys.reverse=true;d.step(keys,.25f,.5f);
    expect(d.reverse&&close(d.speed,1.f),"moving reverse cannot toggle direction");
    keys={true};keys.camera=true;
    d.step(keys,.01f,1);expect(d.chase,"camera toggles on edge");
    d.step(keys,.01f,1);expect(d.chase,"camera key does not repeat");
    keys.camera=false;d.step(keys,.01f,1);
    keys.camera=true;d.step(keys,.01f,1);expect(!d.chase,"camera returns to cab");
    keys={};expect(d.step(keys,.25f,1).cruise==0,"no focused input brakes");
    keys={true,true};d.step(keys,10,0);expect(close(d.speed,.5f),"dt capped after stall");
    d.step(keys,std::numeric_limits<float>::quiet_NaN(),.5f);expect(close(d.speed,.5f),"invalid dt ignored");
    keys.emergency=true;expect(d.step(keys,.01f,.5f).cruise==0,"emergency stop wins");
    keys={true,true};d.step(keys,.25f,0);keys.exit=true;
    expect(d.step(keys,.25f,.5f).cruise==0&&d.exitRequested,"exit stops");
    keys.exit=false;expect(d.step(keys,.25f,0).cruise==0,"exit latched");
    ManualTrain other;other.speed=4;other.rates.braking=2;
    keys={true,false,true};expect(close(other.step(keys,.25f,1.f).cruise,.5f),"brake follows lower measured speed");
    other.rates.acceleration=0;
    expect(other.step(keys,.25f,0).cruise==0&&other.exitRequested,"invalid rate stops");
    Bridge bridge;ControlInput input{};input.captured=Clock::now();input.train={true,true};
    bridge.setControls(input);
    expect(bridge.controls(input.captured).train.throttle,"fresh throttle published");
    expect(!bridge.controls(input.captured+std::chrono::milliseconds(201)).train.available,"stale input cannot drive");

    NeonSettings neon;
    expect(validNeon(neon),"default neon valid");
    expect(neon.layout==NeonLayout::Smooth&&neonPoints(neon).size()==12,"smooth default");
    neonClassic(neon);
    expect(close(neon.range,2.3f)&&close(neon.intensity,3.f)&&neon.layout==NeonLayout::Sparse,"classic lighting");
    auto points=neonPoints(neon);
    expect(points.size()==6,"classic four sides produce six lights");
    expect(close(points[0].x,-neon.width)&&close(points[2].x,neon.width),"left right offsets");
    expect(close(points[4].y,neon.length)&&close(points[5].y,-neon.length),"front rear offsets");
    for(auto p:points)expect(close(p.z,neon.height),"vertical placement");
    for(auto layout:{NeonLayout::Sparse,NeonLayout::Smooth,NeonLayout::Dense}) {
        neon.layout=layout;
        const int side=layout==NeonLayout::Sparse?2:layout==NeonLayout::Smooth?4:6;
        const int end=layout==NeonLayout::Sparse?1:layout==NeonLayout::Smooth?2:4;
        for(unsigned mask=1;mask<16;++mask) {
            neon.sides=mask;
            const size_t count=(mask&NeonLeft?side:0)+(mask&NeonRight?side:0)+(mask&NeonFront?end:0)+(mask&NeonRear?end:0);
            auto active=neonPoints(neon);
            expect(active.size()==count,"all layouts and side masks");
            for(auto p:active) {
                expect(close(p.z,neon.height)&&std::abs(p.x)<=neon.width&&std::abs(p.y)<=neon.length,"fit and height");
                expect((close(p.x,-neon.width)&&(mask&NeonLeft))||
                       (close(p.x,neon.width)&&(mask&NeonRight))||
                       (close(p.y,neon.length)&&(mask&NeonFront))||
                       (close(p.y,-neon.length)&&(mask&NeonRear)),"only enabled sides");
            }
            for(size_t i=0;i<active.size();++i)
                for(size_t j=i+1;j<active.size();++j)
                    expect(!close(active[i].x,active[j].x)||!close(active[i].y,active[j].y),"no stacked emitters");
        }
    }
    neon.rgb={0,.25f,1};neon.width=2;neon.rainbow=true;neon.sides=NeonRight;
    neonWideGlow(neon);
    expect(validNeon(neon)&&close(neon.range,12.f)&&close(neon.intensity,350.f)&&neon.layout==NeonLayout::Smooth,"wide glow preset");
    expect(neon.rgb==std::array<float,3>{0,.25f,1}&&neon.width==2&&neon.rainbow&&neon.sides==NeonRight,"wide glow preserves custom colour and placement");
    neonClassic(neon);
    expect(neon.rgb==std::array<float,3>{0,.25f,1}&&neon.width==2&&neon.rainbow&&neon.sides==NeonRight,"classic preserves colour and placement");
    neon=NeonSettings{};
    neon.range=neonMaxRange;neon.intensity=neonMaxIntensity;
    expect(validNeon(neon),"expanded maxima accepted");
    neon.range=neonMinRange;neon.intensity=0;
    expect(validNeon(neon),"expanded minima accepted");
    neon.range=neonMaxRange+1;expect(!validNeon(neon),"reject excessive range");
    neon={};neon.range=neonMinRange/2;expect(!validNeon(neon),"reject range below UI floor");
    neon={};neon.intensity=neonMaxIntensity+1;expect(!validNeon(neon),"reject excessive intensity");
    neon={};neon.intensity=-1;expect(!validNeon(neon),"reject negative intensity");
    neon={};neon.layout=static_cast<NeonLayout>(3);expect(!validNeon(neon)&&neonPoints(neon).empty(),"reject unknown layout");
    neon={};
    neon.rgb={1,.5f,0};expect(neonColour(neon,0)==std::array<int,3>{255,128,0},"custom RGB conversion");
    neon.rainbow=true;neon.rainbowSpeed=1;
    expect(neonColour(neon,0)==std::array<int,3>{255,0,0},"rainbow red");
    expect(neonColour(neon,1.0/3)==std::array<int,3>{0,255,0},"rainbow green");
    expect(neonColour(neon,2.0/3)==std::array<int,3>{0,0,255},"rainbow blue");
    expect(neonColour(neon,1)==neonColour(neon,0),"rainbow cycle wraps");
    expect(neonColour(neon,-1.0/3)==neonColour(neon,2.0/3),"rainbow negative phase");
    neon.rainbowSpeed=0;expect(neonColour(neon,999)==std::array<int,3>{255,0,0},"zero rainbow rate");
    neon.intensity=std::numeric_limits<float>::quiet_NaN();
    expect(!validNeon(neon)&&neonPoints(neon).empty(),"reject invalid native intensity");
    neon={};neon.sides=0;expect(!validNeon(neon),"reject no light emitters");
    neon={};neon.sides=16;expect(!validNeon(neon),"reject unknown side flag");
    neon={};neon.rgb[1]=2;expect(!validNeon(neon),"reject out of range channel");
    neon={};neon.range=0;expect(!validNeon(neon),"reject zero range");
    neon={};neon.height=6;expect(!validNeon(neon),"reject invalid height");
    neon={};neon.width=-1;expect(!validNeon(neon),"reject negative width");
    neon={};neon.length=100;expect(!validNeon(neon),"reject invalid length");
    neon={};neon.rainbowSpeed=-1;expect(!validNeon(neon),"reject invalid rainbow rate");
    Command c{Action::NeonApply};c.neon={};c.neon.rgb={0,1,0};neonWideGlow(c.neon);
    expect(bridge.submit(c),"queue neon command");
    c.neon.rgb={1,0,0};neonClassic(c.neon);const auto cmds=bridge.drain();
    expect(cmds.size()==1&&cmds[0].neon.rgb==std::array<float,3>{0,1,0},"queued neon edits copied");
    expect(cmds[0].neon.layout==NeonLayout::Smooth&&cmds[0].neon.range==12.f&&cmds[0].neon.intensity==350.f,"queued layout and light values copied");
    std::cout<<checks<<" manual train and neon checks passed\n";
}

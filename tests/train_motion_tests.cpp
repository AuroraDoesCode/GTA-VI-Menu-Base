#include "core/train_motion.hpp"
#include "core/trainer.hpp"
#include "core/train_service.hpp"
#include <cmath>
#include <cstdlib>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <vector>
using namespace iv;
namespace {
int checks{};
void expect(bool condition,const char* label) {
    if(!condition) {std::cerr<<"FAIL: "<<label<<'\n';std::exit(1);}
    ++checks;
}
bool close(float a,float b){return std::abs(a-b)<.001f;}
}
int main() {
    TrainMotion t;
    expect(!t.step(.25f,0),"unmanaged train never writes");
    expect(t.request(20,2,4,0),"request valid target");
    float previous=0;
    for(int n=0;n<40;++n) {
        const auto w=t.step(.25f,previous);
        expect(w&&w->immediate&&close(w->cruise,*w->immediate),"ramp writes matching targets");
        expect(close(w->cruise,previous+.5f),"accelerates at chosen rate");
        previous=w->cruise;
    }
    expect(t.mode==TrainMode::Cruise&&close(t.commanded,20),"accelerates to exact cruise");
    expect(!t.step(.25f,0),"settled cruise does not force a stopped train to depart");
    expect(!t.step(.25f,19),"settled cruise leaves slower train alone");
    auto capped=t.step(.25f,24);
    expect(capped&&capped->immediate&&close(*capped->immediate,20),"overspeed limited to target");
    expect(t.request(0,2,4,20),"brake valid");
    previous=20;
    for(int n=0;n<20;++n) {
        const auto w=t.step(.25f,previous);
        expect(w&&w->immediate&&close(w->cruise,previous-1.f),"gradual braking at chosen rate");
        previous=w->cruise;
    }
    expect(t.mode==TrainMode::Hold&&close(t.commanded,0),"brake reaches exact zero and hold");
    expect(close(t.resume,20),"braking preserves resume target");
    for(int n=0;n<10;++n) {
        const auto w=t.step(.25f,3.f); // Simulated engine attempts to restart.
        expect(w&&w->immediate&&w->cruise==0&&*w->immediate==0,"hold defeats repeated nonzero velocity");
    }
    expect(t.request(t.resume,2,4,0),"resume accepted");
    expect(close(t.step(.25f,0)->cruise,.5f),"resume accelerates smoothly");
    t.stopNow();
    expect(t.mode==TrainMode::Hold&&t.target==0&&t.resume==20,"immediate stop retains resume target");
    const auto stopped=t.step(.016f,33);
    expect(stopped&&stopped->immediate&&*stopped->immediate==0,"immediate stop commands zero both ways");
    t.relinquish();
    expect(!t.step(.1f,15),"release stops writing even when speed changes");

    TrainMotion reverse;
    expect(reverse.request(-10,4,8,0),"reverse target valid");
    for(int i=0;i<10;++i) reverse.step(.25f,std::nullopt);
    expect(reverse.mode==TrainMode::Cruise&&close(reverse.commanded,-10),"reverse cruise established");
    expect(reverse.adjust(-5,4,8,10),"relative slowdown accepted for reverse train");
    expect(close(reverse.target,-5),"relative slowdown preserves direction");
    previous=10;
    for(int i=0;i<3;++i) {const auto w=reverse.step(.25f,previous);expect(w&&w->cruise<=0,"reverse slows without reversing");previous=std::abs(w->cruise);}
    expect(close(reverse.commanded,-5),"reverse brakes to new lower magnitude");
    expect(reverse.adjust(-99,4,8,5)&&reverse.target==0,"slowdown clamps to zero instead of reversing");
    expect(reverse.request(12,4,8,5),"explicit reversal accepted");
    auto a=reverse.step(.25f,5);expect(a&&close(a->cruise,-3),"reversal brakes first");
    auto b=reverse.step(.25f,3);expect(b&&close(b->cruise,-1),"reversal still brakes");
    auto c=reverse.step(.25f,1);expect(c&&c->cruise==0,"reversal emits a zero step");
    auto d=reverse.step(.25f,0);expect(d&&close(d->cruise,1),"reversal accelerates after zero");
    reverse.stopNow();
    expect(reverse.adjust(5,4,8,0)&&reverse.target==5,"speed up from stop uses resume direction");

    TrainMotion sample;
    expect(sample.request(30,2,4,0),"initial sample request");
    sample.step(.25f,std::nullopt);
    expect(sample.request(0,2,4,std::nullopt)&&close(sample.commanded,.5f),"unknown telemetry uses last command");
    auto q=sample.step(.25f,std::nullopt);expect(q&&q->cruise==0,"brakes with no telemetry");
    expect(sample.request(50,2,4,0),"long-frame test starts");
    expect(close(sample.step(50.f,0)->cruise,.5f),"long pause is capped at quarter second");
    expect(close(sample.step(-2.f,0)->cruise,.5f),"negative elapsed doesn't advance");
    const auto nan=std::numeric_limits<float>::quiet_NaN(),inf=std::numeric_limits<float>::infinity();
    expect(!sample.request(nan,2,4,0),"NaN target rejected");
    expect(!sample.request(inf,2,4,0),"infinite target rejected");
    expect(!sample.request(20,0,4,0),"zero acceleration rejected");
    expect(!sample.request(20,2,-4,0),"negative brake rejected");
    expect(!sample.adjust(nan,2,4,0),"invalid speed step rejected");
    expect(!sample.adjust(inf,2,4,0),"infinite speed step rejected");
    expect(close(sample.step(nan,nan)->cruise,.5f),"invalid elapsed and telemetry don't advance");
    expect(sample.request(10,2,4,20),"partial braking target");
    expect(close(sample.step(.25f,8)->cruise,8.5f),"already-slow train ramps back to target instead of jumping");
    expect(sample.request(0,2,4,20),"strong braking target");
    expect(close(sample.step(.25f,5)->cruise,4),"brake follows earlier engine slowdown");
    sample.fail();
    expect(!sample.step(.1f,10),"fault stops repeated native writes");
    expect(sample.request(0,2,4,4),"explicit request recovers fault");

    std::vector<float> writes;
    dispatchTrainWrite({3.f,2.f},[&](float f){writes.push_back(f+100);},[&](float f){writes.push_back(f+200);});
    expect(writes==std::vector<float>{103,202},"native cruise set before instantaneous speed");
    writes.clear();
    dispatchTrainWrite({3.f,std::nullopt},[&](float f){writes.push_back(f);},[&](float){std::abort();});
    expect(writes==std::vector<float>{3},"cruise-only request never forces velocity");
    try {
        dispatchTrainWrite({0.f,0.f},[](float){throw std::runtime_error("native unavailable");},[&](float){std::abort();});
        expect(false,"native failure propagated");
    } catch(const std::runtime_error&) {expect(true,"failed cruise does not issue immediate speed");}

    TrainMotion isolated;isolated.stopNow();
    expect(isolated.mode==TrainMode::Hold&&sample.mode==TrainMode::Transition,"per-train state independent");
    Bridge bridge;View snapshot;
    TrainRecord first{};first.serial=1;first.motion=t;first.measured=3.f;
    TrainRecord second{};second.serial=2;second.motion=isolated;
    snapshot.advanced.studio.trains={first,second};bridge.publish(snapshot);
    const auto copy=bridge.view();
    expect(copy.advanced.studio.trains[0].measured==3.f&&copy.advanced.studio.trains[1].motion.mode==TrainMode::Hold,"bridge copies independent motion and telemetry");
    Command cmd{Action::TrainBrake,false,1};cmd.trainRates={3,6};
    expect(bridge.submit(cmd),"queued train control");
    auto commands=bridge.drain();
    expect(commands.size()==1&&commands[0].value==1&&commands[0].trainRates.braking==6,"rates and serial preserved through queue");
    // Exercise the same ownership and scheduling helper used by IvGame.
    std::vector<TrainRecord> records;
    for(unsigned h:{41u,42u,43u}) {
        TrainRecord record{};record.serial=record.handle=h;record.model=123;
        record.motion.stopNow();records.push_back(record);
    }
    std::vector<Handle> written;
    auto valid=[](const TrainRecord& r){return r.handle!=41;};
    auto telemetry=[](Handle){return std::optional<float>{2.f};};
    auto writer=[&](Handle h,const TrainWrite& w){
        written.push_back(h);
        if(h==42)throw std::runtime_error("mock setter failed");
        expect(w.immediate&&w.cruise==0.f&&*w.immediate==0.f,"owned train hold writes zero");
    };
    const auto message=serviceTrains(records,.016f,valid,telemetry,writer);
    expect(message.has_value(),"service reports failures");
    expect(records.size()==2&&records[0].handle==42&&records[1].handle==43,"invalid identity pruned before writes");
    expect(written==std::vector<Handle>{42,43},"failed train does not block another train");
    expect(records[0].motion.mode==TrainMode::Fault&&records[1].motion.mode==TrainMode::Hold,"failure state isolated");
    written.clear();serviceTrains(records,.016f,valid,telemetry,writer);
    expect(written==std::vector<Handle>{43},"failed controller never retries automatically");
    records[1].motion.relinquish();written.clear();serviceTrains(records,.016f,valid,telemetry,writer);
    expect(written.empty(),"release speed control leaves train tracked with no writes");
    records.clear();serviceTrains(records,.016f,valid,telemetry,writer);
    expect(written.empty(),"deleted/released records receive no writes");
    std::cout<<"PASS: "<<checks<<" train motion checks\n";
}

#include "core/singularity.hpp"
#include <cassert>
#include <iostream>
using namespace aurora::black_hole;
using namespace std::chrono_literals;
int main(){
    Settings s;
    assert(valid(s)&&singularity(s));
    s.swirl=1.5f;
    auto v=attraction(s,{}, {10,0,-5});assert(v.x<0&&v.y==0&&v.z>0&&length(v)<=s.pull+0.001f);
    assert(!velocity(s,{}, {10,0,0},true));assert(length(attraction(s,{}, {.01f,0,0}))<1.f);
    assert(affects(s,EntityKind::Prop));
    auto low=s;low.mode=Mode::LowGravityCars;assert(!affects(low,EntityKind::Ped)&&affects(low,EntityKind::Vehicle)&&!affects(low,EntityKind::Prop));
    FairSelection<unsigned,6> select;
    for(unsigned i=1;i<=60;++i)select.add({i,EntityKind::Ped,123,float(61-i)});
    select.add({90,EntityKind::Vehicle,321,4});
    select.add({91,EntityKind::Prop,321,5});
    std::array<Candidate<unsigned>,6> result{};Status status;
    assert(select.select(result,status)==6&&status.selected[0]==4&&status.selected[1]==1&&status.selected[2]==1);
    assert(result[0].id==60&&result[1].id==90&&result[2].id==91&&status.budget_limited==56);
    assert(select.select(result,status,3)==3&&status.selected[0]==1&&status.selected[1]==1&&status.selected[2]==1);
    assert(select.select(result,status,0)==0);
    std::array<unsigned,3> turn{};
    for(int j=0;j<3;++j){assert(select.select(result,status,1)==1);++turn[static_cast<unsigned>(result[0].kind)];}
    assert(turn[0]==1&&turn[1]==1&&turn[2]==1);
    CapturePool<unsigned,3> captures;
    s.crush_seconds=.25f;s.hold_seconds=.5f;
    auto t=std::chrono::steady_clock::now();
    unsigned damage=0,removals=0;bool protection=false,fail=false;Vec3 pos{};
    auto tick=[&](Time now){
        captures.refresh(now);
        return captures.tick(s,{},now,status,[&](auto target){return !(protection&&target.id==2);},
            [&](auto){return std::optional<Vec3>{pos};},
            [&](auto,Vec3 delta){assert(finite(delta)&&length(delta)<=12.001f);return true;},
            [&](auto){++damage;return true;},[&](auto){++removals;return !fail;});
    };
    captures.refresh(t);assert(captures.admit({1,EntityKind::Ped,1}, {},s,t));
    assert(tick(t+150ms));assert(captures.admit({2,EntityKind::Vehicle,2},{},s,t+150ms));
    assert(tick(t+250ms)&&damage==1&&status.held==1&&status.crushing==1);
    assert(tick(t+400ms)&&damage==2&&status.held==2);
    assert(tick(t+750ms)&&removals==1&&status.swallowed==1&&captures.size()==1);
    fail=true;assert(tick(t+900ms)&&removals==2&&status.failed_removals==1&&captures.size()==0);
    assert(!captures.admit({2,EntityKind::Vehicle,2},{},s,t+900ms));
    assert(tick(t+1000ms)&&removals==2);
    captures.reset();captures.refresh(t);assert(captures.admit({2,EntityKind::Vehicle,2},{},s,t));protection=true;
    assert(tick(t+250ms)&&captures.size()==0&&damage==2);protection=false;
    assert(captures.admit({2,EntityKind::Vehicle,2},{},s,t+250ms));
    pos={100,0,0};assert(tick(t+400ms)&&captures.size()==0);pos={};
    assert(captures.admit({2,EntityKind::Vehicle,2},{},s,t+400ms));
    captures.reset();captures.refresh(t);assert(captures.admit({1,EntityKind::Ped,1},{},s,t));
    assert(tick(t+250ms)&&damage==3);
    assert(tick(t+1000ms)&&captures.size()==0&&removals==2);
    s.core_behaviour=CoreBehaviour::Accumulate;
    captures.reset();captures.refresh(t);assert(captures.admit({1,EntityKind::Ped,1},{},s,t));
    for(int i=0;i<10;++i)assert(tick(t+i*300ms)&&status.held==1);
    assert(damage==3&&removals==2);


    CapturePool<unsigned,1> retries;Status retry_status{};Settings retry_settings=s;
    retry_settings.core_behaviour=CoreBehaviour::CrushAndConsume;
    auto rt=[&](Time now){retries.refresh(now);return retries.tick(retry_settings,{},now,retry_status,[](auto){return true;},[](auto){return std::optional<Vec3>{Vec3{}};},[](auto,Vec3){return true;},[](auto){return true;},[](auto){return false;});};
    retries.refresh(t);assert(retries.admit({3,EntityKind::Ped,1},{},retry_settings,t));
    assert(rt(t+250ms));assert(rt(t+500ms));assert(rt(t+750ms));
    assert(retry_status.failed_removals==1&&retries.retired(3));
    for(int i=4;i<15;++i)assert(rt(t+i*250ms)&&retries.retired(3));
    assert(rt(t+3750ms)&&!retries.retired(3));
    assert(retries.admit({3,EntityKind::Ped,1},{},retry_settings,t+3750ms));
    assert(rt(t+4000ms)&&retry_status.failed_removals==1);
    auto particles=singularity_particles({},s.core,1,.8f);for(const auto& p:particles)assert(finite(p.position)&&p.scale>0&&length(p.position)<=s.core*3.f);
    std::cout<<"R80 singularity: radial velocity, fair budget, independent timers, failure, protection, stale cancellation and hold-only passed\n";
}

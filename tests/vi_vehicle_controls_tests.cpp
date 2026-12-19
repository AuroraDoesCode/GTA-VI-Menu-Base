#include "games/gta_vi/ui/vehicle_controls.hpp"
#include <cassert>
#include <limits>
#include <iostream>
using namespace aurora;
struct Mock final : GamePort {
    GameSnapshot s{};
    VehicleAction actions[2]{};
    int calls=0, reject=-1;
    bool change_target=false;
    GameSnapshot snapshot() const noexcept override { return s; }
    bool request_mission_hash() noexcept override { return false; }
    bool request_vehicle_action(VehicleAction a) noexcept override {
        const int n=calls++;
        if(n<2) actions[n]=a;
        if(change_target) ++s.vehicle_low;
        return n!=reject;
    }
};
Mock ready() {
    Mock m;
    m.s.player_valid=m.s.vehicle_valid=m.s.in_vehicle=m.s.vehicle_controls=m.s.writes_enabled=true;
    m.s.ped_low=1; m.s.vehicle_low=2;
    return m;
}
int main() {
    using R=ui::PerformanceRequest;
    auto m=ready();
    assert(ui::apply_performance(m,m.snapshot(),1.5f,15.f)==R::BothQueued);
    assert(m.calls==2 && m.actions[0].kind==VehicleKind::Power && m.actions[0].value==1.5f);
    assert(m.actions[1].kind==VehicleKind::TopSpeed && m.actions[1].value==15.f);
    m=ready(); m.reject=1;
    assert(ui::apply_performance(m,m.snapshot(),1.f,0.f)==R::PowerQueued && m.calls==2);
    m=ready(); m.reject=0;
    assert(ui::apply_performance(m,m.snapshot(),2.f,30.f)==R::Rejected && m.calls==1);
    m=ready(); m.change_target=true;
    assert(ui::apply_performance(m,m.snapshot(),2.f,30.f)==R::PowerQueued && m.calls==1);
    m=ready(); auto old=m.snapshot(); ++m.s.vehicle_low;
    assert(ui::apply_performance(m,old,2.f,30.f)==R::Rejected && m.calls==0);
    m=ready();
    assert(ui::apply_performance(m,m.snapshot(),6.f,0.f)==R::Rejected && m.calls==0);
    assert(ui::apply_performance(m,m.snapshot(),1.f,std::numeric_limits<float>::quiet_NaN())==R::Rejected);
    m.s.writes_enabled=false;
    assert(ui::apply_performance(m,m.snapshot(),1.f,0.f)==R::Rejected && m.calls==0);
    m=ready(); m.s.spawn_available=true;
    assert(!ui::spawn_saved_model(m,123,true,false) && m.calls==0);
    m.s.in_vehicle=false; m.s.vehicle_valid=false; m.s.spawn_busy=true;
    assert(!ui::spawn_saved_model(m,123,true,false) && m.calls==0);
    m.s.spawn_busy=false;
    assert(!ui::spawn_saved_model(m,0,true,false) && m.calls==0);
    assert(ui::spawn_saved_model(m,123,true,false) && m.calls==1);
    assert(m.actions[0].kind==VehicleKind::Spawn && m.actions[0].model==123 && m.actions[0].on && !m.actions[0].ground);
    std::cout<<"Vehicle action request tests passed\n";
}

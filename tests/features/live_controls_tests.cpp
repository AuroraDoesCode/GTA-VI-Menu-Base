#include "games/gta_v_enhanced/features/live_controls.hpp"
#include <limits>
#include <iostream>
using namespace aurora;
using namespace aurora::enhanced::features;
int main() {
    int failures=0;
    auto check=[&](bool ok){if(!ok){++failures;std::cerr<<"check failed\n";}};
    GameSnapshot s;
    world::WorldPreset p;
    check(!health_action(s,100)); check(!heading_action(s,0)); check(!dirt_action(s,50)); check(!clock_action(s,p));
    s.player_valid=true; s.writes_enabled=true;
    auto h=health_action(s,75); check(h&&h->kind==ActionKind::HealthPercent&&h->x==75);
    check(!health_action(s,0)); check(!health_action(s,101));
    auto a=heading_action(s,180); check(a&&a->kind==ActionKind::Heading&&a->x==180);
    check(!heading_action(s,-1)); check(!heading_action(s,361)); check(!heading_action(s,std::numeric_limits<float>::quiet_NaN()));
    s.in_vehicle=true; check(!heading_action(s,90));
    s.vehicle_valid=true; check(!dirt_action(s,50)); s.vehicle_controls=true;
    auto d=dirt_action(s,50); check(d&&d->kind==VehicleKind::Dirt&&d->value==7.5f);
    check(!dirt_action(s,-1)); check(!dirt_action(s,101));
    check(!clock_action(s,p)); s.clock_valid=true; p.hour=19;p.minute=30;
    auto c=clock_action(s,p); check(c&&c->kind==ActionKind::SetClock&&c->x==19&&c->y==30);
    p.hour=24;check(!clock_action(s,p));p.hour=0;p.minute=60;check(!clock_action(s,p));
    s.writes_enabled=false;check(!health_action(s,50));
    return failures?1:0;
}

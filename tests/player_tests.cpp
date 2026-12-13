#include "games/gta_vi/natives/player_actions.hpp"
#include <cstdlib>
#include <iostream>
using namespace aurora;using namespace aurora::native;
void check(bool b){if(!b)std::abort();}
struct Mock{int calls=0;int cap=5;int cap_writes=0;bool fail_write=false;bool ignore_write=false;};
Error fake(void* p,Hash h,Context& c) noexcept {
    auto& m=*static_cast<Mock*>(p);
    if(h==wanted_anchors[0].hash){check(c.tail==4&&c.slots==0);std::memcpy(c.result,&m.cap,4);return Error::ok;}
    if(h==wanted_anchors[1].hash){check(c.tail==4&&c.slots==1&&c.args[0]<=6);++m.cap_writes;if(m.fail_write)return Error::backend_fault;if(!m.ignore_write)m.cap=static_cast<int>(c.args[0]);return Error::ok;}
    ++m.calls;
    if(c.tail!=4||c.args[0]!=123||c.args[1]!=456)return Error::backend_fault;
    int result=0;
    if(h==player_anchors[0].hash){check(c.slots==3&&c.args[2]==0);result=200;}
    else if(h==player_anchors[4].hash){check(c.slots==2);result=1;}
    else if(h==player_anchors[5].hash){check(c.slots==2);result=3;}
    else if(h==player_anchors[1].hash){check(c.slots==7&&c.args[2]==200&&c.args[3]==0&&c.args[4]==0&&c.args[5]==0&&c.args[6]==0);}
    else if(h==player_anchors[2].hash||h==player_anchors[3].hash){check(c.slots==3&&c.args[2]==1);}
    else if(h==player_anchors[6].hash){check(c.slots==2);}
    else if(h==player_anchors[7].hash){check(c.slots==9&&c.args[4]==1&&c.args[5]==0&&c.args[6]==0&&c.args[7]==0);Vec3 v{};std::memcpy(&v,c.args+2,sizeof(v));check(v.x==10&&v.y==20&&v.z==30);float f=0;std::memcpy(&f,c.args+8,4);check(f==-1);}
    else return Error::unknown_hash;
    std::memcpy(c.result,&result,4);return Error::ok;
}
struct HeatMock {
    int score = 42;
    int clears = 0, reports = 0, reads = 0;
    bool clear_fault = false, report_fault = false, keep_score = false;
};
Error heat_fake(void* ptr, Hash h, Context& c) noexcept {
    auto& m = *static_cast<HeatMock*>(ptr);
    check(c.tail == 4);
    if (h == heat_anchors[1].hash) {
        check(c.slots == 0);
        ++m.reports;
        return m.report_fault ? Error::backend_fault : Error::ok;
    }
    check(c.slots == 2 && c.args[0] == 123 && c.args[1] == 456);
    if (h == player_anchors[6].hash) {
        ++m.clears;
        if (m.clear_fault) return Error::backend_fault;
        if (!m.keep_score) m.score = 0;
        return Error::ok;
    }
    if (h == heat_anchors[0].hash) {
        ++m.reads;
        std::memcpy(c.result, &m.score, 4);
        return Error::ok;
    }
    return Error::unknown_hash;
}
void test_heat() {
    HeatMock m;
    Invoker inv(heat_fake, &m, 4);
    GameSnapshot s{};
    s.player_valid = s.extras_valid = true;
    s.health = 170;
    s.wanted = 0;
    s.wanted_score_available = s.police_reports_available = true;
    Guid ped{123, 456};
    auto r = clear_wanted_and_reports(inv, ped, s);
    check(r.cleared && r.reports_cancelled && r.score_known && r.score == 0);
    check(m.clears == 1 && m.reports == 1 && m.reads == 1);
    m.keep_score = true; m.score = 42;
    r = clear_wanted_and_reports(inv, ped, s);
    check(r.cleared && r.score_known && r.score == 42);
    m.report_fault = true;
    r = clear_wanted_and_reports(inv, ped, s);
    check(r.cleared && !r.reports_cancelled && r.score_known);
    m.clear_fault = true;
    const int reports = m.reports, reads = m.reads;
    r = clear_wanted_and_reports(inv, ped, s);
    check(!r.cleared && m.reports == reports && m.reads == reads);
    m.clear_fault = false;
    s.wanted_score_available = s.police_reports_available = false;
    r = clear_wanted_and_reports(inv, ped, s);
    check(r.cleared && !r.score_known && !r.reports_cancelled);
    check(m.reports == reports && m.reads == reads);
    s.health = 0;
    check(!clear_wanted_and_reports(inv, ped, s).cleared);
    m.score = -1;
    check(!read_wanted_score(inv, ped));
}
struct AccuracyMock {
    int accuracy = 47;
    int writes = 0;
    bool fail_write = false;
};
Error accuracy_fake(void* ptr, Hash h, Context& c) noexcept {
    auto& m = *static_cast<AccuracyMock*>(ptr);
    check(c.tail == 4);
    if (h == extra_player_anchors[18].hash) {
        check(c.slots == 2 && c.args[0] == 123 && c.args[1] == 456);
        std::memcpy(c.result, &m.accuracy, sizeof(m.accuracy));
        return Error::ok;
    }
    if (h == extra_player_anchors[19].hash) {
        check(c.slots == 3 && c.args[0] == 123 && c.args[1] == 456);
        ++m.writes;
        if (m.fail_write) return Error::backend_fault;
        m.accuracy = static_cast<int>(c.args[2]);
        return Error::ok;
    }
    return Error::unknown_hash;
}
void test_accuracy_override() {
    AccuracyMock m;
    Invoker inv(accuracy_fake, &m, 4);
    const Guid ped{123, 456};
    GameSnapshot s{};
    s.player_valid = s.extras_valid = true;
    s.health = 175;
    s.player_extra_mask = (1u << 18) | (1u << 19);
    AccuracyOverride override;
    check(extra_available(s.player_extra_mask, ActionKind::PerfectAccuracy));
    check(execute_action(inv, ped, {ActionKind::PerfectAccuracy, true}, s, &override));
    check(override.active && override.original == 47 && m.accuracy == 100 && m.writes == 1);
    check(execute_action(inv, ped, {ActionKind::PerfectAccuracy, false}, s, &override));
    check(!override.active && m.accuracy == 47 && m.writes == 2);

    check(execute_action(inv, ped, {ActionKind::PerfectAccuracy, true}, s, &override));
    m.accuracy = 73;
    check(execute_action(inv, ped, {ActionKind::PerfectAccuracy, true}, s, &override));
    check(m.accuracy == 100 && override.original == 73);
    check(execute_action(inv, ped, {ActionKind::PerfectAccuracy, false}, s, &override));
    check(!override.active && m.accuracy == 73);

    check(execute_action(inv, ped, {ActionKind::PerfectAccuracy, true}, s, &override));
    m.accuracy = 73;
    check(execute_action(inv, ped, {ActionKind::PerfectAccuracy, false}, s, &override));
    check(!override.active && m.accuracy == 73);

    m.accuracy = 101;
    const auto writes_before = m.writes;
    check(!execute_action(inv, ped, {ActionKind::PerfectAccuracy, true}, s, &override));
    check(m.writes == writes_before && !override.active);
    check(!extra_available(1u << 18, ActionKind::PerfectAccuracy));

    m.accuracy = 47;
    m.fail_write = true;
    check(!execute_action(inv, ped, {ActionKind::PerfectAccuracy, true}, s, &override));
    check(!override.active && m.accuracy == 47);
}
int main(){test_heat();test_accuracy_override();Mock m;Invoker inv(fake,&m,4);Guid p{123,456};GameSnapshot s{};s.player_valid=true;s.health=170;check(read_extras(inv,p,s)&&s.max_health==200&&s.visible&&s.wanted==3);check(execute_action(inv,p,{ActionKind::Heal},s));check(execute_action(inv,p,{ActionKind::God,true},s));check(execute_action(inv,p,{ActionKind::Visible,true},s));check(execute_action(inv,p,{ActionKind::ClearWanted},s));check(execute_action(inv,p,{ActionKind::Teleport,false,10,20,30},s));check(m.calls==8);check(!valid_action({ActionKind::Teleport,false,INFINITY,0,0}));check(!valid_action({ActionKind::Teleport,false,30000,0,0}));s.in_vehicle=true;check(!execute_action(inv,p,{ActionKind::Teleport,false,10,20,30},s));s.health=0;check(!execute_action(inv,p,{ActionKind::Heal},s));check(m.calls==8);WantedCap cap;check(cap.set(inv,true)&&cap.active()&&m.cap==0&&m.cap_writes==1);check(cap.set(inv,true)&&m.cap_writes==1);check(cap.set(inv,false)&&!cap.active()&&m.cap==5&&m.cap_writes==2);m.cap=6;check(cap.set(inv,true)&&m.cap==0);check(cap.set(inv,false)&&m.cap==6);m.cap=0;check(!cap.set(inv,true)&&!cap.active());check(cap.set(inv,false)&&m.cap==0);m.cap=4;check(cap.set(inv,true));m.cap=3;check(!cap.observe(m.cap)&&!cap.active());check(cap.set(inv,false)&&m.cap==3);m.cap=5;check(cap.set(inv,true));m.cap=2;check(cap.set(inv,false)&&m.cap==2&&!cap.active());m.cap=5;m.fail_write=true;check(!cap.set(inv,true));m.fail_write=false;check(!cap.observe(m.cap));m.ignore_write=true;check(!cap.set(inv,true));check(!cap.observe(m.cap));m.ignore_write=false;m.cap=9;check(!read_wanted_cap(inv));std::cout<<"Player action ABI, wanted cap ownership and restoration tests passed\n";}

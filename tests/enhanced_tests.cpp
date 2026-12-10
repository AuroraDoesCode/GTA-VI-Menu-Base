#include "games/gta_v_enhanced/native_map.hpp"
#include "games/gta_v_enhanced/retry.hpp"
#include "games/gta_v_enhanced/validation_summary.hpp"
#include <algorithm>
#include <cstdlib>
#include <iostream>
#include <unordered_set>
using namespace aurora;
using namespace aurora::enhanced;
void check(bool b){if(!b)std::abort();}
struct Fake final:NativePort {
    bool online=false, unknown=false, switching=false, vehicle=true, driver=true, refuse=false;
    int ped=10,hp=150, wanted=3,hour=12,minute=34, writes=0;
    bool god=false,visible=true;
    float eng=500,body=600,dirt=5,heading=42;
    std::optional<Cells> invoke(uint64_t h,std::initializer_list<uint64_t> a,unsigned c) noexcept override {
        auto args=a.begin();auto i=[](int v){return Cells{int_cell(v),0,0};};auto f=[](float v){return Cells{float_cell(v),0,0};};
        if(h==hash::network_game||h==hash::network_session||h==hash::network_in_session||h==hash::network_started){if(unknown)return {};return i(online);}
        if(h==hash::switching)return i(switching);
        if(h==hash::player_id)return i(0);
        if(h==hash::ped_id)return i(ped);
        if(h==hash::playing||h==hash::exists||h==hash::is_player||h==hash::is_vehicle)return i(1);
        if(h==hash::dead)return i(0);
        if(h==hash::health)return i(hp);
        if(h==hash::max_health)return i(200);
        if(h==hash::model)return i(1234);
        if(h==hash::wanted)return i(wanted);
        if(h==hash::frame||h==hash::timer)return i(60);
        if(h==hash::visible)return i(visible);
        if(h==hash::invincible)return i(god);
        if(h==hash::in_vehicle)return i(vehicle);
        if(h==hash::coords){check(c==3);return Cells{float_cell(1),float_cell(2),float_cell(3)};}
        if(h==hash::heading)return f(heading);
        if(h==hash::hour)return i(hour);
        if(h==hash::minute)return i(minute);
        if(h==hash::vehicle)return i(20);
        if(h==hash::driver)return i(driver?ped:11);
        if(h==hash::speed)return f(12);
        if(h==hash::engine)return f(eng);
        if(h==hash::body)return f(body);
        if(h==hash::dirt)return f(dirt);
        ++writes;if(refuse)return {};
        if(h==hash::set_health){check(a.size()==4);hp=as_int(args[1]);}
        else if(h==hash::set_invincible)god=args[1]!=0;
        else if(h==hash::set_visible)visible=args[1]!=0;
        else if(h==hash::clear_wanted)wanted=0;
        else if(h==hash::set_heading)heading=as_float(args[1]);
        else if(h==hash::set_clock){hour=as_int(args[0]);minute=as_int(args[1]);}
        else if(h==hash::fix){eng=1000;body=1000;}
        else if(h==hash::set_dirt)dirt=as_float(args[1]);
        else std::abort();
        return i(0);
    }
};
int main(){
    const auto valid=[](int x) noexcept {return x>0;};
    auto good=summarize_validation(std::array{1,2,3},valid);
    check(good.ready()&&good.unique==3&&good.invalid==0&&good.duplicate==0);
    auto missing=summarize_validation(std::array{1,0,-1},valid);
    check(!missing.ready()&&missing.unique==1&&missing.invalid==2&&missing.duplicate==0);
    auto repeated=summarize_validation(std::array{1,2,1},valid);
    check(!repeated.ready()&&repeated.unique==2&&repeated.invalid==0&&repeated.duplicate==1);
    auto mixed=summarize_validation(std::array{1,0,1,0,2},valid);
    check(!mixed.ready()&&mixed.unique==2&&mixed.invalid==2&&mixed.duplicate==1);
    check(!summarize_validation(std::array<int,0>{},valid).ready());
    // Reproduce the reported 39-entry collision with synthetic values only.
    // A legitimate shared implementation and an incorrect resolution can have
    // identical validation summaries; the current validator cannot tell them apart.
    std::array<int,39> baseline{};
    for(std::size_t i=0;i<baseline.size();++i)baseline[i]=static_cast<int>(i+1);
    const auto clean=summarize_validation(baseline,valid);
    check(clean.ready()&&clean.unique==39&&clean.invalid==0&&clean.duplicate==0);
    auto alias=baseline;alias.back()=alias.front();
    const auto collision=summarize_validation(alias,valid);
    check(!collision.ready()&&collision.unique==38&&collision.invalid==0&&collision.duplicate==1);
    // A different collision produces the same aggregate counts.
    auto different=baseline;different[19]=different[2];
    const auto other=summarize_validation(different,valid);
    check(!other.ready()&&other.unique==collision.unique&&other.invalid==collision.invalid&&other.duplicate==collision.duplicate);
    // The rejection is deterministic and invariant to the order of the entries.
    std::reverse(alias.begin(),alias.end());
    for(int attempt=0;attempt<5;++attempt){
        const auto again=summarize_validation(alias,valid);
        check(!again.ready()&&again.unique==38&&again.invalid==0&&again.duplicate==1);
    }
    // Invalid entries must remain rejected independently of duplicate handling.
    auto invalid=baseline;invalid.back()=0;
    const auto unresolved=summarize_validation(invalid,valid);
    check(!unresolved.ready()&&unresolved.unique==38&&unresolved.invalid==1&&unresolved.duplicate==0);
    std::cout<<"Synthetic handler validation: unique, collision, ordering, retry and invalid cases passed\n";
    Retry retry; const auto t=Retry::Time{};
    check(retry.due(t)); retry.defer(t); check(!retry.due(t+std::chrono::milliseconds(999))&&retry.due(t+Retry::interval));
    retry.ready(); check(retry.due(t));
    for(unsigned i=0;i<Retry::max_table_attempts-1;++i){const auto now=t+i*Retry::interval;check(retry.unresolved_table(now));check(!retry.due(now)&&retry.due(now+Retry::interval));}
    check(!retry.unresolved_table(t+Retry::max_table_attempts*Retry::interval)&&retry.terminal());
    retry.ready();check(!retry.due(t+std::chrono::hours(1)));
    Retry fault;fault.fault();check(!fault.due(t)&&!fault.unresolved_table(t));
    Fake readiness;Backend wait;wait.start(true,Mode::ReadOnly);readiness.switching=true;wait.tick(readiness);check(!wait.snapshot().player_valid);
    wait.waiting("Retry pending");check(std::string_view(wait.snapshot().status)=="Retry pending");
    readiness.switching=false;wait.tick(readiness);check(wait.snapshot().player_valid&&readiness.writes==0);
    wait.stop("Native fault");wait.start(true,Mode::Vehicle);wait.waiting("Retry pending");wait.tick(readiness);wait.stop();
    check(std::string_view(wait.snapshot().status)=="Native fault"&&!wait.snapshot().player_valid&&readiness.writes==0);

    std::unordered_set<uint64_t> original,translated;for(auto m:native_mappings){check(m.original&&m.translated&&original.insert(m.original).second&&translated.insert(m.translated).second);}
    // A restart/disable must invalidate queued work immediately, even if no further ticks occur.
    Fake lifecycle; Backend restart; restart.start(true,Mode::Vehicle);restart.tick(lifecycle);
    check(restart.request_player_action({ActionKind::Heal}));
    check(restart.request_vehicle_action({VehicleKind::Repair}));
    restart.start(false,Mode::Off);
    auto disabled=restart.snapshot();
    check(!disabled.player_valid&&disabled.action_failed==1&&disabled.vehicle_failed==1);
    check(!restart.request_player_action({ActionKind::Heal}));
    restart.start(true,Mode::Vehicle);restart.tick(lifecycle);
    check(restart.snapshot().player_valid&&lifecycle.writes==0);
    // A failed session-state read must not be treated as a legitimate zero result.
    check(restart.request_player_action({ActionKind::Heal}));lifecycle.unknown=true;
    restart.tick(lifecycle);check(!restart.snapshot().player_valid&&lifecycle.writes==0);

    Fake n; Backend b; check(!b.request_player_action({ActionKind::Heal})); b.start(true,Mode::ReadOnly);b.tick(n);
    check(b.snapshot().player_valid&&b.snapshot().vehicle_valid&&!b.snapshot().writes_enabled&&b.snapshot().health==150&&b.snapshot().x==1&&b.snapshot().y==2&&b.snapshot().z==3);
    check(!b.request_player_action({ActionKind::Heal})&&!b.request_vehicle_action({VehicleKind::Repair})&&n.writes==0);
    b.start(true,Mode::Vehicle);b.tick(n);check(b.snapshot().writes_enabled&&b.snapshot().vehicle_controls);
    check(b.request_player_action({ActionKind::Heal}));b.tick(n);check(n.hp==200&&b.snapshot().action_completed==1);
    check(b.request_player_action({ActionKind::God,true}));b.tick(n);check(n.god);
    check(b.request_player_action({ActionKind::Visible,false}));b.tick(n);check(!n.visible);
    check(b.request_player_action({ActionKind::ClearWanted}));b.tick(n);check(n.wanted==0);
    check(b.request_player_action({ActionKind::SetClock,false,17,22}));b.tick(n);check(n.hour==17&&n.minute==22);
    check(b.request_vehicle_action({VehicleKind::Repair}));b.tick(n);check(n.eng==1000&&n.body==1000);
    check(b.request_vehicle_action({VehicleKind::Wash}));b.tick(n);check(n.dirt==0);
    check(!b.request_vehicle_action({VehicleKind::Spawn})&&!b.request_player_action({ActionKind::GiveAllWeapons})&&!b.request_player_action({ActionKind::SetClock,false,24,0}));
    check(b.request_player_action({ActionKind::Heal}));n.online=true;int w=n.writes;b.tick(n);check(!b.snapshot().player_valid&&n.writes==w&&!b.request_player_action({ActionKind::Heal}));
    n.online=false;n.unknown=true;b.tick(n);check(!b.snapshot().player_valid);n.unknown=false;b.tick(n);
    check(b.request_player_action({ActionKind::Heal}));n.ped=12;b.tick(n);check(n.writes==w);
    n.driver=false;b.tick(n);check(!b.snapshot().vehicle_controls&&!b.request_vehicle_action({VehicleKind::Repair}));
    n.driver=true;b.tick(n);check(b.request_vehicle_action({VehicleKind::Repair}));n.driver=false;b.tick(n);check(n.writes==w);
    n.refuse=true;check(b.request_player_action({ActionKind::Heal}));b.tick(n);check(b.snapshot().action_failed>=3);
    b.stop();check(!b.snapshot().player_valid&&!b.request_player_action({ActionKind::Heal}));
    std::cout<<original.size()<<" native mappings; read-only, story-mode guard, dispatch/readback, identity, driver and stop passed\n";
}

#include "games/common/gta_v_black_hole.hpp"
#include "games/gta_v_legacy/native_invoker.hpp"
#include "games/gta_v_enhanced/native_invoker.hpp"
#include <cassert>
#include <iostream>
#include <cstring>
#include <vector>
using namespace aurora;
namespace bh=black_hole;
namespace v=v_black_hole;
struct Fake {
    using Cells=std::array<uint64_t,3>;
    std::vector<std::pair<uint64_t,bh::Vec3>> moved,quakes;
    int jolts=0,quake_force_attempts=0;
    bool quake_force_fail=false,quake_camera_fail=false,quake_air=false,quake_air_unknown=false;
    bool failed=false,bad_count=false,core=false,fx_loaded=false,fail_delete=false,fx_fail=false;
    float z=8.f;int smoke=0,dust=0,fx_moves=0,ragdolls=0;
    std::vector<int32_t> deleted;int next_fx=1,fx_stopped=0,fx_removed=0,released=0,meteors=0,explosions=0;
    bool wreck_dead=false,occupied=false,static_prop=false,crowd=false,projected=false,ambient=false,attached_self=false,seated_self=false,wide_traffic=false,missing_last=false,mission_car=false,marked_car=false;uint32_t last_car=0;int damage=0,lights=0;
    std::optional<Cells> invoke(uint64_t h,std::initializer_list<uint64_t> a,unsigned c) noexcept {
        auto i=[](int32_t x){return Cells{v::cell(x),0,0};};
        auto f=[](bh::Vec3 x){return Cells{v::cell(x.x),v::cell(x.y),v::cell(x.z)};};
        auto args=a.begin();
        if(h==v::h::quake_shake){assert(a.size()==2&&!std::strcmp(reinterpret_cast<const char*>(args[0]),"JOLT_SHAKE"));
            auto k=std::bit_cast<float>(uint32_t(args[1]));assert(k>0&&k<=1.5f);if(quake_camera_fail)return {};++jolts;return i(0);}
        if(h==v::h::quake_airborne){if(quake_air_unknown)return {};return i(quake_air);}
        if(h==v::h::quake_impulse){++quake_force_attempts;
            assert(a.size()==14&&args[1]==1&&args[5]==0&&args[6]==0&&args[7]==0&&args[8]==0&&args[9]==0&&args[10]==1&&args[11]==1&&args[12]==0&&args[13]==1);
            if(quake_force_fail)return {};auto fp=[](uint64_t x){return std::bit_cast<float>(uint32_t(x));};
            quakes.push_back({args[0],{fp(args[2]),fp(args[3]),fp(args[4])}});return i(0);}
        if(h==v::h::last_vehicle){if(missing_last)return {};return i(static_cast<int32_t>(last_car));}
        if(h==v::h::cam_pos||h==v::h::cam_rot){assert(c==3);return f({0,0,0});}
        if(h==v::h::peds||h==v::h::vehicles){
            auto* arr=reinterpret_cast<int32_t*>(static_cast<uintptr_t>(args[1]));assert(arr[0]==24||arr[0]==64);
            if(bad_count)return i(1000);
            if(h==v::h::peds){if(crowd){for(int j=0;j<arr[0];++j)arr[2+2*j]=100+j;return i(arr[0]);}arr[2]=10;arr[4]=11;arr[6]=12;arr[8]=13;arr[10]=14;return i(5);}
            arr[2]=20;arr[4]=21;arr[6]=22;arr[8]=23;return i(4);
        }
        if(h==v::h::ray||h==v::h::ground||h==v::h::fx_request)return i(0);
        if(h==v::h::fx_loaded)return i(fx_loaded);
        if(h==v::h::fx_start){auto name=reinterpret_cast<const char*>(args[0]);if(!std::strcmp(name,"veh_engine_smoke_plane"))++smoke;if(!std::strcmp(name,"veh_air_downwash_dirt"))++dust;return i(fx_fail?0:next_fx++);}
        if(h==v::h::fx_exists)return i(1);
        if(h==v::h::fx_stop){++fx_stopped;return i(0);}
        if(h==v::h::fx_remove){++fx_removed;return i(0);}
        if(h==v::h::fx_move){++fx_moves;return i(0);}if(h==v::h::fx_use)return i(0);
        if(h==v::h::explode){assert(a.size()==3&&args[0]==21&&args[1]==1&&args[2]==0);++explosions;wreck_dead=true;return i(0);}
        if(h==v::h::claim)return i(0);
        if(h==v::h::erase){auto* ref=reinterpret_cast<int32_t*>(static_cast<uintptr_t>(args[0]));if(!fail_delete){deleted.push_back(*ref);*ref=0;}return i(0);}
        if(h==v::h::release){++released;return i(0);}
        if(h==v::h::blast){assert(a.size()==9);if(args[8]==0){++meteors;auto fp=[](uint64_t x){return std::bit_cast<float>(static_cast<uint32_t>(x));};assert(std::hypot(fp(args[0]),fp(args[1]))>=14.99f);}return i(0);}
        if(h==v::h::light){++lights;return i(0);}
        if(h==v::h::sphere||h==v::h::line)return i(0);
        if(h==v::h::closest_object)return i(ambient&&args[4]==bh::joaat("prop_barrier_work05")?31:0);
        if(h==v::h::project){if(!projected)return i(0);*reinterpret_cast<float*>(args[3])=.5f;*reinterpret_cast<float*>(args[4])=std::bit_cast<float>(static_cast<uint32_t>(args[2]))==8.f?.5f:.45f;return i(1);}
        auto id=*args;
        if(h==v::h::coords){assert(c==3);return f({0,core?40.f:50.f,z});}
        if(h==v::h::exists)return i(std::find(deleted.begin(),deleted.end(),id)==deleted.end());
        if(h==v::h::type)return i(id<20||id>=100?1:id<30?2:3);
        if(h==v::h::static_entity)return i(static_prop);
        if(h==v::h::set_health){assert(a.size()==4&&id>=11&&id<=14&&args[1]==0);++damage;return i(0);}
        if(h==v::h::set_engine){assert(a.size()==2&&id>=21&&id<=23&&args[1]==0);++damage;wreck_dead=true;return i(0);}
        if(h==v::h::mission)return i(id==12||(mission_car&&id==21));
        if(h==v::h::vehicle_blip)return i(marked_car&&id==21?7:0);
        if(h==v::h::entity_model)return i(id==31&&ambient?static_cast<int32_t>(bh::joaat("prop_barrier_work05")):123);
        if(h==v::h::dead)return i(id==21&&wreck_dead);
        if(h==v::h::attached)return i(attached_self&&id==12);
        if(h==v::h::attached_to)return i(id==12?10:0);
        if(h==v::h::ped_vehicle)return i(id==14?(seated_self?20:21):0);
        if(h==v::h::ragdoll_state)return i(0);if(h==v::h::ragdoll){assert(a.size()==7&&id==11);++ragdolls;return i(1);}
        if(h==v::h::player)return i(0);
        if(h==v::h::group)return i(id==13);
        if(h==v::h::in_vehicle)return i(id==14);
        if(h==v::h::driver)return i((id==21&&!occupied)||(wide_traffic&&id>=22&&id<=23)?55:0);
        if(h==v::h::passenger_count){assert(a.size()==3);return i(id==23?1:0);}
        if(h==v::h::velocity){if(failed)return {};assert(a.size()==4);auto fp=[](uint64_t x){return std::bit_cast<float>(static_cast<uint32_t>(x));};moved.push_back({id,{fp(args[1]),fp(args[2]),fp(args[3])}});return i(0);}
        assert(false);return {};
    }
};
int main(){
    bh::Settings s;assert(bh::valid(s)&&bh::singularity(s)&&!bh::explodes(s));
    s.core_behaviour=bh::CoreBehaviour::Swallow;
    for(auto h:v::required){assert(legacy::native_index(h));assert(enhanced::native_index(h));}
    for(auto h:{v::h::ragdoll,v::h::ragdoll_state,v::h::quake_impulse,v::h::quake_airborne,v::h::quake_shake}){assert(legacy::native_index(h));assert(enhanced::native_index(h));}
    auto invalid=s;invalid.pull=NAN;assert(!bh::valid(invalid));
    invalid=s;invalid.core=10;invalid.reach=5;assert(!bh::valid(invalid));
    auto p=bh::ahead({0,0,0},{0,0,0},40,8);assert(p&&p->y==40&&p->z==8);
    assert(!bh::velocity(s,{}, {500,0,0}));assert(bh::velocity(s,{},{}));
    auto inward=bh::velocity(s,{}, {10,0,0});assert(inward&&inward->x<0&&inward->y<0);
    auto outward=bh::velocity(s,{}, {10,0,0},true);assert(outward&&outward->x>0);
    for(unsigned mode=1;mode<8;++mode){auto field=s;field.mode=static_cast<bh::Mode>(mode);assert(bh::valid(field));assert(!bh::swallows(field));auto speed=bh::velocity(field,{}, {10,0,0});if(field.mode==bh::Mode::Earthquake)assert(!speed);else assert(speed&&bh::finite(*speed));assert(!bh::velocity(field,{}, {500,0,0}));}
    auto field=s;field.mode=bh::Mode::ForceField;assert(bh::velocity(field,{}, {10,0,0})->x>0);
    field.mode=bh::Mode::GravityInverter;assert(bh::velocity(field,{}, {10,0,0})->z>0);
    field.mode=bh::Mode::LowGravityCars;assert(!bh::affects(field,true)&&bh::affects(field,false));
    field.mode=static_cast<bh::Mode>(99);assert(!bh::valid(field));
    Fake f; v::Controller c;GameSnapshot g{};g.player_valid=g.writes_enabled=g.in_vehicle=g.vehicle_valid=true;g.ped_low=10;g.vehicle_low=20;g.model=99;g.frame=1;
    assert(!c.request({bh::Operation::Place,s},g,true));
    c.tick(f,g,true);assert(c.status(true).available);
    assert(!c.request({bh::Operation::Place,s},g,false));assert(!c.request({bh::Operation::Place,invalid},g,true));
    assert(c.request({bh::Operation::Place,s},g,true));c.tick(f,g,true);
    assert(c.status(true).active&&c.status(true).affected==2&&f.moved.size()==2);
    assert(f.moved[0].first==11&&f.moved[1].first==21&&f.moved[0].second.y<0);
    c.tick(f,g,true);assert(f.moved.size()==2);++g.frame;c.tick(f,g,true);assert(f.moved.size()==4);
    assert(c.request({bh::Operation::Collapse,s},g,true));c.tick(f,g,true);assert(!c.status(true).active&&f.moved.size()==6&&f.moved.back().second.y>0);
    assert(c.request({bh::Operation::Place,s},g,true));++g.frame;c.tick(f,g,true);assert(c.status(true).active);
    assert(!c.status(false).available&&c.status(false).active);
    ++g.frame;c.tick(f,g,false);assert(!c.status(true).active);
    c.tick(f,g,true);assert(c.request({bh::Operation::Place,s},g,true));f.bad_count=true;++g.frame;c.tick(f,g,true);assert(!c.status(true).active);
    f.bad_count=false;c.tick(f,g,true);assert(c.request({bh::Operation::Place,s},g,true));f.failed=true;++g.frame;c.tick(f,g,true);assert(!c.status(true).active);
    f.failed=false;c.tick(f,g,true);assert(c.request({bh::Operation::Place,s},g,true));++g.model;++g.frame;c.tick(f,g,true);assert(!c.status(true).active);
    c.tick(f,g,true);assert(c.request({bh::Operation::Place,s},g,true));assert(c.request({bh::Operation::Stop,s},g,false));assert(!c.status(false).pending);
    c.tick(f,g,true);f.core=true;++g.frame;assert(c.request({bh::Operation::Place,s},g,true));c.tick(f,g,true);assert(c.status(true).swallowed==2&&f.deleted.size()==2);
    c.request({bh::Operation::Stop,s},g,true);f.deleted.clear();f.fail_delete=true;++g.frame;assert(c.request({bh::Operation::Place,s},g,true));c.tick(f,g,true);assert(c.status(true).swallowed==0&&f.released==2);
    c.request({bh::Operation::Stop,s},g,true);f.fail_delete=false;f.core=false;f.fx_loaded=true;++g.frame;assert(c.request({bh::Operation::Place,s},g,true));c.tick(f,g,true);assert(f.next_fx==25);c.request({bh::Operation::Stop,s},g,true);assert(c.status(true).pending);++g.frame;c.tick(f,g,true);assert(f.fx_stopped==24&&f.fx_removed==24&&!c.status(true).pending);
    f.fx_loaded=false;f.core=true;f.deleted.clear();field=s;field.mode=bh::Mode::GravityInverter;field.look=bh::Look::Invisible;++g.frame;assert(c.request({bh::Operation::Place,field},g,true));c.tick(f,g,true);assert(f.deleted.empty());c.request({bh::Operation::Stop,field},g,true);
    field.mode=bh::Mode::Shockwave;f.core=false;++g.frame;assert(c.request({bh::Operation::Place,field},g,true));c.tick(f,g,true);assert(!c.status(true).active);
    field.mode=bh::Mode::MeteorShower;for(unsigned j=0;j<100;++j){auto at=bh::meteor_point(field,{},j);assert(at&&bh::length(*at)>=field.meteor_safe-.001f&&bh::length(*at)<=field.meteor_radius+.001f);}
    ++g.frame;assert(c.request({bh::Operation::Place,field},g,true));c.tick(f,g,true);assert(c.status(true).active&&f.meteors==1&&c.status(true).affected==1);
    ++g.frame;c.tick(f,g,true);assert(f.meteors==1);assert(c.request({bh::Operation::Stop,field},g,true));++g.frame;c.tick(f,g,true);assert(!c.status(true).active&&f.meteors==1);

    Fake e;v::Controller x;g.frame=1;e.core=true;bh::Settings b;b.core_behaviour=bh::CoreBehaviour::ExplodeAndSwallow;b.look=bh::Look::Invisible;b.wreck_delay=.5f;
    x.tick(e,g,true);assert(x.request({bh::Operation::Place,b},g,true));auto t=v::Clock::now();x.tick(e,g,true,t);
    assert(e.explosions==1&&e.deleted.size()==1&&e.deleted[0]==11&&x.status(true).queued_wrecks==1);
    ++g.frame;x.tick(e,g,true,t+std::chrono::milliseconds(200));assert(e.explosions==1&&e.deleted.size()==1);
    ++g.frame;x.tick(e,g,true,t+std::chrono::milliseconds(600));assert(e.deleted.size()==2&&e.deleted[1]==21&&x.status(true).queued_wrecks==0);
    for(auto mode:{bh::CoreBehaviour::Explode,bh::CoreBehaviour::ExplodeAndSwallow}){
        Fake a;v::Controller y;a.core=true;b.core_behaviour=mode;y.tick(a,g,true);assert(y.request({bh::Operation::Place,b},g,true));t=v::Clock::now();y.tick(a,g,true,t);a.occupied=true;++g.frame;y.tick(a,g,true,t+std::chrono::seconds(1));assert(a.explosions==1&&std::find(a.deleted.begin(),a.deleted.end(),21)==a.deleted.end());
    }
    { Fake a;v::Controller y;a.core=true;b.core_behaviour=bh::CoreBehaviour::ExplodeAndSwallow;y.tick(a,g,true);assert(y.request({bh::Operation::Place,b},g,true));t=v::Clock::now();y.tick(a,g,true,t);assert(y.status(true).queued_wrecks==1);assert(y.request({bh::Operation::Stop,b},g,true));++g.frame;y.tick(a,g,true,t+std::chrono::seconds(1));assert(y.status(true).queued_wrecks==0&&std::find(a.deleted.begin(),a.deleted.end(),21)==a.deleted.end()); }
    b.core_behaviour=bh::CoreBehaviour::Eject;assert(bh::velocity(b,{}, {1,0,0})->x>0);b.core_behaviour=bh::CoreBehaviour::Accumulate;assert(bh::velocity(b,{}, {1,0,0})->x<0);
    { Fake a;v::Controller y;bh::Settings z;z.look=bh::Look::Invisible;z.placement=bh::Placement::NearPlayer;g.x=0;g.y=0;g.heading=0;auto at=v::Clock::now();y.tick(a,g,true,at);assert(y.request({bh::Operation::Place,z},g,true));assert(!y.request({bh::Operation::Place,z},g,true));y.tick(a,g,true,at+std::chrono::seconds(1));assert(y.status(true).active);assert(y.request({bh::Operation::Stop,z},g,true));assert(y.request({bh::Operation::Place,z},g,true));y.tick(a,g,true,v::Clock::now()+std::chrono::seconds(3));assert(!y.status(true).active&&!y.status(true).request_pending); }

    { Fake a;v::Controller y;a.core=true;a.wreck_dead=true;a.wide_traffic=true;bh::Settings z;z.look=bh::Look::Invisible;z.crush_seconds=.25f;z.hold_seconds=.5f;
      g.frame=1;y.tick(a,g,true);y.register_prop(30,123,g.ped_low);y.register_prop(31,123,999);
      auto t=v::Clock::now();assert(y.request({bh::Operation::Place,z},g,true));y.tick(a,g,true,t);
      assert(y.status(true).crushing==8&&a.deleted.empty()&&a.damage==0);
      ++g.frame;y.tick(a,g,true,t+std::chrono::milliseconds(250));assert(y.status(true).held==8&&a.damage==7&&y.status(true).damage_unavailable==1&&a.deleted.empty());
      ++g.frame;y.tick(a,g,true,t+std::chrono::milliseconds(600));assert(a.deleted.empty());
      ++g.frame;y.tick(a,g,true,t+std::chrono::milliseconds(750));assert(a.deleted.size()==8&&y.status(true).swallowed==8&&a.explosions==0&&a.meteors==0);
      assert(y.request({bh::Operation::Collapse,z},g,true));auto moves=a.moved.size();y.tick(a,g,true,t+std::chrono::milliseconds(800));assert(!y.status(true).active&&a.moved.size()==moves); }

    { Fake a;v::Controller y;a.core=true;a.wide_traffic=true;a.static_prop=true;a.attached_self=true;a.seated_self=true;bh::Settings z;z.look=bh::Look::Invisible;z.crush_seconds=.25f;z.hold_seconds=.5f;
      y.tick(a,g,true);y.register_prop(30,123,g.ped_low);auto t=v::Clock::now();assert(y.request({bh::Operation::Place,z},g,true));y.tick(a,g,true,t);
      assert(y.status(true).crushing==5&&y.status(true).protected_skips>=4&&y.status(true).static_skips==1);++g.frame;y.tick(a,g,true,t+std::chrono::milliseconds(250));assert(a.damage==5);
      ++g.frame;y.tick(a,g,true,t+std::chrono::milliseconds(1000));assert(a.deleted.empty()); }
    { Fake a;v::Controller y;a.crowd=true;a.projected=true;a.wide_traffic=true;bh::Settings z;
      y.tick(a,g,true);y.register_prop(30,123,g.ped_low);assert(y.request({bh::Operation::Place,z},g,true));++g.frame;y.tick(a,g,true);
      auto stats=y.status(true);assert(stats.attracting==48&&stats.selected[1]==3&&stats.selected[2]==1&&stats.budget_limited==20&&!stats.projected&&a.lights==1);
      for(const auto& [id,v]:a.moved)assert(v.y<0&&v.x==0&&v.z==0);
    }
    { Fake a;v::Controller y;a.ambient=true;bh::Settings z;z.affects=bh::Affects::Props;z.look=bh::Look::Invisible;
      y.tick(a,g,true);assert(y.request({bh::Operation::Place,z},g,true));++g.frame;y.tick(a,g,true);
      assert(y.status(true).attracting==1&&a.moved[0].first==31);
    }


    for(int scenario=0;scenario<7;++scenario){
        Fake a;v::Controller y;GameSnapshot on_foot=g;on_foot.in_vehicle=on_foot.vehicle_valid=false;on_foot.vehicle_low=0;on_foot.frame=1;
        bh::Settings z;z.look=bh::Look::Invisible;z.affects=bh::Affects::Vehicles;z.crush_seconds=.25f;z.hold_seconds=.5f;
        a.core=true;
        if(scenario==0)a.occupied=true;
        if(scenario==1)a.last_car=21;
        if(scenario==2)a.mission_car=true;
        if(scenario==3)a.marked_car=true;
        if(scenario==4)a.missing_last=true;
        if(scenario==5)y.protect_vehicle(21);
        if(scenario==6){auto in_car=on_foot;in_car.in_vehicle=in_car.vehicle_valid=true;in_car.vehicle_low=21;y.tick(a,in_car,true);y.reset();}
        auto at=v::Clock::now();y.tick(a,on_foot,true,at);assert(y.request({bh::Operation::Place,z},on_foot,true));y.tick(a,on_foot,true,at);
        for(int n=1;n<=4;++n){++on_foot.frame;y.tick(a,on_foot,true,at+n*std::chrono::milliseconds(250));}
        assert(a.damage==0&&a.deleted.empty()&&a.moved.empty()&&y.status(true).vehicle_protection_skips>0);
    }

    { Fake a;v::Controller y;bh::Settings z;z.look=bh::Look::Invisible;z.affects=bh::Affects::Vehicles;z.crush_seconds=.25f;z.hold_seconds=.5f;
      a.core=true;g.frame=1;auto at=v::Clock::now();y.tick(a,g,true,at);assert(y.request({bh::Operation::Place,z},g,true));y.tick(a,g,true,at);assert(y.status(true).crushing==1);
      ++g.frame;y.tick(a,g,true,at+std::chrono::milliseconds(250));assert(a.damage==1);
      a.last_car=21;++g.frame;y.tick(a,g,true,at+std::chrono::milliseconds(500));++g.frame;y.tick(a,g,true,at+std::chrono::milliseconds(750));assert(a.deleted.empty());}


    {
      bh::Settings z;z.mode=bh::Mode::Tornado;z.tornado_height=35;z.tornado_lift=12;
      assert(bh::placement_height(z)==0);
      auto low=bh::velocity(z,{}, {10,0,0}),high=bh::velocity(z,{}, {10,0,30}),top=bh::velocity(z,{}, {10,0,35});
      assert(low&&high&&top&&low->z==12&&high->z==12&&high->y==low->y&&top->x>0&&top->z==4);
      assert(!bh::velocity(z,{}, {10,0,50})&&!bh::velocity(z,{}, {10,0,-6}));
      assert(bh::velocity(z,{},{})->z==12);
      auto far=bh::velocity(z,{}, {40,0,30});assert(far&&far->z==12&&far->x<0);
      auto a=bh::tornado_particles(z,{},0),b=bh::tornado_particles(z,{},.2f);
      assert(!std::strcmp(a[18].name,"veh_air_downwash_dirt")&&!a[19].name);
      for(unsigned n=0;n<18;++n){assert(a[n].name&&bh::finite(a[n].position)&&a[n].position.z>=.5f&&a[n].position.z<=35);assert(bh::length(a[n].position-b[n].position)>.01f);}
      assert(std::hypot(a[15].position.x,a[15].position.y)>std::hypot(a[0].position.x,a[0].position.y));
      z.mode=bh::Mode::Shockwave;z.pull=10;auto weak=bh::velocity(z,{}, {10,0,0});z.pull=60;auto strong=bh::velocity(z,{}, {10,0,0});assert(weak&&strong&&strong->x>weak->x*5&&strong->z>weak->z*5);
    }
    {
      Fake a;v::Controller y;bh::Settings z;z.mode=bh::Mode::Tornado;z.affects=bh::Affects::Peds;z.placement=bh::Placement::NearPlayer;
      g.frame=1;auto t=v::Clock::now();y.tick(a,g,true,t);assert(y.request({bh::Operation::Place,z},g,true));
      y.tick(a,g,true,t);assert(y.status(true).fx_handles==0&&y.status(true).fx_expected==19);
      a.fx_loaded=true;++g.frame;y.tick(a,g,true,t+std::chrono::milliseconds(40));assert(y.status(true).fx_handles==19&&a.smoke==18&&a.dust==1&&a.ragdolls==1);
      ++g.frame;y.tick(a,g,true,t+std::chrono::milliseconds(80));assert(a.fx_moves==19&&a.next_fx==20&&y.status(true).fx_moved==19&&y.status(true).fx_tick_ms>=39.f);
      a.z=z.tornado_height;++g.frame;y.tick(a,g,true,t+std::chrono::milliseconds(120));assert(y.status(true).tornado_ejected==1);
      auto moves=a.moved.size();a.z=0;++g.frame;y.tick(a,g,true,t+std::chrono::milliseconds(300));assert(a.moved.size()==moves);
      ++g.frame;y.tick(a,g,true,t+std::chrono::seconds(5));assert(a.moved.size()>moves);
      z.mode=bh::Mode::BlackHole;assert(!y.request({bh::Operation::Update,z},g,true));assert(y.request({bh::Operation::Place,z},g,true));++g.frame;t=v::Clock::now();y.tick(a,g,true,t);
      assert(a.fx_stopped==19&&a.fx_removed==19&&y.status(true).fx_handles==24);
      assert(y.request({bh::Operation::Stop,z},g,true));++g.frame;y.tick(a,g,true,t+std::chrono::milliseconds(40));assert(a.fx_removed==43);
    }

    for(unsigned scenario=0;scenario<3;++scenario){
        Fake a;v::Controller y;GameSnapshot on_foot=g;on_foot.in_vehicle=on_foot.vehicle_valid=false;on_foot.vehicle_low=0;on_foot.frame=1;
        a.occupied=true;
        if(scenario==0)a.marked_car=true;
        if(scenario==1)a.last_car=21;
        if(scenario==2)y.protect_vehicle(21);
        bh::Settings z;z.mode=bh::Mode::Tornado;z.affects=bh::Affects::Vehicles;z.look=bh::Look::Invisible;
        auto t=v::Clock::now();y.tick(a,on_foot,true,t);assert(y.request({bh::Operation::Place,z},on_foot,true));y.tick(a,on_foot,true,t);
        assert(std::none_of(a.moved.begin(),a.moved.end(),[](auto& moved){return moved.first==21;})&&a.deleted.empty()&&y.status(true).vehicle_protection_skips>0);
    }


    {
      Fake a;v::Controller y;GameSnapshot q=g;q.x=0;q.y=40;q.z=8;q.frame=1;q.in_vehicle=q.vehicle_valid=true;q.vehicle_low=20;
      a.occupied=true;a.marked_car=true;bh::Settings z;z.mode=bh::Mode::Earthquake;z.quake_strength=8;z.reach=60;
      auto t=v::Clock::now();y.tick(a,q,true,t);assert(y.request({bh::Operation::Place,z},q,true));y.tick(a,q,true,t);
      assert(y.status(true).quake_pulses==1&&a.jolts==1&&y.status(true).center.y==40);
      y.tick(a,q,true,t+std::chrono::milliseconds(200));assert(y.status(true).quake_pulses==1);
      ++q.frame;y.tick(a,q,true,t+std::chrono::milliseconds(20));assert(y.status(true).quake_pulses==1&&a.jolts==1);
      for(int n=1;n<=80;++n){++q.frame;y.tick(a,q,true,t+n*std::chrono::milliseconds(100));}
      auto st=y.status(true);assert(st.quake_pulses>25&&st.quake_pulses<50&&st.quake_impulses==a.quakes.size()&&a.quakes.size()>3&&a.jolts>8&&a.jolts<=24);
      bool ped=false,car=false;for(auto [id,f]:a.quakes){assert(id==11||id==22);assert(bh::finite(f)&&f.z>0);ped|=id==11;car|=id==22;}
      assert(ped&&car&&a.moved.empty()&&a.deleted.empty()&&a.damage==0&&a.next_fx==1&&a.meteors==0&&a.explosions==0);

      a.quake_air=true;auto count=a.quakes.size();bool skipped=false;
      for(int n=81;n<=110;++n){++q.frame;y.tick(a,q,true,t+n*std::chrono::milliseconds(100));skipped|=y.status(true).quake_airborne>0;}
      assert(skipped&&a.quakes.size()==count);

      a.quake_air=false;a.quake_air_unknown=true;
      for(int n=111;n<=140;++n){++q.frame;y.tick(a,q,true,t+n*std::chrono::milliseconds(100));}
      assert(a.quakes.size()>count);for(size_t j=count;j<a.quakes.size();++j)assert(a.quakes[j].second.z==0);

      a.quake_force_fail=true;auto jolts=a.jolts;count=a.quakes.size();
      for(int n=141;n<=170;++n){++q.frame;y.tick(a,q,true,t+n*std::chrono::milliseconds(100));}
      assert(y.status(true).quake_force_failures>0&&a.quakes.size()==count&&a.jolts>jolts&&y.status(true).active);
      assert(y.request({bh::Operation::Stop,z},q,true));jolts=a.jolts;++q.frame;y.tick(a,q,true,t+std::chrono::seconds(20));assert(!y.status(true).active&&a.jolts==jolts&&a.quakes.size()==count);
    }
    { Fake a;v::Controller y;GameSnapshot q=g;q.x=0;q.y=0;q.z=8;q.heading=0;q.frame=1;
      bh::Settings z;z.mode=bh::Mode::Earthquake;z.quake_follow_player=false;z.placement=bh::Placement::NearPlayer;z.reach=15;
      auto t=v::Clock::now();y.tick(a,q,true,t);assert(y.request({bh::Operation::Place,z},q,true));y.tick(a,q,true,t);
      assert(a.jolts==0&&y.status(true).center.y==40);
      q.y=40;++q.frame;y.tick(a,q,true,t+std::chrono::milliseconds(250));assert(a.jolts==1);
      z.quake_follow_player=true;assert(!y.request({bh::Operation::Update,z},q,true));
      assert(y.request({bh::Operation::Collapse,z},q,true));auto count=a.quakes.size();++q.frame;y.tick(a,q,true,v::Clock::now());
      assert(!y.status(true).active&&a.quakes.size()==count&&a.moved.empty()&&a.meteors==0);
    }

    for(unsigned scenario=0;scenario<4;++scenario){
      Fake a;a.occupied=true;v::Controller y;GameSnapshot q=g;q.x=0;q.y=40;q.z=8;q.frame=1;q.in_vehicle=q.vehicle_valid=true;q.vehicle_low=20;
      if(scenario==0)a.last_car=21;
      if(scenario==1)y.protect_vehicle(21);
      if(scenario==2)a.mission_car=true;
      if(scenario==3)q.vehicle_low=21;
      bh::Settings z;z.mode=bh::Mode::Earthquake;z.affects=bh::Affects::Vehicles;z.quake_strength=10;z.reach=60;z.quake_camera=false;
      auto t=v::Clock::now();y.tick(a,q,true,t);assert(y.request({bh::Operation::Place,z},q,true));y.tick(a,q,true,t);
      for(int n=1;n<=40;++n){++q.frame;y.tick(a,q,true,t+n*std::chrono::milliseconds(250));}
      assert(a.jolts==0&&a.quakes.size()>0&&std::none_of(a.quakes.begin(),a.quakes.end(),[](const auto& f){return f.first==21;}));
    }


    { Fake a;a.fx_loaded=true;v::Controller y;GameSnapshot q=g;q.x=0;q.y=40;q.z=8;q.heading=0;q.frame=1;
      bh::Settings z;z.mode=bh::Mode::Tornado;z.affects=bh::Affects::Peds;z.placement=bh::Placement::NearPlayer;
      auto t=v::Clock::now();y.tick(a,q,true,t);assert(y.request({bh::Operation::Place,z},q,true));y.tick(a,q,true,t);
      assert(a.next_fx==20);
      z.mode=bh::Mode::Earthquake;assert(!y.request({bh::Operation::Update,z},q,true));assert(y.request({bh::Operation::Place,z},q,true));
      ++q.frame;t=v::Clock::now();y.tick(a,q,true,t);assert(a.fx_removed==19&&a.next_fx==20&&a.jolts==1);
      z.quake_camera=false;assert(y.request({bh::Operation::Update,z},q,true));++q.frame;y.tick(a,q,true,t+std::chrono::milliseconds(20));
      q.y=50;++q.frame;y.tick(a,q,true,t+std::chrono::seconds(1));assert(y.status(true).center.y==50&&a.jolts==1&&a.next_fx==20);
    }
    std::cout<<"Black hole physics, GTA V mapping coverage, protected entities, lifecycle and failure tests passed\n";
}

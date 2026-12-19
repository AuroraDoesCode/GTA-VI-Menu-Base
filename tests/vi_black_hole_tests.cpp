#include "games/gta_vi/natives/black_hole.hpp"
#include <cassert>
#include <bit>
#include <cstring>
#include <iostream>
#include <vector>
using namespace aurora;
namespace vibh = aurora::vi_black_hole;
namespace bh=black_hole;
struct Fake {

    alignas(16) std::array<uint64_t,15> array{1,0,5,0,1,10,100,11,101,12,102,13,103,14,104};
    std::vector<native::Guid> moved,deleted;
    std::vector<std::pair<native::Guid,bh::Vec3>> quakes;
    int jolts=0,quake_force_attempts=0;bool quake_mode=false,quake_force_fail=false,quake_camera_fail=false,quake_air=false,quake_air_unknown=false;
    std::array<uint64_t,165> crowded{};
    bool core=false,invalid_count=false,loaded=false,fail_delete=false,fx_fail=false,standing=false;
    int smoke=0,dust=0,fx_moves=0,kicks=0;float z=8.f;
    int next_fx=1,stopped=0,removed=0,meteors=0,explosions=0;
    bool wreck_dead=false,occupied=false,crowd=false,projected=false,attached_self=false,seated_self=false,on_foot=false,mission_car=false,missing_last=false,extra_parked=false,marked_car=false,missing_blip=false;native::Guid last_car{};int damage=0,lights=0;
    template<class T> static void result(native::Context& c,T t){std::memcpy(c.result,&t,sizeof(t));}
    static native::Error call(void* u,native::Hash h,native::Context& c) noexcept {
        auto& f=*static_cast<Fake*>(u);auto* a=c.args;native::Guid id{a[0],a[1]};
        auto r=[&](auto v){result(c,v);return native::Error::ok;};
        if(h==vibh::h::cam||h==vibh::h::rot)return r(native::Vec3{});
        if(h==vibh::h::meteor){assert(c.slots==7);native::Vec3 pos{};std::memcpy(&pos,a,sizeof(pos));assert(std::hypot(pos.x,pos.y)>=14.99f);++f.meteors;return native::Error::ok;}
        if(h==vibh::h::ray)return r(0);if(h==vibh::h::ground)return r(false);
        if(h==vibh::h::vehicle_blip){assert(c.slots==3);if(f.missing_blip)return native::Error::unknown_hash;return r(f.marked_car&&id.low==21&&a[2]==bh::joaat("blip_style_personal_vehicle")?7:0);}
        if(h==vibh::h::last_vehicle){if(f.missing_last)return native::Error::unknown_hash;return r(f.last_car);}
        if(h==vibh::h::own_vehicle)return r(id.low==10?(f.on_foot?native::Guid{}:native::Guid{20,200}):id.low==14?f.seated_self?native::Guid{20,200}:native::Guid{21,201}:native::Guid{});
        if(h==vibh::h::peds||h==vibh::h::vehicles){assert(c.slots==(h==vibh::h::peds?4:3));if(f.crowd&&h==vibh::h::peds){f.crowded[2]=80;for(int j=0;j<80;++j){f.crowded[5+2*j]=100+j;f.crowded[6+2*j]=1000+j;}auto* dest=reinterpret_cast<uint64_t*>(a[2]);*dest=reinterpret_cast<uintptr_t>(f.crowded.data());return native::Error::ok;}f.array[5]=h==vibh::h::vehicles&&f.extra_parked?20:10;f.array[6]=h==vibh::h::vehicles&&f.extra_parked?200:100;
        f.array[7]=h==vibh::h::vehicles?21:11;f.array[8]=h==vibh::h::vehicles?201:101;f.array[9]=h==vibh::h::vehicles&&f.extra_parked?22:12;f.array[10]=h==vibh::h::vehicles&&f.extra_parked?202:102;auto* out=reinterpret_cast<uint64_t*>(a[2]);*out=reinterpret_cast<uintptr_t>(f.array.data());f.array[2]=f.invalid_count?513:5;return native::Error::ok;}
        if(h==vibh::h::exists){for(auto d:f.deleted)if(vibh::equal(d,id))return r(false);return r(true);}
        if(h==vibh::h::ped)return r(id.low<20||id.low>=100);if(h==vibh::h::vehicle)return r(id.low>=20&&id.low<100);
        if(h==vibh::h::mission)return r(id.low==12||(f.mission_car&&id.low==21));if(h==vibh::h::group)return r(id.low==13);if(h==vibh::h::in_vehicle)return r(id.low==14);
        if(h==vibh::h::driver)return r(f.occupied&&id.low==21?native::Guid{55,555}:native::Guid{});
        if(h==vibh::h::passengers)return r(0);
        if(h==vibh::h::entity_model)return r(uint64_t(123));
        if(h==vibh::h::set_health){assert(id.low>=11&&id.low<=14&&id.high==id.low+90&&a[2]==0);++f.damage;return native::Error::ok;}
        if(h==vibh::h::set_engine){assert(id.low==21&&id.high==201&&a[2]==0);++f.damage;f.wreck_dead=true;return native::Error::ok;}
        if(h==vibh::h::dead)return r(id.low==21&&f.wreck_dead);
        if(h==vibh::h::explode){assert(c.slots==6&&id.low==21&&id.high==201&&a[2]==1&&a[3]==0&&a[4]==0&&a[5]==0);++f.explosions;f.wreck_dead=true;return native::Error::ok;}
        if(h==vibh::h::attached)return r(f.attached_self&&id.low==12);
        if(h==vibh::h::attached_to)return r(native::Guid{10,100});
        if(h==vibh::h::player)return r(false);
        if(h==vibh::h::coords)return r(native::Vec3{0,f.core?40.f:50.f,f.z,0});
        if(h==vibh::h::claim){assert((id.low>=11&&id.low<=14&&id.high==id.low+90)||(id.low==21&&id.high==201));return native::Error::ok;}
        if(h==vibh::h::erase){auto* ref=reinterpret_cast<native::Guid*>(a[0]);assert((ref->low>=11&&ref->low<=14&&ref->high==ref->low+90)||(ref->low==21&&ref->high==201));if(!f.fail_delete){f.deleted.push_back(*ref);*ref={};}return native::Error::ok;}
        if(h==vibh::h::release)return native::Error::ok;
        if(h==vibh::h::velocity){assert(c.slots==4);f.moved.push_back(id);return native::Error::ok;}
        if(h==vibh::h::fx_loaded)return r(f.loaded);
        if(h==vibh::h::fx_start){if(a[0]==bh::joaat("veh_engine_smoke_plane"))++f.smoke;if(a[0]==bh::joaat("veh_air_downwash_dirt"))++f.dust;return r(f.fx_fail?0:f.next_fx++);}
        if(h==vibh::h::fx_exists)return r(true);
        if(h==vibh::h::fx_stop){++f.stopped;return native::Error::ok;}
        if(h==vibh::h::fx_remove){++f.removed;return native::Error::ok;}
        if(h==vibh::h::light){++f.lights;return native::Error::ok;}
        if(h==vibh::h::fx_move){++f.fx_moves;return native::Error::ok;}
        if(h==vibh::h::ragdoll_state)return r(!f.standing);
        if(h==vibh::h::quake_shake){assert(c.slots==2&&a[0]==bh::joaat("jolt_shake"));auto k=std::bit_cast<float>(uint32_t(a[1]));assert(k>0&&k<=1.5f);
            if(f.quake_camera_fail)return native::Error::unknown_hash;++f.jolts;return native::Error::ok;}
        if(h==vibh::h::quake_airborne){assert(c.slots==2);return f.quake_air_unknown?native::Error::unknown_hash:r(f.quake_air);}
        if(h==vibh::h::impulse){
            assert(c.slots==13&&a[2]==1&&a[5]==0&&a[6]==0&&a[7]==0&&a[8]==0&&a[9]==1&&a[10]==1&&a[11]==0&&a[12]==1);
            if(f.quake_mode){++f.quake_force_attempts;if(f.quake_force_fail)return native::Error::unknown_hash;
                native::Vec3 force{};std::memcpy(&force,a+3,sizeof(force));f.quakes.push_back({id,{force.x,force.y,force.z}});}
            else {assert(id.low==11&&id.high==101);++f.kicks;}return native::Error::ok;
        }
        if(h==vibh::h::fx_request||h==vibh::h::fx_use||h==vibh::h::fx_once)return native::Error::ok;
        if(h==vibh::h::project){if(!f.projected)return r(false);native::Vec3 p{};std::memcpy(&p,a,sizeof(p));*reinterpret_cast<float*>(a[2])=.5f;*reinterpret_cast<float*>(a[3])=p.z==8.f?.5f:.45f;return r(true);}
        assert(false);return native::Error::unknown_hash;
    }
    bool read(uint64_t address,void* out,size_t n) noexcept {
        const auto crowd_base=reinterpret_cast<uintptr_t>(crowded.data());if(crowd&&address>=crowd_base&&address-crowd_base<=sizeof(crowded)&&n<=sizeof(crowded)-(address-crowd_base)){std::memcpy(out,reinterpret_cast<const void*>(address),n);return true;}
        const auto base=reinterpret_cast<uintptr_t>(array.data());if(address<base||address-base>sizeof(array)||n>sizeof(array)-(address-base))return false;
        std::memcpy(out,reinterpret_cast<const void*>(address),n);return true;
    }
};
int main(){
    Fake f;native::Invoker inv(Fake::call,&f,4);vibh::Controller c;GameSnapshot g{};g.player_valid=g.writes_enabled=true;g.health=100;g.ped_low=10;g.ped_high=100;g.model=42;g.frame=1;
    auto tick=[&](bool ready=true){c.tick(inv,g,ready,[&](uint64_t addr,void* out,size_t n){return f.read(addr,out,n);});};
    bh::Settings s;s.core_behaviour=bh::CoreBehaviour::Swallow;s.affects=bh::Affects::Peds;s.look=bh::Look::Invisible;
    tick();assert(c.status(true).available);assert(c.request({bh::Operation::Place,s},g,true));tick();assert(c.status(true).active&&f.moved.size()==1&&f.moved[0].low==11&&f.moved[0].high==101);
    tick();assert(f.moved.size()==1);++g.frame;tick();assert(f.moved.size()==2);
    assert(c.request({bh::Operation::Collapse,s},g,true));tick();assert(!c.status(true).active&&f.moved.size()==3);
    f.core=true;++g.frame;assert(c.request({bh::Operation::Place,s},g,true));tick();assert(c.status(true).swallowed==1&&f.deleted.size()==1);
    assert(c.request({bh::Operation::Stop,s},g,true));f.deleted.clear();f.core=false;f.loaded=true;s.look=bh::Look::GameEffects;
    ++g.frame;assert(c.request({bh::Operation::Place,s},g,true));tick();assert(f.next_fx==25);assert(c.request({bh::Operation::Stop,s},g,true));assert(c.status(true).pending);++g.frame;tick();assert(f.stopped==24&&f.removed==24&&!c.status(true).pending);
    s.look=bh::Look::Invisible;f.invalid_count=true;++g.frame;assert(c.request({bh::Operation::Place,s},g,true));tick();assert(!c.status(true).active);
    f.invalid_count=false;++g.frame;assert(c.request({bh::Operation::Place,s},g,true));tick();++g.ped_high;++g.frame;tick();assert(!c.status(true).active);
    s.mode=bh::Mode::MeteorShower;++g.frame;assert(c.request({bh::Operation::Place,s},g,true));tick();assert(c.status(true).active&&f.meteors==1&&c.status(true).affected==1);++g.frame;tick();assert(f.meteors==1);c.request({bh::Operation::Stop,s},g,true);++g.frame;tick();assert(!c.status(true).active&&f.meteors==1);
    assert(!c.request({bh::Operation::Place,s},g,false));tick(false);assert(!c.status(true).available);

    Fake e;native::Invoker ei(Fake::call,&e,4);vibh::Controller x;g.frame=1;e.core=true;e.occupied=true;bh::Settings b;b.core_behaviour=bh::CoreBehaviour::ExplodeAndSwallow;b.look=bh::Look::Invisible;b.affects=bh::Affects::Vehicles;b.wreck_delay=.5f;
    auto xt=[&](vibh::Clock::time_point t){x.tick(ei,g,true,[&](uint64_t addr,void* out,size_t n){return e.read(addr,out,n);},t);};
    xt(vibh::Clock::now());assert(x.request({bh::Operation::Place,b},g,true));auto t=vibh::Clock::now();xt(t);assert(e.explosions==1&&e.deleted.empty()&&x.status(true).queued_wrecks==1);
    ++g.frame;xt(t+std::chrono::milliseconds(200));assert(e.explosions==1&&e.deleted.empty());
    ++g.frame;xt(t+std::chrono::milliseconds(600));assert(e.deleted.size()==1&&e.deleted[0].low==21&&e.deleted[0].high==201);
    { Fake a;native::Invoker ai(Fake::call,&a,4);vibh::Controller y;a.core=true;a.occupied=true;auto yt=[&](vibh::Clock::time_point at){y.tick(ai,g,true,[&](uint64_t addr,void* out,size_t n){return a.read(addr,out,n);},at);};yt(vibh::Clock::now());assert(y.request({bh::Operation::Place,b},g,true));t=vibh::Clock::now();yt(t);assert(y.status(true).queued_wrecks==1);a.occupied=false;++g.frame;yt(t+std::chrono::seconds(1));assert(a.deleted.empty()&&y.status(true).queued_wrecks==0); }
    { Fake a;native::Invoker ai(Fake::call,&a,4);vibh::Controller y;bh::Settings z;z.look=bh::Look::Invisible;z.placement=bh::Placement::NearPlayer;g.x=0;g.y=0;g.heading=0;auto at=vibh::Clock::now();auto yt=[&](vibh::Clock::time_point tm){y.tick(ai,g,true,[&](uint64_t addr,void* out,size_t n){return a.read(addr,out,n);},tm);};yt(at);assert(y.request({bh::Operation::Place,z},g,true));assert(!y.request({bh::Operation::Place,z},g,true));yt(at+std::chrono::seconds(1));assert(y.status(true).active);assert(y.request({bh::Operation::Stop,z},g,true));assert(y.request({bh::Operation::Place,z},g,true));yt(vibh::Clock::now()+std::chrono::seconds(3));assert(!y.status(true).active&&!y.status(true).request_pending); }
    { Fake a;native::Invoker ai(Fake::call,&a,4);vibh::Controller y;a.core=true;a.occupied=true;a.wreck_dead=true;g.ped_high=100;g.frame=1;
      bh::Settings z;z.look=bh::Look::Invisible;z.crush_seconds=.25f;z.hold_seconds=.5f;
      auto yt=[&](auto at){y.tick(ai,g,true,[&](uint64_t addr,void* out,size_t n){return a.read(addr,out,n);},at);};
      auto t=vibh::Clock::now();yt(t);assert(y.request({bh::Operation::Place,z},g,true));yt(t);
      assert(y.status(true).crushing==5&&a.deleted.empty()&&a.damage==0);
      ++g.frame;yt(t+std::chrono::milliseconds(250));assert(a.damage==5&&y.status(true).held==5&&a.deleted.empty());
      ++g.frame;yt(t+std::chrono::milliseconds(600));assert(a.deleted.empty());
      ++g.frame;yt(t+std::chrono::milliseconds(750));assert(a.deleted.size()==5&&y.status(true).swallowed==5&&a.explosions==0);
      assert(y.request({bh::Operation::Collapse,z},g,true));auto moves=a.moved.size();yt(t+std::chrono::milliseconds(800));assert(!y.status(true).active&&a.moved.size()==moves); }
    { Fake a;native::Invoker ai(Fake::call,&a,4);vibh::Controller y;a.crowd=true;a.projected=true;a.occupied=true;g.ped_high=100;g.frame=1;bh::Settings z;
      auto yt=[&](auto at){y.tick(ai,g,true,[&](uint64_t addr,void* out,size_t n){return a.read(addr,out,n);},at);};auto t=vibh::Clock::now();yt(t);assert(y.request({bh::Operation::Place,z},g,true));yt(t);
      const auto status=y.status(true);assert(status.attracting==64&&status.selected[1]==1&&status.budget_limited==17&&!status.projected&&a.lights==1);
    }
    { Fake a;native::Invoker ai(Fake::call,&a,4);vibh::Controller y;a.core=true;a.occupied=true;a.attached_self=true;a.seated_self=true;g.ped_high=100;g.frame=1;
      bh::Settings z;z.look=bh::Look::Invisible;
      auto yt=[&](auto at){y.tick(ai,g,true,[&](uint64_t addr,void* out,size_t n){return a.read(addr,out,n);},at);};
      auto t=vibh::Clock::now();yt(t);assert(y.request({bh::Operation::Place,z},g,true));yt(t);
      assert(y.status(true).crushing==3&&y.status(true).protected_skips>=3);
    }


    { Fake a;native::Invoker ai(Fake::call,&a,4);vibh::Controller y;a.on_foot=true;a.extra_parked=true;a.occupied=true;a.core=true;
      bh::Settings z;z.look=bh::Look::Invisible;z.affects=bh::Affects::Vehicles;z.crush_seconds=.25f;z.hold_seconds=.5f;g.frame=1;
      auto yt=[&](auto at){y.tick(ai,g,true,[&](uint64_t addr,void* out,size_t n){return a.read(addr,out,n);},at);};auto at=vibh::Clock::now();yt(at);assert(y.request({bh::Operation::Place,z},g,true));yt(at);
      assert(y.status(true).crushing==1&&y.status(true).vehicle_protection_skips>=2);
      for(int n=1;n<=3;++n){++g.frame;yt(at+n*std::chrono::milliseconds(250));}
      assert(a.deleted.size()==1&&a.deleted[0].low==21&&a.damage==1);
      for(auto id:a.moved)assert(id.low==21);
    }
    for(int scenario=0;scenario<8;++scenario){
        Fake a;native::Invoker ai(Fake::call,&a,4);vibh::Controller y;a.on_foot=true;a.extra_parked=true;a.occupied=true;a.core=true;
        GameSnapshot on_foot=g;on_foot.in_vehicle=on_foot.vehicle_valid=false;on_foot.vehicle_low=on_foot.vehicle_high=0;on_foot.frame=1;
        bh::Settings z;z.look=bh::Look::Invisible;z.affects=bh::Affects::Vehicles;z.crush_seconds=.25f;z.hold_seconds=.5f;
        if(scenario==0)a.occupied=false;
        if(scenario==1)a.last_car={21,201};
        if(scenario==2)a.mission_car=true;
        if(scenario==3)a.missing_last=true;
        if(scenario==4)y.protect_vehicle({21,201});
        if(scenario==6)a.marked_car=true;
        if(scenario==7)a.missing_blip=true;
        if(scenario==5){auto in_car=on_foot;in_car.in_vehicle=in_car.vehicle_valid=true;in_car.vehicle_low=21;in_car.vehicle_high=201;y.tick(ai,in_car,true,[&](uint64_t addr,void* out,size_t n){return a.read(addr,out,n);});y.reset();}
        auto yt=[&](auto at){y.tick(ai,on_foot,true,[&](uint64_t addr,void* out,size_t n){return a.read(addr,out,n);},at);};auto at=vibh::Clock::now();yt(at);assert(y.request({bh::Operation::Place,z},on_foot,true));yt(at);
        for(int n=1;n<=4;++n){++on_foot.frame;yt(at+n*std::chrono::milliseconds(250));}
        assert(a.damage==0&&a.deleted.empty()&&a.moved.empty()&&y.status(true).vehicle_protection_skips>0);
    }
    { Fake a;native::Invoker ai(Fake::call,&a,4);vibh::Controller y;a.core=true;a.occupied=true;g.frame=1;bh::Settings z;z.look=bh::Look::Invisible;z.affects=bh::Affects::Vehicles;z.crush_seconds=.25f;z.hold_seconds=.5f;
      auto yt=[&](auto at){y.tick(ai,g,true,[&](uint64_t addr,void* out,size_t n){return a.read(addr,out,n);},at);};auto at=vibh::Clock::now();yt(at);assert(y.request({bh::Operation::Place,z},g,true));yt(at);assert(y.status(true).crushing==1);
      ++g.frame;yt(at+std::chrono::milliseconds(250));assert(a.damage==1);
      a.last_car={21,201};++g.frame;yt(at+std::chrono::milliseconds(500));++g.frame;yt(at+std::chrono::milliseconds(750));assert(a.deleted.empty());
    }

    {
      Fake a;native::Invoker ai(Fake::call,&a,4);vibh::Controller y;g.frame=1;g.ped_high=100;g.ped_low=10;
      bh::Settings z;z.mode=bh::Mode::Tornado;z.affects=bh::Affects::Peds;z.placement=bh::Placement::NearPlayer;
      a.loaded=true;a.fx_fail=true;a.standing=true;
      auto yt=[&](auto at){y.tick(ai,g,true,[&](uint64_t addr,void* out,size_t n){return a.read(addr,out,n);},at);};
      auto t=vibh::Clock::now();yt(t);assert(y.request({bh::Operation::Place,z},g,true));yt(t);
      assert(y.status(true).fx_handles==0&&y.status(true).fx_expected==19&&a.kicks==1);
      a.fx_fail=false;++g.frame;yt(t+std::chrono::milliseconds(40));assert(y.status(true).fx_handles==19&&a.smoke==36&&a.dust==2&&a.kicks==1);
      ++g.frame;yt(t+std::chrono::milliseconds(80));assert(a.fx_moves==19&&a.next_fx==20&&y.status(true).fx_moved==19&&y.status(true).fx_tick_ms>=39.f);
      a.z=z.tornado_height;++g.frame;yt(t+std::chrono::milliseconds(120));assert(y.status(true).tornado_ejected==1);
      auto moves=a.moved.size();a.z=0;++g.frame;yt(t+std::chrono::milliseconds(300));assert(a.moved.size()==moves&&a.kicks==1);
      a.standing=false;++g.frame;yt(t+std::chrono::seconds(5));assert(a.moved.size()>moves);
      z.mode=bh::Mode::BlackHole;assert(!y.request({bh::Operation::Update,z},g,true));assert(y.request({bh::Operation::Place,z},g,true));
      ++g.frame;t=vibh::Clock::now();yt(t);assert(a.stopped==19&&a.removed==19&&y.status(true).fx_handles==24);
      assert(y.request({bh::Operation::Stop,z},g,true));++g.frame;yt(t+std::chrono::milliseconds(40));assert(a.removed==43);
    }
    for(unsigned scenario=0;scenario<3;++scenario){
      Fake a;native::Invoker ai(Fake::call,&a,4);vibh::Controller y;
      a.on_foot=true;a.extra_parked=true;a.occupied=false;g.frame=1;g.ped_high=100;g.ped_low=10;
      if(scenario==0)a.marked_car=true;
      if(scenario==1)a.last_car={21,201};
      if(scenario==2)y.protect_vehicle({21,201});
      bh::Settings z;z.mode=bh::Mode::Tornado;z.affects=bh::Affects::Vehicles;z.look=bh::Look::Invisible;
      auto yt=[&](auto at){y.tick(ai,g,true,[&](uint64_t addr,void* out,size_t n){return a.read(addr,out,n);},at);};
      auto t=vibh::Clock::now();yt(t);assert(y.request({bh::Operation::Place,z},g,true));yt(t);
      assert(std::none_of(a.moved.begin(),a.moved.end(),[](auto id){return id.low==21&&id.high==201;})&&a.deleted.empty()&&y.status(true).vehicle_protection_skips>0);
    }

    {
      Fake a;a.quake_mode=true;a.extra_parked=true;a.occupied=false;a.marked_car=true;
      native::Invoker ai(Fake::call,&a,4);vibh::Controller y;GameSnapshot q=g;q.ped_low=10;q.ped_high=100;q.x=0;q.y=40;q.z=8;q.frame=1;
      bh::Settings z;z.mode=bh::Mode::Earthquake;z.quake_strength=8;z.reach=60;
      auto yt=[&](auto at){y.tick(ai,q,true,[&](uint64_t addr,void* out,size_t n){return a.read(addr,out,n);},at);};
      auto t=vibh::Clock::now();yt(t);assert(y.request({bh::Operation::Place,z},q,true));yt(t);
      assert(y.status(true).quake_pulses==1&&a.jolts==1&&y.status(true).center.y==40);
      yt(t+std::chrono::milliseconds(200));assert(y.status(true).quake_pulses==1);
      ++q.frame;yt(t+std::chrono::milliseconds(20));assert(y.status(true).quake_pulses==1&&a.jolts==1);
      for(int n=1;n<=80;++n){++q.frame;yt(t+n*std::chrono::milliseconds(100));}
      auto st=y.status(true);assert(st.quake_pulses>25&&st.quake_pulses<50&&st.quake_impulses==a.quakes.size()&&a.quakes.size()>3&&a.jolts>8&&a.jolts<=24);
      bool ped=false,car=false;for(auto [id,f]:a.quakes){assert((id.low==11&&id.high==101)||(id.low==22&&id.high==202));assert(bh::finite(f)&&f.z>0);ped|=id.low==11;car|=id.low==22;}
      assert(ped&&car&&a.moved.empty()&&a.deleted.empty()&&a.damage==0&&a.next_fx==1&&a.meteors==0&&a.explosions==0);
      a.quake_air=true;auto count=a.quakes.size();bool skipped=false;
      for(int n=81;n<=110;++n){++q.frame;yt(t+n*std::chrono::milliseconds(100));skipped|=y.status(true).quake_airborne>0;}
      assert(skipped&&a.quakes.size()==count);
      a.quake_air=false;a.quake_air_unknown=true;
      for(int n=111;n<=140;++n){++q.frame;yt(t+n*std::chrono::milliseconds(100));}
      assert(a.quakes.size()>count);for(size_t j=count;j<a.quakes.size();++j)assert(a.quakes[j].second.z==0);
      a.quake_force_fail=true;auto jolts=a.jolts;count=a.quakes.size();
      for(int n=141;n<=170;++n){++q.frame;yt(t+n*std::chrono::milliseconds(100));}
      assert(y.status(true).quake_force_failures>0&&a.quakes.size()==count&&a.jolts>jolts&&y.status(true).active);
      a.quake_force_fail=false;a.quake_camera_fail=true;
      for(int n=171;n<=200;++n){++q.frame;yt(t+n*std::chrono::milliseconds(100));}
      assert(y.status(true).quake_camera_failures>0&&a.quakes.size()>count&&y.status(true).active);

      assert(y.request({bh::Operation::Stop,z},q,true));jolts=a.jolts;count=a.quakes.size();++q.frame;yt(t+std::chrono::seconds(25));assert(!y.status(true).active&&a.jolts==jolts&&a.quakes.size()==count);
    }
    { Fake a;a.quake_mode=true;native::Invoker ai(Fake::call,&a,4);vibh::Controller y;GameSnapshot q=g;q.ped_low=10;q.ped_high=100;q.x=0;q.y=0;q.z=8;q.heading=0;q.frame=1;
      bh::Settings z;z.mode=bh::Mode::Earthquake;z.quake_follow_player=false;z.placement=bh::Placement::NearPlayer;z.reach=15;
      auto yt=[&](auto at){y.tick(ai,q,true,[&](uint64_t addr,void* out,size_t n){return a.read(addr,out,n);},at);};
      auto t=vibh::Clock::now();yt(t);assert(y.request({bh::Operation::Place,z},q,true));yt(t);
      assert(a.jolts==0&&y.status(true).center.y==40);
      q.y=40;++q.frame;yt(t+std::chrono::milliseconds(250));assert(a.jolts==1);
      z.quake_follow_player=true;assert(!y.request({bh::Operation::Update,z},q,true));
      assert(y.request({bh::Operation::Collapse,z},q,true));auto count=a.quakes.size();++q.frame;yt(vibh::Clock::now());
      assert(!y.status(true).active&&a.quakes.size()==count&&a.moved.empty()&&a.meteors==0);
    }

    for(unsigned scenario=0;scenario<4;++scenario){
      Fake a;a.quake_mode=true;a.extra_parked=true;a.occupied=false;native::Invoker ai(Fake::call,&a,4);vibh::Controller y;
      GameSnapshot q=g;q.ped_low=10;q.ped_high=100;q.x=0;q.y=40;q.z=8;q.frame=1;q.in_vehicle=q.vehicle_valid=false;
      if(scenario==0)a.last_car={21,201};
      if(scenario==1)y.protect_vehicle({21,201});
      if(scenario==2)a.mission_car=true;
      if(scenario==3){q.in_vehicle=q.vehicle_valid=true;q.vehicle_low=21;q.vehicle_high=201;}
      bh::Settings z;z.mode=bh::Mode::Earthquake;z.affects=bh::Affects::Vehicles;z.quake_strength=10;z.reach=60;z.quake_camera=false;
      auto yt=[&](auto at){y.tick(ai,q,true,[&](uint64_t addr,void* out,size_t n){return a.read(addr,out,n);},at);};
      auto t=vibh::Clock::now();yt(t);assert(y.request({bh::Operation::Place,z},q,true));yt(t);
      for(int n=1;n<=40;++n){++q.frame;yt(t+n*std::chrono::milliseconds(250));}
      assert(a.jolts==0&&a.quakes.size()>0&&std::none_of(a.quakes.begin(),a.quakes.end(),[](const auto& f){return f.first.low==21&&f.first.high==201;}));
    }
    { Fake a;a.loaded=true;native::Invoker ai(Fake::call,&a,4);vibh::Controller y;GameSnapshot q=g;q.ped_low=10;q.ped_high=100;q.x=0;q.y=40;q.z=8;q.heading=0;q.frame=1;
      bh::Settings z;z.mode=bh::Mode::Tornado;z.affects=bh::Affects::Peds;z.placement=bh::Placement::NearPlayer;
      auto yt=[&](auto at){y.tick(ai,q,true,[&](uint64_t addr,void* out,size_t n){return a.read(addr,out,n);},at);};
      auto t=vibh::Clock::now();yt(t);assert(y.request({bh::Operation::Place,z},q,true));yt(t);
      assert(a.next_fx==20);
      z.mode=bh::Mode::Earthquake;a.quake_mode=true;assert(!y.request({bh::Operation::Update,z},q,true));assert(y.request({bh::Operation::Place,z},q,true));
      ++q.frame;t=vibh::Clock::now();yt(t);assert(a.removed==19&&a.next_fx==20&&a.jolts==1);
      z.quake_camera=false;assert(y.request({bh::Operation::Update,z},q,true));++q.frame;yt(t+std::chrono::milliseconds(20));
      q.y=50;++q.frame;yt(t+std::chrono::seconds(1));assert(y.status(true).center.y==50&&a.jolts==1&&a.next_fx==20);
    }
    std::cout<<"GTA VI black hole: managed-array bounds, full GUID, protected entities, swallow, collapse, emitter cleanup and session lifecycle passed\n";
}

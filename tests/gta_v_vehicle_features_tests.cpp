#include "games/gta_v_enhanced/backend.hpp"
#include "games/gta_v_legacy/backend.hpp"
#ifdef NDEBUG
#undef NDEBUG
#endif
#include <cassert>
#include <iostream>
#include <sstream>
#include <fstream>
#include "games/common/gta_v_entity_catalog.hpp"
#include "games/common/object_scene.hpp"
#include "games/gta_v_legacy/native_invoker.hpp"
#include "games/gta_v_enhanced/native_invoker.hpp"
using namespace aurora;
namespace h=aurora::enhanced::hash;
namespace vh=aurora::v_vehicle::hash;
struct Fake final:enhanced::NativePort,legacy::NativePort {
    bool driving=false,driver=true,online=false,unknown=false,loaded=false,blocked=false,valid_model=true;
    int entity_type=2;
    float spawn_x=0,spawn_y=0,spawn_z=0,launch_y=0,time_scale=1;
    bool paused=false;
    int ped=10,created=0,requests=0,releases=0,mutations=0,kit=0,tint=0,wheels=0,livery=0,turbo=0;
    std::array<int,50> mods{};
    std::array<int,50> variants{}, toggles{};
    int plate=0,primary=4,secondary=9,pearl=3,wheel_colour=5,extra=1;
    uint32_t selected_model=v_vehicle::model_hash("adder");
    Fake(){mods.fill(-1);}
    std::optional<enhanced::Cells> invoke(uint64_t key,std::initializer_list<uint64_t> args,unsigned count) noexcept override {
        const auto a=args.begin();auto i=[](int n){return enhanced::Cells{enhanced::int_cell(n),0,0};};auto f=[](float n){return enhanced::Cells{enhanced::float_cell(n),0,0};};
        auto arg=[&](unsigned n){assert(n<args.size());return enhanced::as_int(a[n]);};
        if(key==h::network_game||key==h::network_session||key==h::network_in_session||key==h::network_started){if(unknown)return {};return i(online);}
        if(key==h::switching||key==h::dead||key==h::wanted||key==h::invincible)return i(0);
        if(key==h::player_id)return i(0);if(key==h::ped_id)return i(ped);
        if(key==h::playing||key==h::exists||key==h::is_player||key==h::visible||key==h::is_vehicle)return i(1);
        if(key==h::model)return i(arg(0)==40?std::bit_cast<int32_t>(selected_model):1234);
        if(key==h::health||key==h::max_health)return i(200);
        if(key==h::frame||key==h::timer)return i(60);
        if(key==h::in_vehicle)return i(driving);
        if(key==h::coords){assert(count==3);return enhanced::Cells{enhanced::float_cell(10),enhanced::float_cell(20),enhanced::float_cell(30)};}
        if(key==h::pause_clock){paused=arg(0)!=0;return i(0);}
        if(key==h::time_scale){time_scale=enhanced::as_float(a[0]);return i(0);}
        if(key==h::heading)return f(0);if(key==h::hour)return i(12);if(key==h::minute)return i(0);
        if(key==h::vehicle)return i(20);if(key==h::driver)return i(driver?ped:99);
        if(key==h::speed)return f(1);if(key==h::engine||key==h::body)return f(1000);
        if(key==vh::model_exists||key==vh::model_valid)return i(valid_model);
        if(key==vh::model_ped)return i(entity_type==1);
        if(key==vh::model_vehicle||key==vh::model_car)return i(valid_model&&entity_type==2);
        if(key==vh::entity_type)return i(entity_type);
        if(key==vh::model_bike)return i(0);
        if(key==vh::loaded)return i(loaded);
        if(key==vh::occupied)return i(blocked);
        if(key==vh::request_model){++requests;return i(0);}
        if(key==vh::release){++releases;return i(0);}
        if(key==vh::create){assert(args.size()==8&&a[5]==0&&a[6]==0&&a[7]==0);assert(a[0]==selected_model);spawn_z=enhanced::as_float(a[3]);++created;return i(40);}
        if(key==vh::create_ped){assert(entity_type==1&&args.size()==8&&a[1]==selected_model&&a[6]==0&&a[7]==0);++created;return i(40);}
        if(key==vh::create_object){assert(entity_type==3&&args.size()==7&&a[0]==selected_model&&a[4]==0&&a[5]==0);spawn_x=enhanced::as_float(a[1]);spawn_y=enhanced::as_float(a[2]);spawn_z=enhanced::as_float(a[3]);++created;return i(40);}
        if(key==vh::ground)return i(1);
        if(key==vh::velocity){launch_y=enhanced::as_float(a[2]);return i(0);}
        if(key==vh::kit_count)return i(1);
        if(key==vh::mod_count)return i(3);
        if(key==vh::get_mod)return i(mods[arg(1)]);
        if(key==vh::get_toggle)return i(arg(1)==18?turbo:toggles[arg(1)]);
        if(key==vh::get_variation)return i(variants[arg(1)]);
        if(key==vh::get_plate)return i(plate);
        if(key==vh::extra_exists)return i(arg(1)==1);
        if(key==vh::extra_on)return i(extra);
        if(key==vh::get_colours||key==vh::get_extra_colours){assert(args.size()==3);*reinterpret_cast<int*>(a[1])=key==vh::get_colours?primary:pearl;*reinterpret_cast<int*>(a[2])=key==vh::get_colours?secondary:wheel_colour;return i(0);}
        if(key==vh::get_tint)return i(tint);if(key==vh::get_wheels)return i(wheels);if(key==vh::get_livery)return i(livery);if(key==vh::livery_count)return i(2);
        ++mutations;
        if(key==vh::mod_kit)kit=arg(1);else if(key==vh::set_mod){mods[arg(1)]=arg(2);variants[arg(1)]=arg(3);}else if(key==vh::toggle_mod){if(arg(1)==18)turbo=arg(2);else toggles[arg(1)]=arg(2);}else if(key==vh::set_tint)tint=arg(1);else if(key==vh::set_wheels)wheels=arg(1);else if(key==vh::set_livery)livery=arg(1);else if(key==vh::set_plate)plate=arg(1);else if(key==vh::set_extra)extra=!arg(2);else if(key==vh::set_colours){primary=arg(1);secondary=arg(2);}else if(key==vh::set_extra_colours){pearl=arg(1);wheel_colour=arg(2);}else assert(false);
        return i(0);
    }
};
template<class Backend,class Mode> void exercise(){
    Backend b;Fake n;b.start(true,Mode::Vehicle);b.tick(n);
    assert(b.request_player_action({ActionKind::PauseClock,true}));b.tick(n);assert(n.paused);
    assert(b.request_player_action({ActionKind::PauseClock,false}));b.tick(n);assert(!n.paused);
    assert(b.request_player_action({ActionKind::TimeScale,false,.25f}));b.tick(n);assert(n.time_scale==.25f);
    assert(!b.request_player_action({ActionKind::TimeScale,false,2.f}));assert(b.request_player_action({ActionKind::TimeScale,false,1.f}));b.tick(n);assert(n.time_scale==1.f);
    VehicleAction spawn{VehicleKind::Spawn};spawn.model=n.selected_model;
    assert(b.snapshot().spawn_available&&b.request_vehicle_action(spawn));assert(!b.request_vehicle_action(spawn));
    b.tick(n);assert(n.requests==1&&n.created==0&&b.snapshot().spawn_busy);
    n.loaded=true;b.tick(n);assert(n.created==1&&n.releases==1&&!b.snapshot().spawn_busy&&b.snapshot().vehicle_completed==1&&b.snapshot().spawned_model==spawn.model);
    n.blocked=true;assert(b.request_vehicle_action(spawn));b.tick(n);assert(n.created==1&&b.snapshot().vehicle_failed==1);n.blocked=false;
    n.valid_model=false;assert(b.request_vehicle_action(spawn));b.tick(n);assert(n.created==1&&b.snapshot().vehicle_failed==2);n.valid_model=true;
    n.loaded=false;assert(b.request_vehicle_action(spawn));b.tick(n);assert(b.snapshot().spawn_busy);n.online=true;b.tick(n);assert(n.created==1&&!b.snapshot().spawn_busy&&!b.snapshot().player_valid);n.online=false;
    n.driving=true;b.tick(n);assert(!b.request_vehicle_action(spawn));
    VehicleAction mod{VehicleKind::ModSlot};mod.slot=11;mod.selection=1;assert(b.request_vehicle_action(mod));b.tick(n);assert(n.mods[11]==1);
    mod.selection=3;assert(b.request_vehicle_action(mod));b.tick(n);assert(n.mods[11]==1);
    mod.slot=18;assert(!b.request_vehicle_action(mod));
    assert(b.request_vehicle_action({VehicleKind::MaxPerformance}));b.tick(n);assert(n.mods[11]==2&&n.mods[12]==2&&n.mods[13]==2&&n.mods[15]==2&&n.mods[16]==2);
    assert(b.request_vehicle_action({VehicleKind::Turbo,true}));b.tick(n);assert(n.turbo==1);
    VehicleAction tint{VehicleKind::WindowTint};tint.selection=5;assert(b.request_vehicle_action(tint));b.tick(n);assert(n.tint==5);
    VehicleAction wheels{VehicleKind::WheelType};wheels.selection=7;assert(b.request_vehicle_action(wheels));b.tick(n);assert(n.wheels==7);
    VehicleAction livery{VehicleKind::Livery};livery.selection=1;assert(b.request_vehicle_action(livery));b.tick(n);assert(n.livery==1);
    VehicleAction paint{VehicleKind::PaintColours};paint.slot=6;paint.selection=12;assert(b.request_vehicle_action(paint));b.tick(n);assert(n.primary==6&&n.secondary==12);
    VehicleAction plate{VehicleKind::PlateStyle};plate.selection=4;assert(b.request_vehicle_action(plate));b.tick(n);assert(n.plate==4);
    VehicleAction extra{VehicleKind::VehicleExtra};extra.slot=1;extra.on=false;assert(b.request_vehicle_action(extra));b.tick(n);assert(n.extra==0);
    VehicleAction wheel{VehicleKind::ModSlot};wheel.slot=23;wheel.selection=1;wheel.on=true;assert(b.request_vehicle_action(wheel));b.tick(n);assert(n.variants[23]==1);

    assert(b.request_vehicle_action({VehicleKind::InspectMods}));b.tick(n);auto profile=b.snapshot().mods;
    assert(profile.valid&&profile.selections[11]==2&&profile.counts[11]==3&&profile.wheels==7&&profile.tint==5&&profile.livery==1&&profile.turbo==1);
    assert(profile.primary==6&&profile.secondary==12&&profile.plate==4&&profile.extras[1]==0&&profile.wheel_variation[0]==1);
    profile.vehicle=0;v_vehicle::ModCatalog catalog;assert(catalog.put("Local","Captured",profile));std::ostringstream out;assert(catalog.save(out));std::istringstream in(out.str());v_vehicle::ModCatalog roundtrip;assert(roundtrip.load(in));const auto saved=roundtrip.find("Local","Captured")->value;
    n.primary=0;n.secondary=0;n.plate=0;n.extra=1;n.variants[23]=0;n.mods[11]=0;n.wheels=0;n.tint=0;n.livery=0;n.turbo=0;auto wrong=saved;wrong.model=1;assert(!b.request_mod_restore(wrong));assert(b.request_mod_restore(saved));assert(!b.request_vehicle_action(tint));
    auto count=b.snapshot().mod_restore_remaining;assert(count>3);b.tick(n);assert(b.snapshot().mod_restore_remaining==count-1&&n.wheels==7);for(unsigned j=1;j<count;++j)b.tick(n);assert(!b.snapshot().mod_restore_remaining&&n.mods[11]==2&&n.tint==5&&n.livery==1&&n.turbo==1);
    assert(n.primary==6&&n.secondary==12&&n.plate==4&&n.extra==0&&n.variants[23]==1);
    assert(b.request_mod_restore(saved));assert(b.cancel_mod_restore());assert(!b.snapshot().mod_restore_remaining);
    assert(b.request_mod_restore(saved));n.driver=false;b.tick(n);assert(!b.snapshot().mod_restore_remaining);n.driver=true;
    n.driving=false;b.tick(n);n.loaded=true;n.entity_type=1;VehicleAction ped{VehicleKind::SpawnPed};ped.model=n.selected_model;assert(b.request_vehicle_action(ped));b.tick(n);assert(n.created==2);
    n.entity_type=3;VehicleAction obj{VehicleKind::SpawnObject};obj.model=n.selected_model;assert(b.request_vehicle_action(obj));b.tick(n);assert(n.created==3);
    n.entity_type=1;assert(b.request_vehicle_action(obj));b.tick(n);assert(n.created==3);
    n.entity_type=3;auto place=obj;place.placement=SpawnPlacement::SceneObject;place.position={15,25,31};assert(b.request_vehicle_action(place));b.tick(n);assert(n.created==4&&n.spawn_x==15&&n.spawn_y==25&&n.spawn_z==31);
    place.position={10,20,30};assert(!b.request_vehicle_action(place));place.position={1000,20,30};assert(!b.request_vehicle_action(place));
    place.position={15,25,31};assert(b.request_vehicle_action(place));n.online=true;b.tick(n);assert(n.created==4);n.online=false;b.tick(n);
    n.entity_type=2;n.driving=true;b.tick(n);
    n.driver=false;b.tick(n);assert(!b.request_vehicle_action(tint));
    n.driver=true;b.tick(n);assert(b.request_vehicle_action(tint));n.unknown=true;auto before=n.mutations;b.tick(n);assert(n.mutations==before);
}
void extra_tests(){
    using namespace v_vehicle;
    object_scene::Scene scene;assert(scene.add({model_hash("prop_barrier_work05"),{5,0,1}}));assert(scene.add({42,{10,2,0}}));assert(!scene.add({0,{1,2,3}}));assert(!scene.add({1,{61,0,0}}));
    std::ostringstream scene_data;assert(scene.save(scene_data));object_scene::Scene reloaded;std::istringstream scene_in(scene_data.str());assert(reloaded.load(scene_in)&&reloaded.objects.size()==2&&reloaded.objects[0].offset[2]==1);
    std::istringstream bad("AURORA_SCENE 1 1\n0 0 0 0\n");assert(!reloaded.load(bad)&&reloaded.objects.size()==2);assert(reloaded.replace(0,{43,{6,0,0}}));assert(reloaded.erase(1));
    auto placed=object_scene::placement(reloaded.objects[0],{10,20,30});assert(placed.model==43&&placed.position[0]==16&&placed.placement==SpawnPlacement::SceneObject);
    ModReadback m;m.valid=true;m.model=1;m.wheels=0;m.counts.fill(-1);m.selections.fill(-2);
    std::ostringstream row;row<<m.model<<' '<<m.wheels<<' '<<m.tint<<' '<<m.livery<<' '<<m.turbo;
    for(int i=0;i<50;++i)row<<' '<<m.counts[i]<<' '<<m.selections[i];
    std::istringstream old(row.str());ModReadback loaded;assert(ModCodec::read(old,loaded));assert(loaded.plate==-1&&loaded.primary==-1&&loaded.extras[1]==-1);
    auto path=std::filesystem::temp_directory_path()/"aurora-entity-test-models.ini";
    {std::ofstream f(path);f<<"# comment\nA_C_CAT_01\nA_C_TEST_ANIMAL\na_m_m_test_ped\ninvalid name\n";}
    EntityCatalog catalog;assert(catalog.load(path,false));std::filesystem::remove(path);
    assert(std::count(catalog.animals.begin(),catalog.animals.end(),"a_c_cat_01")==1);
    assert(std::find(catalog.animals.begin(),catalog.animals.end(),"a_c_test_animal")!=catalog.animals.end());
    assert(std::find(catalog.peds.begin(),catalog.peds.end(),"a_m_m_test_ped")!=catalog.peds.end());
    assert(!valid_model_name("../x"));
    Fake n;n.loaded=true;GameSnapshot snapshot;snapshot.player_valid=snapshot.writes_enabled=snapshot.spawn_available=true;snapshot.ped_low=10;snapshot.model=1234;snapshot.z=30;
    VehicleAction action{VehicleKind::Spawn};action.model=n.selected_model;action.placement=SpawnPlacement::Launch;action.value=60;
    assert(spawn_valid(action,snapshot));action.spawn_count=2;assert(!spawn_valid(action,snapshot));action.spawn_count=1;
    auto start=[&](VehicleAction a){SpawnJob j{static_cast<uint32_t>(a.model),snapshot.ped_low,snapshot.model,0,false,false,SpawnJob::Clock::now()+std::chrono::seconds(5),a.kind};j.placement=a.placement;j.count=a.spawn_count;j.magnitude=a.value;return j;};
    auto tick=[&](SpawnJob& j){return advance(j,snapshot,0,[&](uint64_t h,std::initializer_list<uint64_t> a){return bool(n.invoke(h,a,1));},[&](uint64_t h,std::initializer_list<uint64_t> a){return enhanced::integer(n,h,a);},enhanced::float_cell,enhanced::int_cell);};
    auto launch=start(action);assert(tick(launch)==SpawnResult::Success&&n.created==1&&n.launch_y==60&&n.spawn_z==32);
    action.placement=SpawnPlacement::Rain;action.spawn_count=3;action.value=25;assert(spawn_valid(action,snapshot));auto rain=start(action);
    assert(tick(rain)==SpawnResult::Pending&&n.created==2&&n.spawn_z==55);assert(tick(rain)==SpawnResult::Pending&&n.created==2);
    rain.next={};assert(tick(rain)==SpawnResult::Pending&&n.created==3);rain.next={};assert(tick(rain)==SpawnResult::Success&&n.created==4&&!rain.busy());
    action.spawn_count=9;assert(!spawn_valid(action,snapshot));action.spawn_count=2;rain=start(action);snapshot.writes_enabled=false;assert(tick(rain)==SpawnResult::Failed&&n.created==4);
    std::cout<<"Legacy profile migration, catalogue import and bounded launcher/rain checks passed\n";
}
int main(){extra_tests();assert(legacy::native_index(h::pause_clock)==581&&enhanced::native_index(h::pause_clock)==584);assert(legacy::native_index(h::time_scale)==1981&&enhanced::native_index(h::time_scale)==2032);for(auto h:{vh::model_valid,vh::model_ped,vh::create_ped,vh::create_object,vh::entity_type,vh::get_variation,vh::get_plate,vh::set_plate,vh::extra_on,vh::set_extra,vh::extra_exists,vh::get_colours,vh::set_colours,vh::get_extra_colours,vh::set_extra_colours}){assert(legacy::native_index(h)&&enhanced::native_index(h));}assert(v_vehicle::model_hash("ADDER")==0xB779A091u);exercise<enhanced::Backend,enhanced::Mode>();exercise<legacy::Backend,legacy::Mode>();std::cout<<"Both GTA V backends: model streaming, local spawn readback, occupied/invalid/online refusal, tuning capture/serialization/restore/cancel, typed ped/object spawn, tuning bounds and driver guards passed\n";}

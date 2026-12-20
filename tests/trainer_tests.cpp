#include "core/trainer.hpp"
#include "game/catalog.hpp"
#include "core/presets.hpp"
#include "core/branding.hpp"
#include "core/teleport.hpp"
#include <fstream>
#include <filesystem>
#include <stdexcept>
#include <set>
#include <cstdlib>
#include <iostream>
#include <vector>
#include <string_view>
#include <algorithm>
#include <limits>

using namespace iv;
namespace {
int passed{};
void expect(bool condition,std::string_view description) {
    if(!condition) { std::cerr<<"FAIL: "<<description<<'\n'; std::exit(1); }
    ++passed;
}
struct Fake final : Game {
    PlayerState player{true,true,0,22,0,{10,20,30},100,20,2,12,30,0};
    std::vector<std::string> events;
    bool loaded{},hasWaypoint{true},spawnOK{true},failAdvancedTick{};
    std::optional<float> z,groundAfterScene;
    std::optional<Vec3> road;
    bool failScene{};
    Vec3 last{};
    ControlInput controls{};
    void setControls(ControlInput c) override {controls=c;}
    void releaseMenuControl() override {event("release menu");controls={};}
    PlayerState sample() override { return player; }
    void event(std::string s){events.push_back(std::move(s));}
    int count(std::string s){ return static_cast<int>(std::count(events.begin(),events.end(),s));}
    void god(Handle,bool on) override {event(on?"god+":"god-");}
    void clearWanted(Handle) override {event("wanted");player.wanted=0;}
    void restoreHealth(Handle) override {event("health");player.health=200;}
    void fillArmour(Handle,Handle) override {event("armour");player.armour=100;}
    bool validCar(Handle car) override {return car>0;}
    void carGod(Handle car,bool on) override {event(std::to_string(car)+(on?"+":"-"));}
    void repair(Handle) override {event("repair");}
    bool requestModel(unsigned i) override {event("request");return i<3;}
    bool modelLoaded(unsigned) override {return loaded;}
    void releaseModel(unsigned) override {event("release");}
    bool spawn(unsigned,Handle) override {event("spawn");return spawnOK;}
    bool giveWeapon(Handle,unsigned i) override {event("give");return i<3;}
    void refillAmmo(Handle) override {event("ammo");}
    void removeWeapons(Handle) override {event("remove");}
    void time(unsigned,unsigned) override {event("time");}
    bool weather(unsigned i) override {event("weather");return i<3;}
    void releaseWeather() override {event("normal weather");}
    std::optional<Vec3> waypoint() override {return hasWaypoint?std::optional<Vec3>{{125,33,0}}:std::nullopt;}
    void requestCollision(Vec3) override {event("collision");}
    void loadScene(Vec3) override {
        event("scene");
        if(failScene) throw std::runtime_error("scene unavailable");
        if(groundAfterScene) z=groundAfterScene;
    }
    std::optional<Vec3> nearestRoad(Vec3) override {event("road");return road;}
    std::optional<float> ground(Vec3) override {return z;}
    void teleport(const PlayerState&,Vec3 v) override {event("tp");last=v;}
    std::string advancedCommand(const Command& c,const PlayerState&,AdvancedView& a,Clock::time_point) override {
        event("advanced");
        if(c.action==Action::SpawnModel) a.modelPending=true;
        if(c.action==Action::CancelModel) a.modelPending=false;
        if(c.action==Action::TrainSpawn) a.studio.trainPending=true;
        if(c.action==Action::TrainCancel) a.studio.trainPending=false;
        if(c.action==Action::Stamina) a.stamina=c.enabled;
        if(c.action==Action::FreezeClock) a.freezeClock=c.enabled;
        if(c.action==Action::Cash) throw std::runtime_error("test missing native");
        return "extended command";
    }
    std::optional<std::string> advancedTick(const PlayerState&,AdvancedView&,Clock::time_point) override {
        if(failAdvancedTick) throw std::runtime_error("test update");
        return {};
    }
    void resetAdvanced(const PlayerState&,AdvancedView& a) override { event("reset extended"); a={}; }
    void resetAdvancedSession() override { event("discard extended"); }
};
}
int main() {
    Fake game; Bridge bridge; Trainer trainer(game,bridge);
    auto t=Clock::now();
    auto tick=[&](int ms=0){ trainer.tick(t+std::chrono::milliseconds(ms)); };
    auto send=[&](Action a,bool on=false,unsigned value=0,unsigned extra=0) {
        expect(bridge.submit({a,on,value,extra}),"command accepted");
    };
    tick();
    expect(bridge.view().player.ready,"ready state published");
    send(Action::God,true);send(Action::NeverWanted,true);send(Action::Ammo,true);
    tick();
    expect(game.count("god+")==1,"god mode applied");
    expect(game.count("wanted")==1,"wanted level cleared");
    expect(game.count("ammo")==1,"ammo refill applied");
    send(Action::God,false);tick();
    expect(game.count("god-")==1,"god mode restored");
    send(Action::RestoreHealth);send(Action::FillArmour);tick();
    expect(game.player.health==200&&game.player.armour==100,"health and armour dispatched");
    send(Action::CarGod,true);send(Action::RepairCar);tick();
    expect(game.count("repair")==0,"repair rejected without vehicle");
    game.player.car=44;tick();
    expect(game.count("44+")==1,"current vehicle protected");
    game.player.car=45;tick();
    expect(game.count("44-")==1&&game.count("45+")==1,"old vehicle released; new vehicle protected");
    send(Action::RepairCar);tick();expect(game.count("repair")==1,"driven vehicle repair");
    send(Action::CarGod,false);tick();expect(game.count("45-")==1,"vehicle protection toggle restores damage");
    send(Action::SpawnCar,false,1);tick();
    expect(bridge.view().spawnPending,"async spawn queued");
    expect(game.count("spawn")==0,"does not spawn before model loaded");
    game.loaded=true;tick(20);
    expect(game.count("spawn")==1&&game.count("release")==1,"loads then spawns and releases model");
    expect(!bridge.view().spawnPending,"spawn pending cleared");
    game.loaded=false;send(Action::SpawnCar,false,1);tick(30);tick(5100);
    expect(game.count("spawn")==1&&game.count("release")==2,"timeout releases without spawning");
    send(Action::SpawnCar,false,0);tick(5200);
    game.player.ped=23;tick(5300);
    expect(game.count("release")==3&&!bridge.view().spawnPending,"player change cancels model request");

    send(Action::Waypoint);tick(6000);
    expect(bridge.view().waypointPending&&game.count("tp")==0,"waypoint waits for verified ground");
    game.z=32.f;tick(6050);
    expect(game.count("tp")==1&&game.last.z==33.f&&game.last.x==125.f,"ground result plus clearance used");
    expect(!bridge.view().waypointPending,"waypoint complete");
    game.z.reset();send(Action::Waypoint);tick(6100);game.player.car=0;tick(6200);
    expect(!bridge.view().waypointPending&&game.count("tp")==1,"vehicle change cancels waypoint");
    send(Action::Waypoint);tick(6300);tick(11400);
    expect(!bridge.view().waypointPending&&game.count("tp")==1,"waypoint timeout never teleports");
    game.hasWaypoint=false;send(Action::Waypoint);tick(11500);
    expect(!bridge.view().waypointPending,"no waypoint safely rejected");
    Command tp{Action::Teleport}; tp.position={25,30,40};
    expect(bridge.submit(tp),"coordinate command accepted");tick();
    expect(game.count("tp")==2&&game.last.z==40,"explicit coordinates dispatched");
    tp.position.x=std::numeric_limits<float>::infinity();
    expect(bridge.submit(tp),"invalid command queued to validate");tick();
    expect(game.count("tp")==2,"non-finite coordinates rejected");

    send(Action::SetTime,false,12,30);send(Action::SetTime,false,25,0);
    send(Action::Weather,false,1);tick();
    expect(game.count("time")==1&&bridge.view().weatherForced,"valid time and weather");
    send(Action::GiveWeapon,false,1);send(Action::RemoveWeapons);tick();
    expect(game.count("give")==1&&game.count("remove")==1,"weapon actions dispatched");

    game.player.controllable=false;
    send(Action::RestoreHealth);tick();
    expect(game.count("health")==1,"paused or locked state drops mutation");
    game.player.controllable=true;
    game.player.ready=false; send(Action::FillArmour);tick();
    expect(game.count("armour")==1&&!bridge.view().player.ready,"loading blocks mutation");
    game.player.ready=true;
    send(Action::Reset);tick();
    expect(game.count("normal weather")==1&&!bridge.view().options.ammo&&!bridge.view().options.neverWanted,"reset restores forced weather and toggle state");

    for (int i=0;i<32;++i) expect(bridge.submit({Action::RestoreHealth}),"bounded queue entry");
    expect(!bridge.submit({Action::RestoreHealth}),"bounded queue rejects overflow");
    trainer.resetSession();tick();
    expect(game.count("health")==1,"session reset drops stale queued actions");
    trainer.fail("native unavailable");send(Action::RestoreHealth);tick();
    expect(game.count("health")==1&&!bridge.view().player.ready,"failure suspends subsequent native actions");
    trainer.resetSession();tick();
    expect(bridge.view().player.ready,"new session can resume");
    send(Action::Stamina,true);tick();
    expect(bridge.view().advanced.stamina,"extended toggle published");
    send(Action::Cash);send(Action::RestoreHealth);tick();
    expect(game.count("health")==2,"new native failure does not block baseline command");
    game.failAdvancedTick=true;tick();
    expect(bridge.view().player.ready&&bridge.view().status.find("Extended update failed")!=std::string::npos,"extended tick failure isolated");
    game.failAdvancedTick=false;
    send(Action::SpawnModel,false,123,0);tick();
    expect(bridge.view().advanced.modelPending,"extended streaming job published");
    const auto oldRequests=game.count("request");
    send(Action::SpawnCar,false,1);send(Action::Waypoint);tick();
    expect(game.count("request")==oldRequests&&!bridge.view().waypointPending,"legacy jobs cannot overlap extended model streaming");
    send(Action::CancelModel);tick();
    expect(!bridge.view().advanced.modelPending,"extended cancellation published");
    send(Action::SpawnCar,false,1);tick();
    const auto advancedBefore=game.count("advanced");
    send(Action::SpawnModel,false,123,0);tick();
    expect(game.count("advanced")==advancedBefore,"extended spawn waits for legacy streaming");
    send(Action::Reset);tick();
    expect(!bridge.view().advanced.stamina&&!bridge.view().spawnPending,"reset clears extended toggles and old jobs");
    game.player.controllable=false;
    send(Action::Stamina,true);tick();
    expect(!bridge.view().advanced.stamina,"control lock discards extended commands");
    game.player.controllable=true;
    send(Action::FreezeClock,true);tick();
    send(Action::SetTime,false,13,30);tick();
    expect(!bridge.view().advanced.freezeClock,"clock set releases freeze");
    trainer.resetSession();tick();
    expect(!bridge.view().advanced.modelPending&&game.count("discard extended")>=1,"extended session reset clears state");
    expect(parseModel(" BANSHEE ")==0xC1E908D2u,"known JOAAT and case");
    expect(parseModel("0xc1e908d2")==0xC1E908D2u,"hex hash input");
    expect(!parseModel("")&&!parseModel("0x")&&!parseModel("0x123z")&&!parseModel("bad model"),"invalid model strings");
    expect(catalog(ModelKind::Vehicle).size()>=170,"large vehicle catalogue");
    expect(catalog(ModelKind::Ped).size()==685,"base and episode ped count");
    expect(catalog(ModelKind::Object).size()==1337,"SDK object count");
    for(auto kind:{ModelKind::Vehicle,ModelKind::Ped,ModelKind::Object}) {
        std::set<unsigned> hashes;
        bool valid=true;
        for(const auto& model:catalog(kind)) {
            if(!model.hash||parseModel(model.name)!=model.hash||!hashes.insert(model.hash).second) valid=false;
        }
        expect(valid,"catalogue entries unique, nonzero and hash round-trip");
    }
    expect(availableWeapon(episodeWeapons[1],1)&&availableWeapon(episodeWeapons[1],2)&&!availableWeapon(episodeWeapons[1],0),"shared episode weapon gate");
    expect(!availableWeapon(episodeWeapons[0],0)&&availableWeapon(episodeWeapons[0],1)&&!availableWeapon(episodeWeapons[0],2),"TLAD-only weapon gate");
    expect(availableWeapon(episodeWeapons[14],2)&&!availableWeapon(episodeWeapons[14],99),"parachute and unknown episode gate");
    // The render thread may stop updating during a device/focus transition.
    ControlInput input{};input.menuCapture=true;input.captured=t;input.forward=1.f;
    bridge.setControls(input);tick(10);
    expect(game.controls.menuCapture&&game.controls.forward==1.f,"fresh render-thread input reaches game thread");
    tick(201);expect(!game.controls.menuCapture&&game.controls.forward==0.f,"stale capture automatically expires");
    tick(-1);expect(!game.controls.menuCapture,"future-dated capture rejected");
    bridge.setControls(input);tick();
    expect(bridge.view().player.ready&&game.controls.menuCapture,"capture does not discard trainer's commands");
    const int heals=game.count("health");send(Action::RestoreHealth);tick();
    expect(game.count("health")==heals+1,"gameplay commands pass while menu owns input");
    bridge.setControls({});tick();
    expect(!game.controls.menuCapture,"menu closure clears capture");
    trainer.fail("capture recovery");expect(game.count("release menu")==2,"failure explicitly releases menu lock");
    trainer.resetSession();tick();
    send(Action::TrainSpawn);tick();
    expect(bridge.view().advanced.studio.trainPending,"train streaming state published");
    const int trainRequests=game.count("request"),advancedCalls=game.count("advanced");
    send(Action::SpawnCar,false,1);send(Action::VehiclePresetSpawn);send(Action::EntityClone);send(Action::Waypoint);tick();
    expect(game.count("request")==trainRequests&&game.count("advanced")==advancedCalls&&!bridge.view().waypointPending,"train job excludes other streaming requests");
    send(Action::TrainCancel);tick();
    expect(!bridge.view().advanced.studio.trainPending,"train cancellation published");
    game.hasWaypoint=true;send(Action::Waypoint);tick();
    send(Action::TrainSpawn);send(Action::SpawnCar,false,0);tick();
    expect(bridge.view().waypointPending&&!bridge.view().advanced.studio.trainPending&&!bridge.view().spawnPending,"waypoint blocks spawn requests");
    send(Action::Reset);tick();

    PresetStore data;
    VehiclePreset car{};car.name="My \"Banshee\"";car.model=0xC1E908D2u;car.primary=10;car.dirt=3.25f;car.livery=-1;
    OutfitPreset outfit{};outfit.name="Niko winter";outfit.model=0x6F0783F5u;outfit.parts[4]={2,3,true};
    LoadoutPreset loadout{};loadout.name="Episode loadout";loadout.episode=2;loadout.equipped=7;loadout.weapons={{7,180},{14,600}};
    data.vehicles.push_back(car);data.outfits.push_back(outfit);data.loadouts.push_back(loadout);
    const auto encoded=serializePresets(data);
    PresetStore recovered;std::string error;
    expect(parsePresets(encoded,recovered,error),"mixed preset catalogue parses");
    expect(serializePresets(recovered)==encoded,"all preset data round-trips");
    expect(recovered.outfits[0].parts[4].texture==3&&recovered.vehicles[0].name==car.name,"outfit and escaped names preserved");
    expect(!parsePresets("IVTRAINER_PRESETS 2\n",recovered,error)&&serializePresets(recovered)==encoded,"unsupported version preserves existing data");
    expect(!parsePresets(encoded+"W bad 2 7 2 7 20 7 30\n",recovered,error),"duplicate weapon rejected");
    expect(!parsePresets(encoded+"V incomplete 12\n",recovered,error)&&serializePresets(recovered)==encoded,"truncated preset rejected without data loss");
    expect(!parsePresets(encoded+encoded.substr(encoded.find('\n')+1),recovered,error),"duplicate preset identifiers rejected");
    expect(!validPresetName("")&&!validPresetName("bad\nname"),"preset name validation");
    car.primary=999;expect(!validVehiclePreset(car),"invalid paint rejected");
    const auto path=std::filesystem::temp_directory_path()/("aurora-iv-test-"+std::to_string(Clock::now().time_since_epoch().count())+".txt");
    expect(writePresets(path,data,error),"preset file written");
    data.vehicles[0].dirt=7.f;
    expect(writePresets(path,data,error),"existing preset file replaced");
    expect(readPresets(path,recovered,error)&&serializePresets(data)==serializePresets(recovered),"disk replacement round-trips");
    data.vehicles[0].model=0;
    expect(!writePresets(path,data,error)&&readPresets(path,recovered,error)&&recovered.vehicles[0].model==car.model,"invalid update leaves valid disk file untouched");
    std::filesystem::remove(path);
    expect(readPresets(path,recovered,error)&&recovered.vehicles.empty(),"missing file starts an empty library");
    // New branding must not discard or overwrite existing user data.
    namespace fs = std::filesystem;
    namespace brand = iv::branding;
    const auto migrationRoot=fs::temp_directory_path()/("aurora-iv-migration-"+std::to_string(Clock::now().time_since_epoch().count()));
    fs::create_directory(migrationRoot);
    for(auto kind:{brand::File::Preferences,brand::File::Layout,brand::File::Locations,brand::File::Presets}) {
        const auto newPath=brand::dataFile(migrationRoot,kind);
        const auto older=migrationRoot/(std::wstring(L"IVStoryTrainer")+brand::extension(kind));
        expect(brand::readFile(migrationRoot,kind)==newPath,"no previous file selects new Aurora path");
        {std::ofstream out(older);out<<"original legacy data";}
        expect(brand::readFile(migrationRoot,kind)==older,"legacy data fallback");
        {std::ofstream out(newPath);out<<"new Aurora data";}
        expect(brand::readFile(migrationRoot,kind)==newPath,"Aurora file takes precedence");
        std::ifstream original(older);std::string previous;std::getline(original,previous);
        expect(previous=="original legacy data","legacy file is preserved unchanged");
    }
    expect(brand::dataFile(migrationRoot,brand::File::Log).filename()=="AuroraIV.log","new branded diagnostic file");
    const auto legacyPresets=migrationRoot/L"IVStoryTrainer.presets";
    const auto auroraPresets=brand::dataFile(migrationRoot,brand::File::Presets);
    fs::remove(auroraPresets);
    data.vehicles[0].model=car.model;
    expect(writePresets(legacyPresets,data,error),"prepare valid legacy preset data");
    expect(readPresets(brand::readFile(migrationRoot,brand::File::Presets),recovered,error)&&serializePresets(recovered)==serializePresets(data),"legacy preset migration reads unchanged data");
    recovered.vehicles[0].dirt=2.f;
    expect(writePresets(auroraPresets,recovered,error),"save migrated data under Aurora name");
    expect(readPresets(legacyPresets,recovered,error)&&recovered.vehicles[0].dirt==7.f,"saving Aurora presets leaves legacy data intact");
    expect(readPresets(brand::readFile(migrationRoot,brand::File::Presets),recovered,error)&&recovered.vehicles[0].dirt==2.f,"subsequent loads choose migrated presets");
    fs::remove_all(migrationRoot);
    // Independent waypoint regressions: don't rely on the earlier fake's timebase.
    namespace tele=iv::teleportation;
    expect(tele::groundSampleValid(32.f,1000.f,0),"IV ground output survives a zero/unreliable return value");
    expect(tele::groundSampleValid(0.f,50.f,1),"real zero height accepted with explicit success");
    expect(!tele::groundSampleValid(0.f,50.f,0),"ambiguous zero not used as ground");
    expect(!tele::groundSampleValid(std::numeric_limits<float>::quiet_NaN(),50.f,1),"unwritten output rejected");
    expect(!tele::groundSampleValid(52.f,50.f,1),"ground above probe rejected");
    expect(!tele::groundSampleValid(-201.f,50.f,1),"out-of-world ground rejected");
    expect(tele::nearbyRoadValid({125,33,0},{130,34,12}),"nearby valid road accepted");
    expect(!tele::nearbyRoadValid({125,33,0},{300,33,12}),"far-off road rejected");
    Fake warpGame;Bridge warpBridge;Trainer warp(warpGame,warpBridge);
    const auto moment=Clock::now();
    auto runWarp=[&](int milliseconds){warp.tick(moment+std::chrono::milliseconds(milliseconds));};
    auto submitWarp=[&](Command command){expect(warpBridge.submit(command),"teleport command submitted");};
    runWarp(0);
    warpGame.groundAfterScene=28.f;
    submitWarp({Action::Waypoint});runWarp(1);
    expect(warpGame.count("scene")==1&&warpGame.count("tp")==1,"unstreamed target loads once then teleports");
    expect(warpGame.last.x==125.f&&warpGame.last.z==29.f&&!warpBridge.view().waypointPending,"scene-loaded exact waypoint used");
    warpGame.groundAfterScene.reset();warpGame.z=40;
    submitWarp({Action::Waypoint});runWarp(10);
    expect(warpGame.count("scene")==1&&warpGame.count("tp")==2&&warpGame.last.z==41.f,"loaded terrain uses fast path");
    warpGame.z.reset();warpGame.road=Vec3{130,36,15};
    submitWarp({Action::Waypoint});runWarp(100);
    expect(warpGame.count("scene")==2&&warpBridge.view().waypointPending,"distant job starts scene streaming");
    runWarp(150);runWarp(500);
    expect(warpGame.count("scene")==2&&warpGame.count("road")==0,"preload is not repeated each tick; wait briefly for exact ground");
    runWarp(1200);
    expect(warpGame.count("scene")==3&&warpGame.count("tp")==3&&warpGame.last.x==130&&warpGame.last.z==16,"road fallback streams actual path node");
    expect(!warpBridge.view().waypointPending&&warpBridge.view().status.find("road fallback")!=std::string::npos,"fallback success explicitly reported");
    warpGame.road=Vec3{300,250,15};
    submitWarp({Action::Waypoint});runWarp(1300);runWarp(2500);
    expect(warpGame.count("tp")==3&&warpBridge.view().waypointPending,"distant fallback never teleports");
    runWarp(6500);
    expect(warpGame.count("tp")==3&&!warpBridge.view().waypointPending,"no valid destination remains at original position");
    warpGame.road={};
    submitWarp({Action::Waypoint});runWarp(7000);
    submitWarp({Action::CancelWaypoint});runWarp(7100);
    expect(!warpBridge.view().waypointPending&&warpGame.count("tp")==3,"cancel leaves player in place");
    Command coordinate{Action::Teleport};coordinate.position={15,25,35};
    const auto scenes=warpGame.count("scene");
    submitWarp(coordinate);runWarp(7200);
    expect(warpGame.count("scene")==scenes+1&&warpGame.last.z==35.f&&warpGame.count("tp")==4,"coordinate teleport loads scene and preserves exact Z");
    warpGame.failScene=true;
    submitWarp(coordinate);runWarp(7300);
    expect(warpBridge.view().player.ready&&warpGame.count("tp")==4,"scene native failure doesn't suspend trainer or place player blindly");
    std::cout<<"PASS: "<<passed<<" trainer logic checks\n";
}

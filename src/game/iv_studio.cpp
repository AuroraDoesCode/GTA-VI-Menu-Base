#include "game/iv_game.hpp"
#include "game/catalog.hpp"
#include "game/native.hpp"
#include "log.hpp"
#include "core/branding.hpp"
#include "core/train_service.hpp"
#include <algorithm>
#include <cmath>
#include <limits>
#include <numbers>
#include <random>
#include <stdexcept>

namespace iv {
using namespace Scripting;
using namespace native;
namespace {
constexpr float rad=std::numbers::pi_v<float>/180.f;
bool finite(float f) {return std::isfinite(f);}
bool validPos(Vec3 v) {return finite(v.x)&&finite(v.y)&&finite(v.z)&&std::abs(v.x)<10000&&std::abs(v.y)<10000&&v.z>=-200&&v.z<=2000;}
bool validToken(const std::string& s) {
    return !s.empty()&&s.size()<96&&std::all_of(s.begin(),s.end(),[](unsigned char c){return c>=32&&c<127;});
}
std::string state(const char* s,bool on) {return std::string(s)+(on?" enabled.":" disabled.");}
Vec3 step(Vec3 p,float yaw,float pitch,const ControlInput& input,float amount) {
    const float y=yaw*rad,x=pitch*rad;
    const float f=input.forward,s=input.strafe,z=input.vertical;
    const float norm=std::max(1.f,std::sqrt(f*f+s*s+z*z));
    p.x+=(-std::sin(y)*std::cos(x)*f+std::cos(y)*s)*amount/norm;
    p.y+=( std::cos(y)*std::cos(x)*f+std::sin(y)*s)*amount/norm;
    p.z+=(std::sin(x)*f+z)*amount/norm;
    return p;
}
bool knownWeapon(unsigned id,unsigned ep) {
    switch(id) {
    case 1:case 3:case 4:case 5:case 7:case 9:case 10:case 11:case 12:case 13:case 14:case 15:case 16:case 17:case 18:return true;
    default:for(const auto& w:episodeWeapons) if(w.id==id&&availableWeapon(w,ep)) return true;return false;
    }
}
bool rangedWeapon(unsigned id,unsigned ep) {
    if(!knownWeapon(id,ep)) return false;
    return id!=1&&id!=2&&id!=3&&id!=4&&id!=5&&id!=24&&id!=28&&id!=36&&id!=41;
}
std::filesystem::path presetFile() {return branding::dataFile(gameDirectory(),branding::File::Presets);}
std::filesystem::path presetReadFile() {return branding::readFile(gameDirectory(),branding::File::Presets);}
template<class T> auto named(std::vector<T>& items,const std::string& name) {
    return std::find_if(items.begin(),items.end(),[&](const T& p){return p.name==name;});
}
template<class T> void upsert(std::vector<T>& items,T item) {
    auto i=named(items,item.name);
    if(i==items.end()) items.push_back(std::move(item));else *i=std::move(item);
}
void checkName(const std::string& name) {if(!validPresetName(name)) throw std::runtime_error("Enter a valid preset name");}
template<class F> void changePresets(StudioView& s,F change) {
    // Commit disk and view together; do not overwrite a malformed file.
    if(!s.presetsLoaded) throw std::runtime_error("Reload presets before editing (file could not be read)");
    auto next=s.presets;
    change(next);
    std::string error;
    if(!writePresets(presetFile(),next,error)) throw std::runtime_error(error);
    s.presets=std::move(next);
}
template<unsigned Hash,typename... Args>
void safe(Args... args) noexcept { try {call<Hash>(args...);} catch(...) {} }
std::optional<float> trainTelemetry(Handle train) noexcept {
    float speed=std::numeric_limits<float>::quiet_NaN();
    try {call<NATIVE_GET_CAR_SPEED>(train,&speed);}
    catch(...) {return {};}
    if(!std::isfinite(speed)) return {};
    return speed;
}
void writeTrain(Handle train,const TrainWrite& write) {
    dispatchTrainWrite(write,
        [train](float speed){call<NATIVE_SET_TRAIN_CRUISE_SPEED>(train,speed);},
        [train](float speed){call<NATIVE_SET_TRAIN_SPEED>(train,speed);});
}
struct CameraCommands {
    int token{};
    CameraCommands() {call<NATIVE_BEGIN_CAM_COMMANDS>(&token);}
    ~CameraCommands() {safe<NATIVE_END_CAM_COMMANDS>(&token);}
};
}
IvGame::Identity IvGame::identity(Handle h,bool vehicle) {
    unsigned model{};
    if(vehicle) {if(!validCar(h)) throw std::runtime_error("Vehicle not available");call<NATIVE_GET_CAR_MODEL>(h,&model);}
    else {if(!h||!yes<NATIVE_DOES_CHAR_EXIST>(h)) throw std::runtime_error("Character not available");call<NATIVE_GET_CHAR_MODEL>(h,&model);}
    return {h,model,vehicle};
}
bool IvGame::identityValid(const Identity& i) {
    if(!i.handle) return false;
    unsigned model{};
    if(i.vehicle) {if(!validCar(i.handle)) return false;call<NATIVE_GET_CAR_MODEL>(i.handle,&model);}
    else {if(!yes<NATIVE_DOES_CHAR_EXIST>(i.handle))return false;call<NATIVE_GET_CHAR_MODEL>(i.handle,&model);}
    return model==i.model;
}
void IvGame::stopNoclip(StudioView& s) {
    const auto old=noclipEntity_;noclipEntity_.reset();s.noclip=false;
    if(old&&identityValid(*old)) {
        if(old->vehicle) {safe<NATIVE_SET_CAR_COLLISION>(old->handle,true);safe<NATIVE_FREEZE_CAR_POSITION>(old->handle,false);}
        else {safe<NATIVE_SET_CHAR_COLLISION>(old->handle,true);safe<NATIVE_FREEZE_CHAR_POSITION>(old->handle,false);}
    }
}
void IvGame::stopCamera(StudioView& s) {
    const auto old=cameraHandle_;cameraHandle_=0;s.camera=false;
    if(!old) return;
    // Restore the ordinary gameplay camera, even if one cleanup call cannot resolve.
    try {CameraCommands scope;safe<NATIVE_SET_CAM_ACTIVE>(old,false);safe<NATIVE_SET_CAM_PROPAGATE>(old,false);
        safe<NATIVE_ACTIVATE_SCRIPTED_CAMS>(false,false);safe<NATIVE_DESTROY_CAM>(old);}
    catch(...) {safe<NATIVE_ACTIVATE_SCRIPTED_CAMS>(false,false);safe<NATIVE_DESTROY_CAM>(old);}
}
void IvGame::cancelAnimation(StudioView& s,bool stop) {
    auto pending=std::move(animJob_);animJob_.reset();s.animPending=false;
    auto active=std::move(activeAnim_);activeAnim_.reset();s.animActive=false;
    if(pending) safe<NATIVE_REMOVE_ANIMS>(pending->dictionary.c_str());
    if(active) {
        if(stop&&yes<NATIVE_DOES_CHAR_EXIST>(active->ped)) safe<NATIVE_CLEAR_CHAR_TASKS>(active->ped);
        safe<NATIVE_REMOVE_ANIMS>(active->dictionary.c_str());
    }
}
void IvGame::cancelTrain(StudioView& s) {
    const bool pending=trainJob_.has_value();trainJob_.reset();s.trainPending=false;
    if(pending) safe<NATIVE_MARK_MODEL_AS_NO_LONGER_NEEDED>(MODEL_SUBWAY_LO);
}
std::optional<std::string> IvGame::updateTrains(StudioView& s,float elapsed) {
    return serviceTrains(s.trains,elapsed,
        [this](const TrainRecord& t){return identityValid({t.handle,t.model,true});},
        trainTelemetry,writeTrain);
}
namespace {
// Use SDK-native IDs for ScriptHook resolution, not the alternate IDs in public native databases.
Vec3 worldOffset(Handle h,float x,float y,float z) {
    const float nan=std::numeric_limits<float>::quiet_NaN();
    Vec3 out{nan,nan,nan};
    call<NATIVE_GET_OFFSET_FROM_CAR_IN_WORLD_COORDS>(h,x,y,z,&out.x,&out.y,&out.z);
    if(!validPos(out))throw std::runtime_error("Invalid vehicle world offset");
    return out;
}
}
void IvGame::updateDriverCamera() {
    auto& d=*trainDriver_;
    const float dir=d.motion.reverse?-1.f:1.f;
    const auto eye=worldOffset(d.train.handle,0.f,dir*(d.motion.chase?-10.f:7.7f),d.motion.chase?4.f:1.5f);
    const auto target=worldOffset(d.train.handle,0.f,dir*(d.motion.chase?2.f:18.f),d.motion.chase?1.f:1.5f);
    const float dx=target.x-eye.x,dy=target.y-eye.y,dz=target.z-eye.z;
    CameraCommands scope;
    call<NATIVE_SET_CAM_POS>(d.cam,eye.x,eye.y,eye.z);
    call<NATIVE_SET_CAM_ROT>(d.cam,std::atan2(dz,std::hypot(dx,dy))/rad,0.f,std::atan2(-dx,dy)/rad);
}
void IvGame::stopTrainDriver(bool returnToBoarding) noexcept {
    if(!trainDriver_)return;
    const auto d=*trainDriver_;trainDriver_.reset();stoppedDriverSerial_=d.serial;
    try {if(identityValid(d.train))writeTrain(d.train.handle,{0.f,0.f});}catch(...) {}
    if(d.cam) {
        try {CameraCommands scope;safe<NATIVE_SET_CAM_ACTIVE>(d.cam,false);safe<NATIVE_SET_CAM_PROPAGATE>(d.cam,false);
            safe<NATIVE_ACTIVATE_SCRIPTED_CAMS>(false,false);safe<NATIVE_DESTROY_CAM>(d.cam);}
        catch(...) {safe<NATIVE_ACTIVATE_SCRIPTED_CAMS>(false,false);safe<NATIVE_DESTROY_CAM>(d.cam);}
    }
    try {
        Handle current{};call<NATIVE_GET_PLAYER_CHAR>(d.player,&current);
        if(d.attachmentRequested&&current==d.ped&&yes<NATIVE_DOES_CHAR_EXIST>(d.ped)) {
            call<NATIVE_DETACH_PED>(d.ped,true);
            if(returnToBoarding&&!yes<NATIVE_IS_CHAR_DEAD>(d.ped)&&validPos(d.boarding)) {
                try {loadScene(d.boarding);requestCollision(d.boarding);}catch(...) {}
                safe<NATIVE_SET_CHAR_COORDINATES_NO_OFFSET>(d.ped,d.boarding.x,d.boarding.y,d.boarding.z);
                safe<NATIVE_SET_CHAR_HEADING>(d.ped,d.heading);
            }
        }
    }catch(...) {}
}
std::string IvGame::enterTrainDriver(const Command& c,const PlayerState& p,StudioView& s,TrainRecord& t) {
    if(trainDriver_)return "Manual driving already active.";
    if(s.camera||s.noclip||s.vehicleFrozen||s.cruise||s.animActive||s.animPending)
        return "Disable free camera, noclip, vehicle freeze, cruise or animations first.";
    if(yes<NATIVE_IS_CHAR_IN_ANY_CAR>(p.ped)||yes<NATIVE_IS_CHAR_IN_ANY_TRAIN>(p.ped)||yes<NATIVE_IS_PED_ATTACHED_TO_ANY_CAR>(p.ped))
        return "Stand on foot near the train before boarding.";
    if(!TrainMotion::validRates(c.trainRates.acceleration,c.trainRates.braking))return "Invalid throttle or brake rate.";
    const auto speed=trainTelemetry(t.handle);
    if(!TrainMotion::validSample(speed)||std::abs(*speed)>.25f)return "Stop the selected train before boarding.";
    const auto boarding=p.pos;const auto centre=worldOffset(t.handle,0,0,0);
    if(!validPos(boarding)||std::hypot(std::hypot(centre.x-boarding.x,centre.y-boarding.y),centre.z-boarding.z)>80.f)
        return "Stand within 80 metres of the selected stopped train.";
    TrainDriverSession d{};d.serial=t.serial;d.train={t.handle,t.model,true};d.ped=p.ped;d.player=p.player;
    d.boarding=boarding;d.motion.rates=c.trainRates;
    call<NATIVE_GET_CHAR_HEADING>(p.ped,&d.heading);
    if(!finite(d.heading))return "Invalid boarding heading.";
    trainDriver_=d;
    try {
        writeTrain(t.handle,{0.f,0.f});
        t.motion.stopNow();
        if(!inputPlayer_) {
            call<NATIVE_SET_PLAYER_CONTROL>(p.player,false);inputPlayer_=p.player;inputPed_=p.ped;
        }
        if(!cameraControlCaptured_) {
            try {call<NATIVE_SET_GAME_CAMERA_CONTROLS_ACTIVE>(false);cameraControlCaptured_=true;}catch(...) {}
        }
        trainDriver_->attachmentRequested=true;
        call<NATIVE_ATTACH_PED_TO_CAR>(p.ped,t.handle,i32{0},0.f,4.5f,.25f,0.f,180.f,true,true);
        if(!yes<NATIVE_IS_PED_ATTACHED_TO_ANY_CAR>(p.ped))throw std::runtime_error("Train did not accept the scripted ped attachment");
        {
            CameraCommands scope;auto& cam=trainDriver_->cam;
            call<NATIVE_CREATE_CAM>(u32{14},&cam);
            if(!cam||!yes<NATIVE_DOES_CAM_EXIST>(cam))throw std::runtime_error("Train camera creation failed");
            call<NATIVE_SET_CAM_FOV>(cam,70.f);
            call<NATIVE_SET_CAM_ACTIVE>(cam,true);call<NATIVE_SET_CAM_PROPAGATE>(cam,true);
            call<NATIVE_ACTIVATE_SCRIPTED_CAMS>(true,true);
        }
        updateDriverCamera();
        t.motion.relinquish();stoppedDriverSerial_=0;
        s.trainDriverSerial=t.serial;s.trainDriverCommand=0;s.trainDriverReverse=false;s.trainDriverChase=false;
        return "Scripted cab active. Close menu: W throttle, S brake, Space stop, R reverse, C camera, F exit.";
    }catch(...) {
        stopTrainDriver(true);t.motion.stopNow();
        if(!controls_.menuCapture)releaseMenuControl();
        throw;
    }
}
std::optional<std::string> IvGame::updateTrainDriver(const PlayerState& p,StudioView& s,float elapsed) {
    auto syncStopped=[&] {
        if(stoppedDriverSerial_) {
            for(auto& t:s.trains)if(t.serial==stoppedDriverSerial_)t.motion.stopNow();
            stoppedDriverSerial_=0;
        }
        if(!trainDriver_) {s.trainDriverSerial=0;s.trainDriverCommand=0;s.trainDriverReverse=s.trainDriverChase=false;}
    };
    syncStopped();
    if(!trainDriver_)return {};
    auto fail=[&](const std::string& msg,bool returnToBoarding) -> std::optional<std::string> {
        stopTrainDriver(returnToBoarding);syncStopped();
        if(!controls_.menuCapture)releaseMenuControl();
        return msg;
    };
    try {
        auto& d=*trainDriver_;
        if(d.ped!=p.ped||d.player!=p.player)return fail("Train driving ended: character changed.",false);
        auto t=std::find_if(s.trains.begin(),s.trains.end(),[&](auto& t){return t.serial==d.serial;});
        if(t==s.trains.end()||!identityValid(d.train)||!yes<NATIVE_IS_PED_ATTACHED_TO_ANY_CAR>(d.ped)||!yes<NATIVE_DOES_CAM_EXIST>(d.cam))
            return fail("Train driving ended: train, attachment or camera unavailable.",true);
        // Only the manual controller writes the boarded train's speeds.
        auto keys=controls_.train;
        if(controls_.menuCapture)keys={};
        const auto write=d.motion.step(keys,elapsed,t->measured);
        if(d.motion.exitRequested)return fail("Left scripted cab; stop hold and return to boarding position requested.",true);
        writeTrain(d.train.handle,write);
        t->motion.commanded=t->motion.target=write.cruise;
        s.trainDriverCommand=write.cruise;s.trainDriverReverse=d.motion.reverse;s.trainDriverChase=d.motion.chase;
        updateDriverCamera();
    }catch(const std::exception& e){return fail(std::string("Manual train control ended: ")+e.what(),true);}
    return {};
}
std::optional<std::string> IvGame::updateNeons(const PlayerState& p,StudioView& s,Clock::time_point now) {
    std::optional<std::string> message;
    for(auto it=s.neons.begin();it!=s.neons.end();) {
        auto& n=*it;
        try {
            if(!identityValid({n.handle,n.model,true})) {it=s.neons.erase(it);continue;}
            if(!n.fault&&n.settings.intensity>0.f) {
                const auto centre=worldOffset(n.handle,0,0,0);
                if(std::hypot(std::hypot(centre.x-p.pos.x,centre.y-p.pos.y),centre.z-p.pos.z)<=80.f) {
                    const auto rgb=neonColour(n.settings,std::chrono::duration<double>(now.time_since_epoch()).count());
                    for(auto local:neonPoints(n.settings)) {
                        const auto pos=worldOffset(n.handle,local.x,local.y,local.z);
                        call<NATIVE_DRAW_LIGHT_WITH_RANGE>(pos.x,pos.y,pos.z,i32{rgb[0]},i32{rgb[1]},i32{rgb[2]},n.settings.range,n.settings.intensity);
                    }
                }
            }
        }catch(const std::exception& e){if(!n.fault)message=std::string("Neon drawing failed; reapply to retry: ")+e.what();n.fault=true;}
        ++it;
    }
    return message;
}

void IvGame::removeEntityBlip(EntityRecord& e) {
    if(e.blip) {if(yes<NATIVE_DOES_BLIP_EXIST>(e.blip)) call<NATIVE_REMOVE_BLIP>(e.blip);e.blip=0;}
}
VehiclePreset IvGame::inspectVehicle(Handle car,const std::string& name) {
    VehiclePreset p;
    p.name=name;
    call<NATIVE_GET_CAR_MODEL>(car,&p.model);
    call<NATIVE_GET_CAR_COLOURS>(car,&p.primary,&p.secondary);
    call<NATIVE_GET_EXTRA_CAR_COLOURS>(car,&p.extra1,&p.extra2);
    call<NATIVE_GET_CAR_HEALTH>(car,&p.body);
    p.engine=call<NATIVE_GET_ENGINE_HEALTH,f32>(car);
    p.tank=call<NATIVE_GET_PETROL_TANK_HEALTH,f32>(car);
    call<NATIVE_GET_VEHICLE_DIRT_LEVEL>(car,&p.dirt);
    i32 count{};
    call<NATIVE_GET_NUM_CAR_LIVERIES>(car,&count);
    if(count>0) {i32 value{-1};call<NATIVE_GET_CAR_LIVERY>(car,&value);if(value>=0&&value<count)p.livery=value;}
    return p;
}
void IvGame::applyVehiclePreset(Handle car,const VehiclePreset& p) {
    if(!validVehiclePreset(p)) throw std::runtime_error("Invalid vehicle preset");
    unsigned model{};call<NATIVE_GET_CAR_MODEL>(car,&model);
    if(model!=p.model) throw std::runtime_error("Preset model does not match vehicle");
    call<NATIVE_CHANGE_CAR_COLOUR>(car,p.primary,p.secondary);
    call<NATIVE_SET_EXTRA_CAR_COLOURS>(car,p.extra1,p.extra2);
    call<NATIVE_SET_CAR_HEALTH>(car,p.body);
    call<NATIVE_SET_ENGINE_HEALTH>(car,p.engine);
    call<NATIVE_SET_PETROL_TANK_HEALTH>(car,p.tank);
    call<NATIVE_SET_VEHICLE_DIRT_LEVEL>(car,p.dirt);
    if(p.livery>=0) {i32 count{};call<NATIVE_GET_NUM_CAR_LIVERIES>(car,&count);if(p.livery<count) call<NATIVE_SET_CAR_LIVERY>(car,p.livery);}
}
void IvGame::readInventory(Handle ped,StudioView& s) {
    s.inventory.clear();
    const auto episode=call<NATIVE_GET_CURRENT_EPISODE,u32>();
    for(unsigned slot=1;slot<13;++slot) {
        u32 weapon{},unknown1{},unknown2{};
        call<NATIVE_GET_CHAR_WEAPON_IN_SLOT>(ped,slot,&weapon,&unknown1,&unknown2);
        if(!knownWeapon(weapon,episode)) continue;
        if(std::any_of(s.inventory.begin(),s.inventory.end(),[&](auto w){return w.id==weapon;})) continue;
        unsigned ammo{};call<NATIVE_GET_AMMO_IN_CHAR_WEAPON>(ped,weapon,&ammo);s.inventory.push_back({weapon,ammo});
    }
    s.currentWeapon=0;s.clipAmmo=s.maxClip=0;
    (void)call<NATIVE_GET_CURRENT_CHAR_WEAPON,u32>(ped,&s.currentWeapon);
    if(rangedWeapon(s.currentWeapon,episode)) {
        (void)yes<NATIVE_GET_AMMO_IN_CLIP>(ped,s.currentWeapon,&s.clipAmmo);
        call<NATIVE_GET_MAX_AMMO_IN_CLIP>(ped,s.currentWeapon,&s.maxClip);
    }
}
std::string IvGame::studioCommand(const Command& c,const PlayerState& p,AdvancedView& a,Clock::time_point now) {
    auto& s=a.studio;
    auto car=[&](){if(!validCar(p.car)) throw std::runtime_error("Drive a vehicle first");return p.car;};
    auto onFoot=[&](){if(yes<NATIVE_IS_CHAR_IN_ANY_CAR>(p.ped)) throw std::runtime_error("Exit the vehicle first");};
    auto entity=[&]() -> EntityRecord& {
        const auto i=std::find_if(a.entities.begin(),a.entities.end(),[&](const auto& e){return e.serial==c.value;});
        if(i==a.entities.end()||!entityValid(*i)) throw std::runtime_error("Tracked entity unavailable");
        return *i;
    };
    auto ped=[&](){auto& e=entity();if(e.kind!=ModelKind::Ped||e.handle==p.ped) throw std::runtime_error("Select a spawned pedestrian");return e.handle;};
    auto positive=[&](float v){if(!finite(v)||v<=0) throw std::runtime_error("Value must be finite and positive");return v;};
    auto train=[&]() -> TrainRecord& {
        auto i=std::find_if(s.trains.begin(),s.trains.end(),[&](const auto& t){return t.serial==c.value;});
        if(i==s.trains.end()||!identityValid({i->handle,i->model,true})) throw std::runtime_error("Tracked train unavailable");
        return *i;
    };
    switch(c.action) {
    case Action::NoclipSpeed:s.noclipSpeed=positive(c.number);return "Noclip movement speed set.";
    case Action::CameraSpeed:s.cameraSpeed=positive(c.number);return "Free camera movement speed set.";
    case Action::Noclip: {
        if(!c.enabled) {stopNoclip(s);return "Noclip disabled; physics restored.";}
        if(s.noclip) return "Noclip already enabled.";
        if(s.camera||s.vehicleFrozen) return "Disable free camera or vehicle freeze first.";
        if(!p.car) onFoot();
        auto i=identity(p.car?p.car:p.ped,p.car!=0);
        // Track ownership before applying native flags, and roll back partial setup.
        noclipEntity_=i;s.noclip=true;
        try {
            if(i.vehicle) {call<NATIVE_SET_CAR_COLLISION>(i.handle,false);call<NATIVE_FREEZE_CAR_POSITION>(i.handle,true);}
            else {call<NATIVE_SET_CHAR_COLLISION>(i.handle,false);call<NATIVE_FREEZE_CHAR_POSITION>(i.handle,true);}
        } catch(...) {stopNoclip(s);throw;}
        return "Noclip enabled. Close menu; use numpad movement keys.";
    }
    case Action::Camera: {
        if(!c.enabled) {stopCamera(s);return "Gameplay camera restored.";}
        if(s.camera) return "Free camera already enabled.";
        if(s.noclip) return "Disable noclip first.";
        Handle gameplay{};
        call<NATIVE_GET_GAME_CAM>(&gameplay);
        if(!gameplay||!yes<NATIVE_DOES_CAM_EXIST>(gameplay)) return "Gameplay camera unavailable.";
        call<NATIVE_GET_CAM_POS>(gameplay,&s.cameraPos.x,&s.cameraPos.y,&s.cameraPos.z);
        call<NATIVE_GET_CAM_ROT>(gameplay,&s.cameraRot.x,&s.cameraRot.y,&s.cameraRot.z);
        call<NATIVE_GET_CAM_FOV>(gameplay,&s.cameraFov);
        if(!validPos(s.cameraPos)||!finite(s.cameraRot.x)||!finite(s.cameraRot.y)||!finite(s.cameraRot.z)||!finite(s.cameraFov))
            return "Gameplay camera returned invalid coordinates.";
        try {
            CameraCommands scope;
            call<NATIVE_CREATE_CAM>(u32{14},&cameraHandle_);
            if(!cameraHandle_||!yes<NATIVE_DOES_CAM_EXIST>(cameraHandle_)) throw std::runtime_error("Camera creation failed");
            call<NATIVE_SET_CAM_POS>(cameraHandle_,s.cameraPos.x,s.cameraPos.y,s.cameraPos.z);
            call<NATIVE_SET_CAM_ROT>(cameraHandle_,s.cameraRot.x,s.cameraRot.y,s.cameraRot.z);
            call<NATIVE_SET_CAM_FOV>(cameraHandle_,s.cameraFov);
            call<NATIVE_SET_CAM_ACTIVE>(cameraHandle_,true);
            call<NATIVE_SET_CAM_PROPAGATE>(cameraHandle_,true);
            call<NATIVE_ACTIVATE_SCRIPTED_CAMS>(true,true);
            s.camera=true;
        } catch(...) {stopCamera(s);throw;}
        return "Free camera enabled. Close menu to move.";
    }
    case Action::CameraReset:stopCamera(s);return "Gameplay camera restored.";
    case Action::CameraFov:
        if(!s.camera||!cameraHandle_) return "Enable free camera first.";
        if(!finite(c.number)||c.number<1.f||c.number>=180.f) return "FOV must be between 1 and 179 degrees.";
        {CameraCommands scope;call<NATIVE_SET_CAM_FOV>(cameraHandle_,c.number);}
        s.cameraFov=c.number;return "Camera FOV applied.";
    case Action::AutoHeal:s.autoHeal=c.enabled;autoHealFloor_=c.value?c.value:200;return state("Automatic health refill",c.enabled);
    case Action::NoReload:s.noReload=c.enabled;return state("Automatic clip refill",c.enabled);
    case Action::NoDrown:call<NATIVE_SET_CHAR_DROWNS_IN_WATER>(p.ped,!c.enabled);s.noDrown=c.enabled;return state("No drowning",c.enabled);
    case Action::NoCritical:call<NATIVE_SET_CHAR_SUFFERS_CRITICAL_HITS>(p.ped,!c.enabled);s.noCritical=c.enabled;return state("Critical-hit protection",c.enabled);
    case Action::NoDrag:call<NATIVE_SET_CHAR_CANT_BE_DRAGGED_OUT>(p.ped,c.enabled);s.noDrag=c.enabled;return state("No vehicle drag-out",c.enabled);
    case Action::NoTarget:call<NATIVE_SET_CHAR_NEVER_TARGETTED>(p.ped,c.enabled);s.noTarget=c.enabled;return state("Never targeted",c.enabled);
    case Action::MoveSpeed:call<NATIVE_SET_CHAR_MOVE_ANIM_SPEED_MULTIPLIER>(p.ped,positive(c.number));s.moveSpeed=c.number;return "Movement animation speed applied.";
    case Action::PlayerHeading:
        if(!finite(c.number)) return "Invalid heading.";
        if(p.car) call<NATIVE_SET_CAR_HEADING>(car(),c.number);else call<NATIVE_SET_CHAR_HEADING>(p.ped,c.number);return "Heading applied.";
    case Action::PlayerDash: {
        onFoot();if(!finite(c.number)) return "Invalid dash velocity.";
        float heading{};call<NATIVE_GET_CHAR_HEADING>(p.ped,&heading);
        call<NATIVE_SET_CHAR_VELOCITY>(p.ped,-std::sin(heading*rad)*c.number,std::cos(heading*rad)*c.number,0.f);
        return "Forward dash requested.";
    }
    case Action::PlayerFireClear:call<NATIVE_EXTINGUISH_CHAR_FIRE>(p.ped);return "Character fire extinguished.";
    case Action::PlayerRagdoll:onFoot();(void)call<NATIVE_SWITCH_PED_TO_RAGDOLL,u32>(p.ped,u32{1000},c.value,false,false,false,false);return "Ragdoll requested.";
    case Action::PlayerClearTasks:cancelAnimation(s,true);call<NATIVE_CLEAR_CHAR_TASKS_IMMEDIATELY>(p.ped);return "Player tasks cleared.";
    case Action::PlayerDriveby:call<NATIVE_SET_PLAYER_CAN_DO_DRIVE_BY>(p.player,c.enabled);return "Drive-by setting applied.";
    case Action::WeaponUnequip:call<NATIVE_SET_CURRENT_CHAR_WEAPON>(p.ped,u32{0},true);return "Weapon holstered.";
    case Action::WeaponDrop:call<NATIVE_FORCE_CHAR_TO_DROP_WEAPON>(p.ped);return "Equipped weapon drop requested.";
    case Action::WeaponClip:{
        u32 w{};(void)call<NATIVE_GET_CURRENT_CHAR_WEAPON,u32>(p.ped,&w);
        if(!rangedWeapon(w,call<NATIVE_GET_CURRENT_EPISODE,u32>()))return "Equip a ranged weapon first.";
        (void)call<NATIVE_SET_AMMO_IN_CLIP,u32>(p.ped,w,c.value);return "Clip ammo change requested.";
    }
    case Action::InventoryRead:readInventory(p.ped,s);return "Inventory read.";
    case Action::AnimStart:{
        onFoot();
        if(!validToken(c.text)||!validToken(c.detail)||!finite(c.number)||c.number<=0.f) return "Enter animation dictionary, clip and positive blend speed.";
        cancelAnimation(s,true);
        call<NATIVE_REQUEST_ANIMS>(c.text.c_str());
        animJob_=AnimJob{p.ped,c.text,c.detail,c.number,c.extra,c.enabled?-1:static_cast<int>(std::min(c.value,static_cast<unsigned>(std::numeric_limits<int>::max()))),now+std::chrono::seconds(10)};
        s.animPending=true;s.animDictionary=c.text;s.animName=c.detail;return "Loading animation dictionary...";
    }
    case Action::AnimStop:cancelAnimation(s,true);return "Animation stopped.";
    case Action::AnimHandsUp:onFoot();cancelAnimation(s,true);call<NATIVE_TASK_HANDS_UP>(p.ped,c.value);return "Hands-up animation task assigned.";
    case Action::AnimStand:onFoot();cancelAnimation(s,true);call<NATIVE_TASK_STAND_STILL>(p.ped,static_cast<int>(c.value));return "Stand-still task assigned.";
    case Action::VehicleRead:s.currentVehicle=inspectVehicle(car(),"Current");s.inspectedCar=p.car;return "Vehicle properties read.";
    case Action::VehicleBody:call<NATIVE_SET_CAR_HEALTH>(car(),c.value);return "Body health applied.";
    case Action::VehicleEngineHealth:if(!finite(c.number))return "Invalid engine health.";call<NATIVE_SET_ENGINE_HEALTH>(car(),c.number);return "Engine health applied.";
    case Action::VehicleTank:if(!finite(c.number))return "Invalid tank health.";call<NATIVE_SET_PETROL_TANK_HEALTH>(car(),c.number);return "Fuel tank health applied.";
    case Action::VehicleDoor:
        if(c.value>5)return "Door index must be 0–5.";
        if(c.enabled)call<NATIVE_OPEN_CAR_DOOR>(car(),c.value);else call<NATIVE_SHUT_CAR_DOOR>(car(),c.value);
        return "Vehicle door action requested.";
    case Action::VehicleTyre:
        if(c.value>7)return "Tyre index outside supported range.";
        if(c.enabled)call<NATIVE_FIX_CAR_TYRE>(car(),c.value);else call<NATIVE_BURST_CAR_TYRE>(car(),c.value);
        return "Tyre action requested.";
    case Action::VehicleHorn:call<NATIVE_SOUND_CAR_HORN>(car(),c.value);return "Horn requested.";
    case Action::VehicleAlpha:call<NATIVE_SET_VEHICLE_ALPHA>(car(),std::min(c.value,255u));return "Vehicle opacity requested.";
    case Action::VehicleSiren:call<NATIVE_SWITCH_CAR_SIREN>(car(),c.enabled);return "Siren requested.";
    case Action::VehicleLights:call<NATIVE_SET_CAR_LIGHTS_ON>(car(),c.enabled);return "Lights requested.";
    case Action::VehicleHeavy:call<NATIVE_SET_CAR_HEAVY>(car(),c.enabled);return "Heavy vehicle setting applied.";
    case Action::VehicleFireClear:call<NATIVE_EXTINGUISH_CAR_FIRE>(car());return "Vehicle fire extinguished.";
    case Action::VehicleHeliBlades:
        if(!yes<NATIVE_IS_CHAR_IN_ANY_HELI>(p.ped))return "Drive a helicopter first.";
        call<NATIVE_SET_HELI_BLADES_FULL_SPEED>(car());return "Helicopter blades requested at full speed.";
    case Action::VehicleBoost:
        if(!finite(c.number))return "Invalid boost.";
        call<NATIVE_SET_CAR_FORWARD_SPEED>(car(),p.carSpeed+c.number/3.6f);return "Vehicle boost applied.";
    case Action::VehicleBrake:call<NATIVE_SET_CAR_FORWARD_SPEED>(car(),0.f);return "Vehicle stopped.";
    case Action::VehicleCruise:
        if(c.enabled){if(!finite(c.number)||c.number<0)return "Invalid cruise speed.";if(s.noclip||s.vehicleFrozen)return "Disable noclip or freeze first.";cruiseVehicle_=identity(car(),true);s.cruiseSpeed=c.number;}
        else cruiseVehicle_.reset();
        s.cruise=c.enabled;return state("Cruise hold",c.enabled);
    case Action::VehicleFreeze:
        if(c.enabled){if(s.noclip||s.cruise)return "Disable noclip or cruise first.";if(frozenVehicle_)return "Already frozen.";frozenVehicle_=identity(car(),true);call<NATIVE_FREEZE_CAR_POSITION>(p.car,true);}
        else {if(frozenVehicle_&&identityValid(*frozenVehicle_))call<NATIVE_FREEZE_CAR_POSITION>(frozenVehicle_->handle,false);frozenVehicle_.reset();}
        s.vehicleFrozen=c.enabled;return state("Vehicle freeze",c.enabled);
    case Action::VehicleNearest: {
        onFoot();
        Handle h=call<NATIVE_GET_CLOSEST_CAR,u32>(p.pos.x,p.pos.y,p.pos.z,positive(c.number),false,u32{70});
        if(!validCar(h))return "No nearby vehicle found.";
        Handle driver{};call<NATIVE_GET_DRIVER_OF_CAR>(h,&driver);
        if(driver)return "Nearest car has a driver.";
        call<NATIVE_WARP_CHAR_INTO_CAR>(p.ped,h);return "Entered nearby empty driver's seat.";
    }
    case Action::VehicleEnterTracked:{
        onFoot();auto& e=entity();if(e.kind!=ModelKind::Vehicle)return "Select a tracked vehicle.";
        Handle driver{};call<NATIVE_GET_DRIVER_OF_CAR>(e.handle,&driver);
        if(driver)return "Driver's seat occupied.";
        call<NATIVE_WARP_CHAR_INTO_CAR>(p.ped,e.handle);return "Entered tracked vehicle.";
    }
    case Action::WorldHud:call<NATIVE_DISPLAY_HUD>(!c.enabled);s.hudHidden=c.enabled;return state("Hide HUD",c.enabled);
    case Action::WorldRadar:call<NATIVE_DISPLAY_RADAR>(!c.enabled);s.radarHidden=c.enabled;return state("Hide radar",c.enabled);
    case Action::WorldClear:{
        const float radius=positive(c.number);
        if(c.value==0)call<NATIVE_CLEAR_AREA_OF_CARS>(p.pos.x,p.pos.y,p.pos.z,radius);
        else if(c.value==1)call<NATIVE_CLEAR_AREA_OF_CHARS>(p.pos.x,p.pos.y,p.pos.z,radius);
        else if(c.value==2)call<NATIVE_CLEAR_AREA_OF_OBJECTS>(p.pos.x,p.pos.y,p.pos.z,radius);
        else if(c.value==3)call<NATIVE_CLEAR_AREA>(p.pos.x,p.pos.y,p.pos.z,radius,true);
        else return "Invalid cleanup category.";
        return "Area cleanup requested.";
    }
    case Action::WorldFireClear:call<NATIVE_EXTINGUISH_FIRE_AT_POINT>(p.pos.x,p.pos.y,p.pos.z,positive(c.number));return "Area fires extinguished.";
    case Action::WorldMaxWanted:if(c.value>6)return "Maximum wanted level is 6.";call<NATIVE_SET_MAX_WANTED_LEVEL>(c.value);maxWantedChanged_=true;return "Maximum wanted level applied.";
    case Action::WorldTimecycle:if(!validToken(c.text))return "Enter a timecycle modifier name.";call<NATIVE_SET_TIMECYCLE_MODIFIER>(c.text.c_str());s.timecycle=true;return "Timecycle modifier requested.";
    case Action::WorldTimecycleClear:call<NATIVE_CLEAR_TIMECYCLE_MODIFIER>();s.timecycle=false;return "Timecycle modifier cleared.";
    case Action::WorldMarkerAdd:{
        if(!validPresetName(c.text)||!validPos(c.position))return "Invalid marker name/position.";
        Handle blip{};call<NATIVE_ADD_BLIP_FOR_COORD>(c.position.x,c.position.y,c.position.z,&blip);
        if(!blip||!yes<NATIVE_DOES_BLIP_EXIST>(blip))return "Map marker creation failed.";
        s.markers.push_back({++studioSerial_,blip,c.text});call<NATIVE_CHANGE_BLIP_NAME_FROM_ASCII>(blip,c.text.c_str());
        return "Map marker created.";
    }
    case Action::WorldMarkerRemove:case Action::WorldMarkerClear:{
        for(auto i=s.markers.begin();i!=s.markers.end();) {
            if(c.action==Action::WorldMarkerClear||i->serial==c.value) {if(yes<NATIVE_DOES_BLIP_EXIST>(i->blip))call<NATIVE_REMOVE_BLIP>(i->blip);i=s.markers.erase(i);}else ++i;
        }
        return "Trainer markers removed.";
    }
    case Action::RandomPed:{
        Vec3 v{};Handle h{};unsigned model{};
        call<NATIVE_GET_OFFSET_FROM_CHAR_IN_WORLD_COORDS>(p.ped,0.f,3.f,0.f,&v.x,&v.y,&v.z);
        if(c.value==1)call<NATIVE_CREATE_RANDOM_MALE_CHAR>(v.x,v.y,v.z,&h);
        else if(c.value==2)call<NATIVE_CREATE_RANDOM_FEMALE_CHAR>(v.x,v.y,v.z,&h);
        else call<NATIVE_CREATE_RANDOM_CHAR>(v.x,v.y,v.z,&h);
        if(!h||!yes<NATIVE_DOES_CHAR_EXIST>(h))return "Random pedestrian creation failed.";
        call<NATIVE_GET_CHAR_MODEL>(h,&model);a.entities.push_back({++serial_,model,h,ModelKind::Ped});
        if(c.enabled)call<NATIVE_TASK_WANDER_STANDARD>(h);
        return "Random pedestrian spawned and tracked.";
    }
    case Action::EntityClone:{
        const auto e=entity();
        return advancedCommand({Action::SpawnModel,false,e.model,static_cast<unsigned>(e.kind)},p,a,now);
    }
    case Action::EntityMassDelete:case Action::EntityMassRelease:{
        // Copy serials: original single-entity handlers own validation and erasure.
        std::vector<unsigned> ids;for(const auto& e:a.entities)if(c.extra==3||c.extra==static_cast<unsigned>(e.kind))ids.push_back(e.serial);
        unsigned before=static_cast<unsigned>(a.entities.size());
        for(auto id:ids)advancedCommand({c.action==Action::EntityMassDelete?Action::DeleteEntity:Action::ReleaseEntity,false,id},p,a,now);
        return std::to_string(before-a.entities.size())+" tracked entities removed from ownership list.";
    }
    case Action::EntityBlip:{
        auto& e=entity();
        if(!c.enabled){removeEntityBlip(e);return "Entity marker removed.";}
        if(e.blip&&yes<NATIVE_DOES_BLIP_EXIST>(e.blip))return "Entity marker already exists.";
        if(e.kind==ModelKind::Vehicle)call<NATIVE_ADD_BLIP_FOR_CAR>(e.handle,&e.blip);
        else if(e.kind==ModelKind::Ped)call<NATIVE_ADD_BLIP_FOR_CHAR>(e.handle,&e.blip);
        else call<NATIVE_ADD_BLIP_FOR_OBJECT>(e.handle,&e.blip);
        return "Entity marker requested.";
    }
    case Action::EntityHealth:call<NATIVE_SET_CHAR_HEALTH>(ped(),c.extra);return "Ped health set.";
    case Action::EntityArmour:call<NATIVE_ADD_ARMOUR_TO_CHAR>(ped(),c.extra);return "Ped armour added.";
    case Action::EntityAccuracy:call<NATIVE_SET_CHAR_ACCURACY>(ped(),std::min(c.extra,100u));return "Ped accuracy applied.";
    case Action::EntityWeapon:
        if(!knownWeapon(c.extra,call<NATIVE_GET_CURRENT_EPISODE,u32>()))return "Weapon unavailable in this episode.";
        call<NATIVE_GIVE_WEAPON_TO_CHAR>(ped(),c.extra,c.third,true);return "Ped weapon granted.";
    case Action::EntityDisarm:call<NATIVE_REMOVE_ALL_CHAR_WEAPONS>(ped());return "Ped disarmed.";
    case Action::EntityStand:call<NATIVE_TASK_STAND_STILL>(ped(),static_cast<int>(c.extra));return "Ped stand-still task assigned.";
    case Action::EntityHandsUp:call<NATIVE_TASK_HANDS_UP>(ped(),c.extra);return "Ped hands-up task assigned.";
    case Action::EntityFollow:{
        auto h=ped();Handle group{};call<NATIVE_GET_PLAYER_GROUP>(p.player,&group);
        call<NATIVE_SET_GROUP_MEMBER>(group,h);call<NATIVE_SET_CHAR_NEVER_LEAVES_GROUP>(h,c.enabled);return "Ped added to player group.";
    }
    case Action::EntityGuardPosition:call<NATIVE_TASK_GUARD_CURRENT_POSITION>(ped(),15.f,10.f,u32{1});return "Ped guarding current position.";
    case Action::EntityEnterCar:{
        auto h=ped();auto v=car();u32 max{};call<NATIVE_GET_MAXIMUM_NUMBER_OF_PASSENGERS>(v,&max);
        if(c.extra>=max||!yes<NATIVE_IS_CAR_PASSENGER_SEAT_FREE>(v,c.extra))return "That passenger seat is unavailable.";
        call<NATIVE_TASK_ENTER_CAR_AS_PASSENGER>(h,v,u32{10000},c.extra);return "Ped asked to enter passenger seat.";
    }
    case Action::EntityExitCar:{
        auto h=ped();if(!yes<NATIVE_IS_CHAR_IN_ANY_CAR>(h))return "Ped is not in a vehicle.";
        Handle v{};call<NATIVE_GET_CAR_CHAR_IS_USING>(h,&v);if(!validCar(v))return "Vehicle unavailable.";
        call<NATIVE_TASK_LEAVE_CAR>(h,v);return "Ped asked to exit vehicle.";
    }
    case Action::EntityBlockEvents:call<NATIVE_SET_BLOCKING_OF_NON_TEMPORARY_EVENTS>(ped(),c.enabled);return "Ped ambient event handling changed.";
    case Action::EntityClearTasks:call<NATIVE_CLEAR_CHAR_TASKS_IMMEDIATELY>(ped());return "Ped tasks cleared.";
    case Action::EntityNoLeaveGroup:call<NATIVE_SET_CHAR_NEVER_LEAVES_GROUP>(ped(),c.enabled);return "Companion group persistence changed.";
    case Action::NeonApply:{
        const auto h=car();auto i=identity(h,true);
        if(yes<NATIVE_IS_THIS_MODEL_A_TRAIN>(i.model))return "Use a road vehicle for custom neons.";
        if(!validNeon(c.neon))return "Invalid neon settings: enable at least one side and check placement.";
        auto n=std::find_if(s.neons.begin(),s.neons.end(),[&](auto& n){return n.handle==h;});
        NeonRecord record{h,i.model,c.neon,false};
        if(n==s.neons.end())s.neons.push_back(record);else *n=record;
        return "Custom underglow applied to current vehicle.";
    }
    case Action::NeonRemove:{
        const auto h=car();std::erase_if(s.neons,[&](auto& n){return n.handle==h;});
        return "Current vehicle underglow removed.";
    }
    case Action::NeonClear:s.neons.clear();return "All custom underglow removed.";
    case Action::TrainDriverEnter:return enterTrainDriver(c,p,s,train());
    case Action::TrainDriverExit:{
        if(!trainDriver_)return "Manual train driving not active.";
        stopTrainDriver(true);
        for(auto& t:s.trains)if(t.serial==stoppedDriverSerial_)t.motion.stopNow();
        stoppedDriverSerial_=0;s.trainDriverSerial=0;s.trainDriverCommand=0;
        s.trainDriverReverse=s.trainDriverChase=false;
        if(!controls_.menuCapture)releaseMenuControl();
        return "Left scripted cab; stop hold and return to boarding position requested.";
    }
    case Action::TrainDriverCamera:
        if(!trainDriver_)return "Manual train driving not active.";
        trainDriver_->motion.chase=!trainDriver_->motion.chase;
        s.trainDriverChase=trainDriver_->motion.chase;return "Train camera switched.";
    case Action::TrainSpawn:
        if(trainJob_||job_||!validPos(c.position))return "Train job already pending or invalid track coordinates.";
        if(!yes<NATIVE_IS_MODEL_IN_CDIMAGE>(MODEL_SUBWAY_LO))return "Subway model unavailable.";
        call<NATIVE_REQUEST_MODEL>(MODEL_SUBWAY_LO);
        trainJob_=TrainJob{p.ped,c.position,c.enabled,now+std::chrono::seconds(10)};
        s.trainPending=true;return "Streaming subway model...";
    case Action::TrainCancel:cancelTrain(s);return "Train request cancelled.";
    case Action::TrainSpeed:case Action::TrainAdjust:case Action::TrainBrake:case Action::TrainResume:{
        auto& t=train();
        const auto rates=c.trainRates;
        if(!TrainMotion::validRates(rates.acceleration,rates.braking))return "Train acceleration and braking rates must be finite and positive.";
        t.measured=trainTelemetry(t.handle);
        auto next=t.motion;
        bool accepted{};
        if(c.action==Action::TrainAdjust) accepted=next.adjust(c.number,rates.acceleration,rates.braking,t.measured);
        else {
            const float desired=c.action==Action::TrainBrake?0.f:c.action==Action::TrainResume?next.resume:c.number;
            accepted=next.request(desired,rates.acceleration,rates.braking,t.measured);
        }
        if(!accepted)return "Invalid train target or speed adjustment.";
        t.motion=next;
        return "Train #"+std::to_string(t.serial)+" ramp target "+std::to_string(t.motion.target)+" m/s.";
    }
    case Action::TrainStop:{
        auto& t=train();
        try {
            writeTrain(t.handle,{0.f,0.f});
            t.motion.stopNow();
        } catch(...) {t.motion.fail();throw;}
        return "Immediate stop requested; zero-speed hold active.";
    }
    case Action::TrainNative:{
        auto& t=train(); t.motion.relinquish();
        return "Continuous train speed control released; last native cruise setting retained.";
    }
    case Action::TrainStationStops:{
        auto& t=train();
        call<NATIVE_SET_TRAIN_STOPS_FOR_STATIONS>(t.handle,c.enabled);
        t.stationStops=c.enabled;t.stationStopsKnown=true;
        return c.enabled?"Native station stops requested. Available once the speed ramp settles.":"Native station stops disabled.";
    }
    case Action::TrainDelete:case Action::TrainRelease:{
        auto t=train();
        if(c.action==Action::TrainDelete) {
            if(yes<NATIVE_IS_CHAR_IN_ANY_TRAIN>(p.ped))return "Leave train before deleting.";
            Handle h=t.handle;call<NATIVE_DELETE_MISSION_TRAIN>(&h);
        } else call<NATIVE_MARK_MISSION_TRAIN_AS_NO_LONGER_NEEDED>(t.handle);
        std::erase_if(s.trains,[&](const auto& record){return record.serial==t.serial;});
        return "Train removed from trainer ownership.";
    }
    case Action::PresetReload:{
        std::string error;if(!readPresets(presetReadFile(),s.presets,error)){s.presetsLoaded=false;return error;}
        s.presetsLoaded=true;return "Preset library loaded.";
    }
    case Action::VehiclePresetSave:{
        checkName(c.text);auto preset=inspectVehicle(car(),c.text);
        changePresets(s,[&](PresetStore& store){upsert(store.vehicles,preset);});return "Vehicle preset saved.";
    }
    case Action::VehiclePresetApply:case Action::VehiclePresetSpawn:{
        auto i=named(s.presets.vehicles,c.text);if(i==s.presets.vehicles.end())return "Vehicle preset unavailable.";
        if(c.action==Action::VehiclePresetApply) {applyVehiclePreset(car(),*i);return "Vehicle preset applied.";}
        auto msg=advancedCommand({Action::SpawnModel,c.enabled,i->model,static_cast<unsigned>(ModelKind::Vehicle)},p,a,now);
        if(job_&&job_->kind==ModelKind::Vehicle&&job_->model==i->model)job_->preset=*i;
        return msg;
    }
    case Action::OutfitPresetSave:{
        checkName(c.text);OutfitPreset preset;preset.name=c.text;call<NATIVE_GET_CHAR_MODEL>(p.ped,&preset.model);
        for(unsigned i=0;i<preset.parts.size();++i) {
            auto& v=preset.parts[i];v.drawable=call<NATIVE_GET_CHAR_DRAWABLE_VARIATION,u32>(p.ped,i);
            if(v.drawable>=call<NATIVE_GET_NUMBER_OF_CHAR_DRAWABLE_VARIATIONS,u32>(p.ped,i))continue;
            v.texture=call<NATIVE_GET_CHAR_TEXTURE_VARIATION,u32>(p.ped,i);v.valid=v.texture<call<NATIVE_GET_NUMBER_OF_CHAR_TEXTURE_VARIATIONS,u32>(p.ped,i,v.drawable);
        }
        changePresets(s,[&](PresetStore& store){upsert(store.outfits,preset);});return "Outfit saved.";
    }
    case Action::OutfitPresetApply:case Action::OutfitPresetModel:{
        auto i=named(s.presets.outfits,c.text);if(i==s.presets.outfits.end())return "Outfit preset unavailable.";
        unsigned model{};call<NATIVE_GET_CHAR_MODEL>(p.ped,&model);
        if(c.action==Action::OutfitPresetModel) {
            if(model==i->model)return "Already using outfit's character model.";
            return advancedCommand({Action::SpawnModel,false,i->model,static_cast<unsigned>(ModelKind::Skin)},p,a,now);
        }
        if(model!=i->model)return "Change to the saved character model first.";
        unsigned applied{};
        for(unsigned n=0;n<i->parts.size();++n) {
            const auto v=i->parts[n];
            if(v.valid&&v.drawable<call<NATIVE_GET_NUMBER_OF_CHAR_DRAWABLE_VARIATIONS,u32>(p.ped,n)&&
                v.texture<call<NATIVE_GET_NUMBER_OF_CHAR_TEXTURE_VARIATIONS,u32>(p.ped,n,v.drawable)) {
                call<NATIVE_SET_CHAR_COMPONENT_VARIATION>(p.ped,n,v.drawable,v.texture);++applied;
            }
        }
        return std::to_string(applied)+" saved clothing components applied.";
    }
    case Action::LoadoutPresetSave:{
        checkName(c.text);readInventory(p.ped,s);LoadoutPreset preset{c.text,call<NATIVE_GET_CURRENT_EPISODE,u32>(),s.currentWeapon,s.inventory};
        if(preset.equipped&&!knownWeapon(preset.equipped,preset.episode))preset.equipped=0;
        changePresets(s,[&](PresetStore& store){upsert(store.loadouts,preset);});return "Weapon loadout saved.";
    }
    case Action::LoadoutPresetApply:{
        auto i=named(s.presets.loadouts,c.text);if(i==s.presets.loadouts.end())return "Loadout preset unavailable.";
        const auto ep=call<NATIVE_GET_CURRENT_EPISODE,u32>();
        if(ep!=i->episode)return "Loadout belongs to another episode.";
        for(auto w:i->weapons)if(!knownWeapon(w.id,ep))return "Loadout contains an unsupported weapon.";
        if(c.enabled)call<NATIVE_REMOVE_ALL_CHAR_WEAPONS>(p.ped);
        for(auto w:i->weapons)call<NATIVE_GIVE_WEAPON_TO_CHAR>(p.ped,w.id,w.ammo,false);
        if(!i->equipped||yes<NATIVE_HAS_CHAR_GOT_WEAPON>(p.ped,i->equipped))call<NATIVE_SET_CURRENT_CHAR_WEAPON>(p.ped,i->equipped,true);
        return "Stored weapon loadout applied.";
    }
    case Action::VehiclePresetDelete:case Action::OutfitPresetDelete:case Action::LoadoutPresetDelete:
        changePresets(s,[&](PresetStore& store){
            auto matches=[&](const auto& preset){return preset.name==c.text;};
            if(c.action==Action::VehiclePresetDelete)std::erase_if(store.vehicles,matches);
            if(c.action==Action::OutfitPresetDelete)std::erase_if(store.outfits,matches);
            if(c.action==Action::LoadoutPresetDelete)std::erase_if(store.loadouts,matches);
        });return "Preset removed.";
    default:return "Unsupported studio action.";
    }
}
std::optional<std::string> IvGame::studioTick(const PlayerState& p,AdvancedView& a,Clock::time_point now) {
    auto& s=a.studio;
    const float elapsed=lastMotion_==Clock::time_point{}?.016f:std::chrono::duration<float>(now-lastMotion_).count();
    const float dt=std::clamp(elapsed,0.f,.05f);
    lastMotion_=now;
    const bool wasDriving=s.trainDriverSerial!=0;
    const auto trainMessage=updateTrains(s,elapsed);
    const auto neonMessage=updateNeons(p,s,now);
    const auto driverMessage=updateTrainDriver(p,s,elapsed);
    if(driverMessage)return driverMessage;
    if(wasDriving||trainDriver_)return neonMessage?neonMessage:trainMessage;
    if(neonMessage)return neonMessage;
    if(!presetsAttempted_) {
        presetsAttempted_=true;
        std::string error;
        s.presetsLoaded=readPresets(presetReadFile(),s.presets,error);
        if(!s.presetsLoaded)return error;
    }
    if(studioPed_!=p.ped) {
        const bool hadPed=studioPed_!=0;
        studioPed_=p.ped;
        if(hadPed) {
            stopNoclip(s);stopCamera(s);cancelAnimation(s,false);cancelTrain(s);
            if(s.noDrown)call<NATIVE_SET_CHAR_DROWNS_IN_WATER>(p.ped,false);
            if(s.noCritical)call<NATIVE_SET_CHAR_SUFFERS_CRITICAL_HITS>(p.ped,false);
            if(s.noDrag)call<NATIVE_SET_CHAR_CANT_BE_DRAGGED_OUT>(p.ped,true);
            if(s.noTarget)call<NATIVE_SET_CHAR_NEVER_TARGETTED>(p.ped,true);
            if(s.moveSpeed!=1.f)call<NATIVE_SET_CHAR_MOVE_ANIM_SPEED_MULTIPLIER>(p.ped,s.moveSpeed);
        }
    }
    if(s.autoHeal&&p.health<autoHealFloor_)call<NATIVE_SET_CHAR_HEALTH>(p.ped,autoHealFloor_);
    if(s.noReload) {
        u32 w{};(void)call<NATIVE_GET_CURRENT_CHAR_WEAPON,u32>(p.ped,&w);
        if(rangedWeapon(w,call<NATIVE_GET_CURRENT_EPISODE,u32>())) {
            u32 clip{},max{};call<NATIVE_GET_MAX_AMMO_IN_CLIP>(p.ped,w,&max);
            if(max&&yes<NATIVE_GET_AMMO_IN_CLIP>(p.ped,w,&clip)&&clip<max)
                (void)call<NATIVE_SET_AMMO_IN_CLIP,u32>(p.ped,w,max);
        }
    }
    if(s.moveSpeed!=1.f)call<NATIVE_SET_CHAR_MOVE_ANIM_SPEED_MULTIPLIER>(p.ped,s.moveSpeed);
    if(frozenVehicle_&&p.car!=frozenVehicle_->handle) {
        if(identityValid(*frozenVehicle_))safe<NATIVE_FREEZE_CAR_POSITION>(frozenVehicle_->handle,false);
        frozenVehicle_.reset();s.vehicleFrozen=false;
    }
    if(cruiseVehicle_) {
        if(p.car!=cruiseVehicle_->handle||!identityValid(*cruiseVehicle_)) {cruiseVehicle_.reset();s.cruise=false;}
        else if(!controls_.menuCapture)call<NATIVE_SET_CAR_FORWARD_SPEED>(p.car,s.cruiseSpeed/3.6f);
    }
    if(noclipEntity_) {
        auto i=*noclipEntity_;
        if(!identityValid(i)||(i.vehicle?p.car!=i.handle:p.ped!=i.handle||p.car!=0)) {
            stopNoclip(s);return "Noclip cancelled because the controlled entity changed.";
        }
        if(!controls_.menuCapture) {
            Vec3 pos{};
            float heading{};
            if(i.vehicle) {call<NATIVE_GET_CAR_COORDINATES>(i.handle,&pos.x,&pos.y,&pos.z);call<NATIVE_GET_CAR_HEADING>(i.handle,&heading);}
            else {call<NATIVE_GET_CHAR_COORDINATES>(i.handle,&pos.x,&pos.y,&pos.z);call<NATIVE_GET_CHAR_HEADING>(i.handle,&heading);}
            heading+=controls_.yaw*90.f*dt;
            const auto next=step(pos,heading,0.f,controls_,s.noclipSpeed*dt*(controls_.fast?4.f:1.f));
            if(validPos(next)) {
                const bool moved=controls_.forward!=0||controls_.strafe!=0||controls_.vertical!=0;
                if(moved) {
                    if(i.vehicle)call<NATIVE_SET_CAR_COORDINATES_NO_OFFSET>(i.handle,next.x,next.y,next.z);
                    else call<NATIVE_SET_CHAR_COORDINATES_NO_OFFSET>(i.handle,next.x,next.y,next.z);
                }
                if(controls_.yaw!=0) {
                    if(i.vehicle)call<NATIVE_SET_CAR_HEADING>(i.handle,heading);
                    else call<NATIVE_SET_CHAR_HEADING>(i.handle,heading);
                }
            }
        }
    }
    if(s.camera&&cameraHandle_) {
        if(!yes<NATIVE_DOES_CAM_EXIST>(cameraHandle_)) {stopCamera(s);return "Free camera no longer exists.";}
        if(!controls_.menuCapture) {
            s.cameraRot.z=std::remainder(s.cameraRot.z+controls_.yaw*90.f*dt,360.f);
            s.cameraRot.x=std::clamp(s.cameraRot.x+controls_.pitch*90.f*dt,-89.f,89.f);
            auto next=step(s.cameraPos,s.cameraRot.z,s.cameraRot.x,controls_,s.cameraSpeed*dt*(controls_.fast?4.f:1.f));
            if(validPos(next))s.cameraPos=next;
            if(controls_.forward||controls_.strafe||controls_.vertical||controls_.yaw||controls_.pitch) {
                CameraCommands scope;
                call<NATIVE_SET_CAM_POS>(cameraHandle_,s.cameraPos.x,s.cameraPos.y,s.cameraPos.z);
                call<NATIVE_SET_CAM_ROT>(cameraHandle_,s.cameraRot.x,s.cameraRot.y,s.cameraRot.z);
            }
        }
    }
    if(animJob_) {
        if(animJob_->ped!=p.ped||now>=animJob_->deadline||yes<NATIVE_IS_CHAR_IN_ANY_CAR>(p.ped)) {
            cancelAnimation(s,false);return "Animation request cancelled or timed out.";
        }
        bool loaded{};
        try {loaded=yes<NATIVE_HAVE_ANIMS_LOADED>(animJob_->dictionary.c_str());}
        catch(...) {cancelAnimation(s,false);throw;}
        if(loaded) {
            auto job=std::move(*animJob_);animJob_.reset();s.animPending=false;
            try {call<NATIVE_TASK_PLAY_ANIM_WITH_FLAGS>(p.ped,job.clip.c_str(),job.dictionary.c_str(),job.speed,job.duration,job.flags);}
            catch(...) {safe<NATIVE_REMOVE_ANIMS>(job.dictionary.c_str());throw;}
            activeAnim_=std::move(job);s.animActive=true;lastAnimCheck_=now+std::chrono::milliseconds(750);
            return "Animation task dispatched.";
        }
    }
    if(activeAnim_&&now>=lastAnimCheck_) {
        lastAnimCheck_=now+std::chrono::milliseconds(500);
        if(activeAnim_->ped!=p.ped||!yes<NATIVE_IS_CHAR_PLAYING_ANIM>(p.ped,activeAnim_->dictionary.c_str(),activeAnim_->clip.c_str())) {
            cancelAnimation(s,false);return "Animation completed or unavailable.";
        }
    }
    if(trainJob_) {
        if(trainJob_->ped!=p.ped||now>=trainJob_->deadline) {cancelTrain(s);return "Train model request cancelled or timed out.";}
        bool loaded{};
        try {loaded=yes<NATIVE_HAS_MODEL_LOADED>(MODEL_SUBWAY_LO);}
        catch(...) {cancelTrain(s);throw;}
        if(loaded) {
            auto job=*trainJob_;
            trainJob_.reset();s.trainPending=false;
            Handle h{};
            try {
                call<NATIVE_CREATE_MISSION_TRAIN>(u32{0},job.pos.x,job.pos.y,job.pos.z,job.direction,&h);
                if(!validCar(h)) {safe<NATIVE_MARK_MODEL_AS_NO_LONGER_NEEDED>(MODEL_SUBWAY_LO);return "Train creation failed. Choose a point on a subway track.";}
                unsigned model{};call<NATIVE_GET_CAR_MODEL>(h,&model);s.trains.push_back({++studioSerial_,h,model});
                auto& record=s.trains.back();
                // Newly created trains must not depart before the user selects them.
                try {writeTrain(h,{0.f,0.f});record.motion.stopNow();}
                catch(...) {record.motion.fail();throw;}
            } catch(...) {safe<NATIVE_MARK_MODEL_AS_NO_LONGER_NEEDED>(MODEL_SUBWAY_LO);throw;}
            safe<NATIVE_MARK_MODEL_AS_NO_LONGER_NEEDED>(MODEL_SUBWAY_LO);
            return "Subway train created and tracked; stop hold requested.";
        }
    }
    return trainMessage;
}
void IvGame::resetStudio(const PlayerState& p,AdvancedView& a) {
    auto& s=a.studio;
    stopTrainDriver(true);
    for(auto& t:s.trains) {
        if(t.serial==stoppedDriverSerial_)t.motion.stopNow();else t.motion.relinquish();
    }
    stoppedDriverSerial_=0;s.trainDriverSerial=0;s.trainDriverCommand=0;
    s.trainDriverReverse=s.trainDriverChase=false;s.neons.clear();
    if(!controls_.menuCapture)releaseMenuControl();
    stopNoclip(s);stopCamera(s);cancelAnimation(s,true);cancelTrain(s);
    if(frozenVehicle_&&identityValid(*frozenVehicle_))safe<NATIVE_FREEZE_CAR_POSITION>(frozenVehicle_->handle,false);
    frozenVehicle_.reset();cruiseVehicle_.reset();s.vehicleFrozen=s.cruise=false;
    if(s.noDrown)safe<NATIVE_SET_CHAR_DROWNS_IN_WATER>(p.ped,true);
    if(s.noCritical)safe<NATIVE_SET_CHAR_SUFFERS_CRITICAL_HITS>(p.ped,true);
    if(s.noDrag)safe<NATIVE_SET_CHAR_CANT_BE_DRAGGED_OUT>(p.ped,false);
    if(s.noTarget)safe<NATIVE_SET_CHAR_NEVER_TARGETTED>(p.ped,false);
    if(s.moveSpeed!=1.f)safe<NATIVE_SET_CHAR_MOVE_ANIM_SPEED_MULTIPLIER>(p.ped,1.f);
    if(s.hudHidden)safe<NATIVE_DISPLAY_HUD>(true);
    if(s.radarHidden)safe<NATIVE_DISPLAY_RADAR>(true);
    if(s.timecycle)safe<NATIVE_CLEAR_TIMECYCLE_MODIFIER>();
    if(maxWantedChanged_)safe<NATIVE_SET_MAX_WANTED_LEVEL>(u32{6});
    maxWantedChanged_=false;
    s.autoHeal=s.noReload=s.noDrown=s.noCritical=s.noDrag=s.noTarget=s.hudHidden=s.radarHidden=s.timecycle=false;s.moveSpeed=1.f;
}
void IvGame::resetStudioSession() {
    trainDriver_.reset();stoppedDriverSerial_=0;
    noclipEntity_.reset();frozenVehicle_.reset();cruiseVehicle_.reset();
    studioPed_=cameraHandle_=0;autoHealFloor_=200;studioSerial_=0;maxWantedChanged_=presetsAttempted_=false;
    lastMotion_={};lastAnimCheck_={};animJob_.reset();activeAnim_.reset();trainJob_.reset();
}
}

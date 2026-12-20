#include "game/iv_game.hpp"
#include "game/native.hpp"
#include "game/catalog.hpp"
#include "core/teleport.hpp"
#include <limits>
#include <NativeContext.h>
#include <Game.h>
#include <ScriptingNatives.h>
#include <ScriptingEnums.h>
#include <algorithm>
#include <cstring>
#include <stdexcept>
#include <type_traits>
#include <string>

namespace iv {
namespace {
using namespace Scripting;

using namespace iv::native;

constexpr std::array models{MODEL_BANSHEE, MODEL_COMET, MODEL_INFERNUS, MODEL_TURISMO,
    MODEL_SULTAN, MODEL_SULTANRS, MODEL_FUTO, MODEL_FELTZER, MODEL_SABREGT, MODEL_SENTINEL, MODEL_COGNOSCENTI};
struct Weapon { eWeapon id; unsigned ammo, minimum; };
constexpr std::array weapons{
    Weapon{WEAPON_BASEBALLBAT,1,0}, Weapon{WEAPON_KNIFE,1,0},
    Weapon{WEAPON_PISTOL,120,60}, Weapon{WEAPON_DEAGLE,120,60},
    Weapon{WEAPON_SHOTGUN,60,25}, Weapon{WEAPON_BARETTA,60,25},
    Weapon{WEAPON_MICRO_UZI,240,100}, Weapon{WEAPON_MP5,240,100},
    Weapon{WEAPON_AK47,240,100}, Weapon{WEAPON_M4,240,100},
    Weapon{WEAPON_SNIPERRIFLE,30,15}, Weapon{WEAPON_M40A1,30,15},
    Weapon{WEAPON_GRENADE,10,4}, Weapon{WEAPON_MOLOTOV,10,4}, Weapon{WEAPON_RLAUNCHER,8,3}
};
static_assert(models.size() == vehicleNames.size());
static_assert(weapons.size() == weaponNames.size());
static_assert(sizeof(Handle)==4);
}

PlayerState IvGame::sample() {
    PlayerState s{};
    // Explicitly target only single-player. Existing ScriptHook protections
    // remain untouched. Complete Edition has no built-in multiplayer mode.
    if (yes<NATIVE_IS_SCREEN_FADED_OUT>() || yes<NATIVE_IS_SCREEN_FADING_OUT>() ||
        yes<NATIVE_IS_SCREEN_FADING_IN>()) return s;
    const auto id = call<NATIVE_GET_PLAYER_ID,u32>();
    s.player = call<NATIVE_CONVERT_INT_TO_PLAYERINDEX,u32>(id);
    if (!yes<NATIVE_IS_PLAYER_PLAYING>(s.player)) return s;
    call<NATIVE_GET_PLAYER_CHAR>(s.player,&s.ped);
    if (!s.ped || !yes<NATIVE_DOES_CHAR_EXIST>(s.ped) || yes<NATIVE_IS_CHAR_DEAD>(s.ped)) {
        if(trainDriver_) {
            stopTrainDriver(false);
            // Do not force the game out of a death/respawn control lock.
            inputPlayer_.reset();inputPed_=0;
            if(cameraControlCaptured_) {
                cameraControlCaptured_=false;
                try {call<NATIVE_SET_GAME_CAMERA_CONTROLS_ACTIVE>(true);}catch(...) {}
            }
        }
        return s;
    }
    s.ready = true;
    const bool paused=yes<NATIVE_IS_PAUSE_MENU_ACTIVE>();
    const bool gameControl=yes<NATIVE_IS_PLAYER_CONTROL_ON>(s.player);
    // Track only the lock we acquired while an ordinary live character had control.
    // The menu may continue to dispatch commands under its own lock, not under a mission lock.
    if(trainDriver_&&(trainDriver_->ped!=s.ped||trainDriver_->player!=s.player))stopTrainDriver(false);
    const bool wantsInput=controls_.menuCapture||trainDriver_.has_value();
    if(inputPlayer_&&*inputPlayer_!=s.player) {inputPlayer_.reset();inputPed_=0;cameraControlCaptured_=false;}
    if(inputPlayer_) inputPed_=s.ped;
    if(inputPlayer_&&!wantsInput&&!paused) {
        releaseMenuControl();
    }
    s.controllable=!paused&&(gameControl||inputPlayer_.has_value());
    if(!paused&&!wantsInput&&!inputPlayer_) s.controllable=yes<NATIVE_IS_PLAYER_CONTROL_ON>(s.player);

    call<NATIVE_GET_CHAR_COORDINATES>(s.ped,&s.pos.x,&s.pos.y,&s.pos.z);
    call<NATIVE_GET_CHAR_HEALTH>(s.ped,&s.health);
    call<NATIVE_GET_CHAR_ARMOUR>(s.ped,&s.armour);
    call<NATIVE_STORE_WANTED_LEVEL>(s.player,&s.wanted);
    call<NATIVE_GET_TIME_OF_DAY>(&s.hour,&s.minute);
    if (!trainDriver_&&yes<NATIVE_IS_CHAR_SITTING_IN_ANY_CAR>(s.ped)) {
        Handle car{}, driver{};
        call<NATIVE_GET_CAR_CHAR_IS_USING>(s.ped,&car);
        if (validCar(car)) {
            call<NATIVE_GET_DRIVER_OF_CAR>(car,&driver);
            if (driver == s.ped) {
                s.car = car;
                call<NATIVE_GET_CAR_SPEED>(car,&s.carSpeed);
            } else {
                // Do not teleport a vehicle that the player does not drive.
                // During a passenger ride, block mutations altogether.
                s.controllable = false;
            }
        }
    }
    // Never acquire a lock when the game already withheld control, a passenger ride,
    // a paused game or a pending screen transition. Keep the GTA window foreground.
    if(s.controllable&&wantsInput&&(!inputPlayer_||gameControl)) {
        try {
            call<NATIVE_SET_PLAYER_CONTROL>(s.player,false);
            inputPlayer_=s.player;inputPed_=s.ped;
            if(!cameraControlCaptured_) {
                try {call<NATIVE_SET_GAME_CAMERA_CONTROLS_ACTIVE>(false);cameraControlCaptured_=true;} catch(...) {}
            }
        } catch(const std::exception&) { /* Window-message capture remains available. */ }
    }
    s.menuOwnsControl=inputPlayer_.has_value()&&controls_.menuCapture;
    return s;
}
void IvGame::releaseMenuControl() {
    stopTrainDriver(true);
    if(!inputPlayer_)return;
    call<NATIVE_SET_PLAYER_CONTROL>(*inputPlayer_,true);
    inputPlayer_.reset();inputPed_=0;
    if(cameraControlCaptured_) {
        cameraControlCaptured_=false;
        try {call<NATIVE_SET_GAME_CAMERA_CONTROLS_ACTIVE>(true);} catch(...) {}
    }
}
void IvGame::god(Handle player,bool on) { call<NATIVE_SET_PLAYER_INVINCIBLE>(player,on); }
void IvGame::clearWanted(Handle player) {
    call<NATIVE_CLEAR_WANTED_LEVEL>(player);
    call<NATIVE_APPLY_WANTED_LEVEL_CHANGE_NOW>(player);
}
void IvGame::restoreHealth(Handle ped) {
    // Ordinary GTA IV character maximum. No health beyond the normal range.
    call<NATIVE_SET_CHAR_HEALTH>(ped,u32{200});
}
void IvGame::fillArmour(Handle player,Handle ped) {
    u32 maxArmour{}, current{};
    call<NATIVE_GET_PLAYER_MAX_ARMOUR>(player,&maxArmour);
    call<NATIVE_GET_CHAR_ARMOUR>(ped,&current);
    if (maxArmour > current) call<NATIVE_ADD_ARMOUR_TO_CHAR>(ped,maxArmour-current);
}
bool IvGame::validCar(Handle car) { return car && yes<NATIVE_DOES_VEHICLE_EXIST>(car); }
void IvGame::carGod(Handle car,bool on) {
    if (!validCar(car)) return;
    call<NATIVE_SET_CAR_CAN_BE_DAMAGED>(car,!on);
    call<NATIVE_SET_CAR_PROOFS>(car,on,on,on,on,on);
}
void IvGame::repair(Handle car) {
    if (validCar(car)) call<NATIVE_FIX_CAR>(car);
}
bool IvGame::requestModel(unsigned i) {
    if (i >= models.size()) return false;
    if (!yes<NATIVE_IS_MODEL_IN_CDIMAGE>(models[i])) return false;
    call<NATIVE_REQUEST_MODEL>(models[i]); return true;
}
bool IvGame::modelLoaded(unsigned i) { return i < models.size() && yes<NATIVE_HAS_MODEL_LOADED>(models[i]); }
void IvGame::releaseModel(unsigned i) {
    if (i < models.size()) call<NATIVE_MARK_MODEL_AS_NO_LONGER_NEEDED>(models[i]);
}
bool IvGame::spawn(unsigned i,Handle ped) {
    if (i >= models.size()) return false;
    float x{},y{},z{},heading{};
    call<NATIVE_GET_OFFSET_FROM_CHAR_IN_WORLD_COORDS>(ped,0.f,6.f,0.f,&x,&y,&z);
    call<NATIVE_GET_CHAR_HEADING>(ped,&heading);
    Handle car{};
    call<NATIVE_CREATE_CAR>(models[i],x,y,z,&car,true);
    if (!validCar(car)) return false;
    call<NATIVE_SET_CAR_HEADING>(car,heading);
    (void)call<NATIVE_SET_CAR_ON_GROUND_PROPERLY,u32>(car);
    call<NATIVE_MARK_CAR_AS_NO_LONGER_NEEDED>(&car);
    return true;
}
bool IvGame::giveWeapon(Handle ped,unsigned i) {
    if (i >= weapons.size()) return false;
    const auto& w = weapons[i];
    call<NATIVE_GIVE_WEAPON_TO_CHAR>(ped,w.id,w.ammo,true);
    return true;
}
void IvGame::refillAmmo(Handle ped) {
    eWeapon current = WEAPON_UNARMED;
    (void)call<NATIVE_GET_CURRENT_CHAR_WEAPON,u32>(ped,&current);
    for (const auto& w : weapons) {
        if (w.id != current || !w.minimum) continue;
        u32 count{};
        call<NATIVE_GET_AMMO_IN_CHAR_WEAPON>(ped,w.id,&count);
        if (count < w.minimum) call<NATIVE_SET_CHAR_AMMO>(ped,w.id,w.ammo);
        return;
    }
    const auto id=static_cast<unsigned>(current);
    for(const auto& w:episodeWeapons) {
        if(w.id!=id || w.ammo<=1) continue;
        if(!availableWeapon(w,call<NATIVE_GET_CURRENT_EPISODE,u32>())) return;
        u32 count{};
        call<NATIVE_GET_AMMO_IN_CHAR_WEAPON>(ped,id,&count);
        if(count<w.ammo/2) call<NATIVE_SET_CHAR_AMMO>(ped,id,w.ammo);
        return;
    }
}
void IvGame::removeWeapons(Handle ped) { call<NATIVE_REMOVE_ALL_CHAR_WEAPONS>(ped); }
void IvGame::time(unsigned h,unsigned m) { call<NATIVE_SET_TIME_OF_DAY>(h,m); }
bool IvGame::weather(unsigned i) {
    if (i >= weatherNames.size()) return false;
    call<NATIVE_FORCE_WEATHER_NOW>(static_cast<eWeather>(i)); return true;
}
void IvGame::releaseWeather() { call<NATIVE_RELEASE_WEATHER>(); }
std::optional<Vec3> IvGame::waypoint() {
    const auto blip = call<NATIVE_GET_FIRST_BLIP_INFO_ID,u32>(BLIP_WAYPOINT);
    if (!blip || !yes<NATIVE_DOES_BLIP_EXIST>(blip)) return std::nullopt;
    Vec3 v{};
    call<NATIVE_GET_BLIP_COORDS>(blip,&v);
    return v;
}
void IvGame::requestCollision(Vec3 v) { call<NATIVE_REQUEST_COLLISION_AT_POSN>(v.x,v.y,v.z); }
void IvGame::loadScene(Vec3 v) {call<NATIVE_LOAD_SCENE>(v.x,v.y,v.z);}
std::optional<float> IvGame::ground(Vec3 v) {
    // The SDK uses ScriptAny/u32 for this native, and the original SampleCustomFiber
    // detects a written, nonzero Z instead of requiring a successful b8 return.
    // Probe several start heights in case high-altitude geometry isn't streamed.
    constexpr std::array probes{1000.f,500.f,300.f,150.f,80.f,45.f,20.f};
    for(float height:probes) {
        float z=std::numeric_limits<float>::quiet_NaN();
        const auto result=call<NATIVE_GET_GROUND_Z_FOR_3D_COORD,u32>(v.x,v.y,height,&z);
        if(teleportation::groundSampleValid(z,height,result))return z;
    }
    return std::nullopt;
}
std::optional<Vec3> IvGame::nearestRoad(Vec3 v) {
    Vec3 node{std::numeric_limits<float>::quiet_NaN(),std::numeric_limits<float>::quiet_NaN(),std::numeric_limits<float>::quiet_NaN()};
    if(!yes<NATIVE_GET_CLOSEST_CAR_NODE>(v.x,v.y,v.z,&node.x,&node.y,&node.z)) return std::nullopt;
    if(!teleportation::nearbyRoadValid(v,node))return std::nullopt;
    return node;
}
void IvGame::teleport(const PlayerState& p,Vec3 v) {
    if (p.car && validCar(p.car)) call<NATIVE_SET_CAR_COORDINATES>(p.car,v.x,v.y,v.z);
    else call<NATIVE_SET_CHAR_COORDINATES>(p.ped,v.x,v.y,v.z);
}
}

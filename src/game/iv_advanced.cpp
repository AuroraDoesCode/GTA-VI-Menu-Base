#include "game/iv_game.hpp"
#include "game/catalog.hpp"
#include "game/native.hpp"
#include <algorithm>
#include <cmath>
#include <limits>
#include <stdexcept>

namespace iv {
using namespace Scripting;
using namespace native;
namespace {
bool finite(float v) { return std::isfinite(v); }
std::string toggled(const char* label,bool on) { return std::string(label)+(on?" enabled.":" disabled."); }
}
void IvGame::cancelModel(AdvancedView& a) {
    const auto job=job_;
    job_.reset();
    a.modelPending=false;
    if(job) call<NATIVE_MARK_MODEL_AS_NO_LONGER_NEEDED>(job->model);
}
void IvGame::resetAdvancedSession() {
    job_.reset(); nextRefresh_={}; serial_=0; lastPed_=0; lastCar_=0;
    refreshUnavailable_=false;
    resetStudioSession(); inputPlayer_.reset(); inputPed_=0; cameraControlCaptured_=false; controls_={};
}
void IvGame::refreshOutfit(Handle ped,unsigned component,unsigned drawable,AdvancedView& a) {
    if(component>10) throw std::runtime_error("Unknown clothing component");
    a.outfitPed=ped;
    a.component=component;
    a.drawableCount=call<NATIVE_GET_NUMBER_OF_CHAR_DRAWABLE_VARIATIONS,u32>(ped,component);
    a.drawable=drawable==~0u?call<NATIVE_GET_CHAR_DRAWABLE_VARIATION,u32>(ped,component):drawable;
    a.textureCount=0;
    a.texture=0;
    if(a.drawable<a.drawableCount) {
        a.textureCount=call<NATIVE_GET_NUMBER_OF_CHAR_TEXTURE_VARIATIONS,u32>(ped,component,a.drawable);
        if(drawable==~0u) a.texture=call<NATIVE_GET_CHAR_TEXTURE_VARIATION,u32>(ped,component);
    }
}
bool IvGame::entityValid(const EntityRecord& e) {
    unsigned model{};
    switch(e.kind) {
    case ModelKind::Vehicle:
        if(!validCar(e.handle)) return false;
        call<NATIVE_GET_CAR_MODEL>(e.handle,&model); break;
    case ModelKind::Ped:
        if(!yes<NATIVE_DOES_CHAR_EXIST>(e.handle)) return false;
        call<NATIVE_GET_CHAR_MODEL>(e.handle,&model); break;
    case ModelKind::Object:
        if(!yes<NATIVE_DOES_OBJECT_EXIST>(e.handle)) return false;
        call<NATIVE_GET_OBJECT_MODEL>(e.handle,&model); break;
    default:return false;
    }
    return model==e.model;
}
void IvGame::refreshAdvanced(const PlayerState& p,AdvancedView& a) {
    a.episode=call<NATIVE_GET_CURRENT_EPISODE,u32>();
    call<NATIVE_STORE_SCORE>(p.player,&a.cash);
    call<NATIVE_GET_CHAR_MODEL>(p.ped,&a.playerModel);
    a.carModel=0;
    if(p.car) call<NATIVE_GET_CAR_MODEL>(p.car,&a.carModel);
    if(lastCar_!=p.car) {
        a.liveries=0;
        if(p.car) {
            i32 n{};
            call<NATIVE_GET_NUM_CAR_LIVERIES>(p.car,&n);
            if(n>0) a.liveries=static_cast<unsigned>(n);
        }
        lastCar_=p.car;
    }
    std::erase_if(a.entities,[this](EntityRecord& e){if(entityValid(e)) return false;removeEntityBlip(e);return true;});
}
void IvGame::grantEpisodeWeapon(Handle ped,unsigned index,unsigned episode) {
    if(index>=std::size(episodeWeapons) || !availableWeapon(episodeWeapons[index],episode))
        throw std::runtime_error("Weapon not available in the active episode");
    const auto& w=episodeWeapons[index];
    call<NATIVE_GIVE_WEAPON_TO_CHAR>(ped,w.id,w.ammo,true);
}
std::string IvGame::advancedCommand(const Command& c,const PlayerState& p,AdvancedView& a,Clock::time_point now) {
    auto car=[&](){ if(!validCar(p.car)) throw std::runtime_error("Drive a vehicle first"); return p.car; };
    switch(c.action) {
    case Action::Wanted:
        if(c.value>6) return "Wanted level must be 0-6.";
        call<NATIVE_ALTER_WANTED_LEVEL>(p.player,c.value);
        call<NATIVE_APPLY_WANTED_LEVEL_CHANGE_NOW>(p.player); return "Wanted level applied.";
    case Action::Cash: {
        // Signed game-native delta; no mod-imposed money cap.
        if(c.value>static_cast<unsigned>(std::numeric_limits<i32>::max())) return "Amount exceeds the native's signed integer range.";
        const auto amount=static_cast<i32>(c.value);
        call<NATIVE_ADD_SCORE>(p.player,c.enabled?-amount:amount);
        call<NATIVE_STORE_SCORE>(p.player,&a.cash); return "Cash change requested.";
    }
    case Action::Health: call<NATIVE_SET_CHAR_HEALTH>(p.ped,c.value); return "Health changed.";
    case Action::MaxHealth: call<NATIVE_SET_CHAR_MAX_HEALTH>(p.ped,c.value); return "Maximum health changed.";
    case Action::BikeSeatbelt: call<NATIVE_SET_CHAR_CAN_BE_KNOCKED_OFF_BIKE>(p.ped,!c.enabled); return "Bike ejection setting changed.";
    case Action::Windscreen: call<NATIVE_SET_CHAR_WILL_FLY_THROUGH_WINDSCREEN>(p.ped,!c.enabled); return "Windscreen ejection setting changed.";
    case Action::SetWeaponAmmo: {
        u32 id{};
        (void)call<NATIVE_GET_CURRENT_CHAR_WEAPON,u32>(p.ped,&id);
        if(!id) return "Equip a weapon first.";
        call<NATIVE_SET_CHAR_AMMO>(p.ped,id,c.value); return "Equipped weapon ammo set.";
    }
    case Action::Stamina: call<NATIVE_SET_PLAYER_NEVER_GETS_TIRED>(p.player,c.enabled); a.stamina=c.enabled; return toggled("Unlimited stamina",c.enabled);
    case Action::FastReload: call<NATIVE_SET_PLAYER_FAST_RELOAD>(p.player,c.enabled); a.fastReload=c.enabled; return toggled("Fast reload",c.enabled);
    case Action::Invisible: call<NATIVE_SET_CHAR_VISIBLE>(p.ped,!c.enabled); a.invisible=c.enabled; return toggled("Invisibility",c.enabled);
    case Action::PoliceIgnore: call<NATIVE_SET_POLICE_IGNORE_PLAYER>(p.player,c.enabled); a.policeIgnore=c.enabled; return toggled("Police ignore",c.enabled);
    case Action::EveryoneIgnore: call<NATIVE_SET_EVERYONE_IGNORE_PLAYER>(p.player,c.enabled); a.everyoneIgnore=c.enabled; return toggled("Everyone ignore",c.enabled);
    case Action::Launch: {
        if(yes<NATIVE_IS_CHAR_IN_ANY_CAR>(p.ped)) return "Exit the vehicle first.";
        if(!finite(c.number)) return "Invalid launch speed.";
        Vec3 v{}; call<NATIVE_GET_CHAR_VELOCITY>(p.ped,&v.x,&v.y,&v.z);
        call<NATIVE_SET_CHAR_VELOCITY>(p.ped,v.x,v.y,c.number); return "Launch requested.";
    }
    case Action::SpawnModel: {
        if(job_) return "A model is already loading.";
        if(c.extra>static_cast<unsigned>(ModelKind::Skin) || !c.value) return "Invalid model.";
        const auto kind=static_cast<ModelKind>(c.extra);
        if(kind==ModelKind::Skin && yes<NATIVE_IS_CHAR_IN_ANY_CAR>(p.ped)) return "Exit the vehicle before changing model.";
        if(!yes<NATIVE_IS_MODEL_IN_CDIMAGE>(c.value)) return "Model not installed or unavailable in this episode.";
        const bool isVehicle=yes<NATIVE_IS_THIS_MODEL_A_VEHICLE>(c.value);
        const bool isPed=yes<NATIVE_IS_THIS_MODEL_A_PED>(c.value);
        if((kind==ModelKind::Vehicle && !isVehicle) || ((kind==ModelKind::Ped||kind==ModelKind::Skin)&&!isPed)
            || (kind==ModelKind::Object&&(isVehicle||isPed))) return "Model does not match selected entity type.";
        if(kind==ModelKind::Vehicle && yes<NATIVE_IS_THIS_MODEL_A_TRAIN>(c.value)) return "Train models need track-specific spawning.";
        call<NATIVE_REQUEST_MODEL>(c.value);
        job_=ModelJob{kind,c.value,p.ped,c.enabled,c.third==2?2u:1u,now+std::chrono::seconds(10)};
        a.modelPending=true; return "Streaming selected model...";
    }
    case Action::CancelModel: cancelModel(a); return "Model request cancelled.";
    case Action::DeleteEntity: case Action::ReleaseEntity: {
        const auto i=std::find_if(a.entities.begin(),a.entities.end(),[&](const auto& e){return e.serial==c.value;});
        if(i==a.entities.end()) return "Entity is no longer tracked.";
        const auto e=*i;
        if(!entityValid(e)) { removeEntityBlip(*i); a.entities.erase(i); return "Entity is no longer present."; }
        auto h=e.handle;
        const bool remove=c.action==Action::DeleteEntity;
        if(e.kind==ModelKind::Vehicle) {
            if(remove) {
                Handle driver{}; unsigned passengers{};
                call<NATIVE_GET_DRIVER_OF_CAR>(h,&driver);
                call<NATIVE_GET_NUMBER_OF_PASSENGERS>(h,&passengers);
                if(h==p.car||driver||passengers) return "Empty this vehicle before deleting it.";
                call<NATIVE_DELETE_CAR>(&h);
            } else call<NATIVE_MARK_CAR_AS_NO_LONGER_NEEDED>(&h);
        } else if(e.kind==ModelKind::Ped) {
            if(h==p.ped) return "Cannot release or delete the player.";
            if(remove) call<NATIVE_DELETE_CHAR>(&h);
            else { call<NATIVE_REMOVE_CHAR_FROM_GROUP>(h); call<NATIVE_MARK_CHAR_AS_NO_LONGER_NEEDED>(&h); }
        } else if(e.kind==ModelKind::Object) {
            if(remove) call<NATIVE_DELETE_OBJECT>(&h);
            else call<NATIVE_MARK_OBJECT_AS_NO_LONGER_NEEDED>(&h);
        }
        removeEntityBlip(*i); a.entities.erase(i);
        return remove?"Tracked entity deleted.":"Entity released to game cleanup.";
    }
    case Action::EntityBring: case Action::EntityFreeze: case Action::EntityHeading:
    case Action::EntityGuard: case Action::EntityWander: case Action::EntityInvincible: {
        const auto i=std::find_if(a.entities.begin(),a.entities.end(),[&](const auto& e){return e.serial==c.value;});
        if(i==a.entities.end()||!entityValid(*i)) return "Tracked entity no longer exists.";
        const auto e=*i;
        if(e.kind==ModelKind::Ped&&e.handle==p.ped) return "Cannot modify the player through entity controls.";
        if(e.kind==ModelKind::Vehicle) {
            // Avoid moving a vehicle occupied by anyone else.
            Handle driver{}; unsigned passengers{};
            call<NATIVE_GET_DRIVER_OF_CAR>(e.handle,&driver);
            call<NATIVE_GET_NUMBER_OF_PASSENGERS>(e.handle,&passengers);
            if((c.action==Action::EntityBring||c.action==Action::EntityFreeze||c.action==Action::EntityHeading)&&
               (driver||passengers||e.handle==p.car)) return "Empty this vehicle first.";
        }
        if(c.action==Action::EntityBring) {
            Vec3 pos{};
            call<NATIVE_GET_OFFSET_FROM_CHAR_IN_WORLD_COORDS>(p.ped,0.f,4.f,0.f,&pos.x,&pos.y,&pos.z);
            if(e.kind==ModelKind::Vehicle) call<NATIVE_SET_CAR_COORDINATES>(e.handle,pos.x,pos.y,pos.z);
            else if(e.kind==ModelKind::Ped) call<NATIVE_SET_CHAR_COORDINATES>(e.handle,pos.x,pos.y,pos.z);
            else call<NATIVE_SET_OBJECT_COORDINATES>(e.handle,pos.x,pos.y,pos.z);
            return "Entity moved in front of player.";
        }
        if(c.action==Action::EntityFreeze) {
            if(e.kind==ModelKind::Vehicle) call<NATIVE_FREEZE_CAR_POSITION>(e.handle,c.enabled);
            else if(e.kind==ModelKind::Ped) call<NATIVE_FREEZE_CHAR_POSITION>(e.handle,c.enabled);
            else call<NATIVE_FREEZE_OBJECT_POSITION>(e.handle,c.enabled);
            return toggled("Entity freeze",c.enabled);
        }
        if(c.action==Action::EntityHeading) {
            if(!finite(c.number)) return "Invalid heading.";
            if(e.kind==ModelKind::Vehicle) call<NATIVE_SET_CAR_HEADING>(e.handle,c.number);
            else if(e.kind==ModelKind::Ped) call<NATIVE_SET_CHAR_HEADING>(e.handle,c.number);
            else call<NATIVE_SET_OBJECT_HEADING>(e.handle,c.number);
            return "Entity heading applied.";
        }
        if(e.kind!=ModelKind::Ped) return "Select a spawned pedestrian.";
        if(c.action==Action::EntityGuard) {
            Handle group{};
            call<NATIVE_GET_PLAYER_GROUP>(p.player,&group);
            if(c.enabled) {
                call<NATIVE_SET_GROUP_MEMBER>(group,e.handle);
                if(!yes<NATIVE_IS_GROUP_MEMBER>(e.handle,group)) return "Player group did not accept this pedestrian.";
                call<NATIVE_GIVE_WEAPON_TO_CHAR>(e.handle,u32{9},u32{120},true);
                return "Pedestrian added to player group.";
            }
            try {call<NATIVE_SET_CHAR_NEVER_LEAVES_GROUP>(e.handle,false);} catch(...) {}
            call<NATIVE_REMOVE_CHAR_FROM_GROUP>(e.handle); return "Pedestrian removed from group.";
        }
        if(c.action==Action::EntityWander) {
            try {call<NATIVE_SET_CHAR_NEVER_LEAVES_GROUP>(e.handle,false);} catch(...) {}
            call<NATIVE_REMOVE_CHAR_FROM_GROUP>(e.handle);
            call<NATIVE_TASK_WANDER_STANDARD>(e.handle); return "Ambient wandering task assigned.";
        }
        if(c.action==Action::EntityInvincible) {
            call<NATIVE_SET_CHAR_INVINCIBLE>(e.handle,c.enabled); return toggled("Pedestrian invincibility",c.enabled);
        }
        return "Unsupported entity action.";
    }
    case Action::OutfitQuery:
        refreshOutfit(p.ped,c.value,c.extra,a); return "Clothing variation counts updated.";
    case Action::OutfitApply:
        refreshOutfit(p.ped,c.value,c.extra,a);
        if(c.extra>=a.drawableCount||c.third>=a.textureCount) return "Variation unavailable on this model.";
        call<NATIVE_SET_CHAR_COMPONENT_VARIATION>(p.ped,c.value,c.extra,c.third);
        refreshOutfit(p.ped,c.value,~0u,a); return "Clothing variation applied.";
    case Action::OutfitRandom: call<NATIVE_SET_CHAR_RANDOM_COMPONENT_VARIATION>(p.ped); a.outfitPed=0; return "Random clothing applied.";
    case Action::OutfitDefault: call<NATIVE_SET_CHAR_DEFAULT_COMPONENT_VARIATION>(p.ped); a.outfitPed=0; return "Default clothing applied.";
    case Action::VehiclePaint:
        if(c.value>133||c.extra>133) return "Paint index must be 0-133.";
        call<NATIVE_CHANGE_CAR_COLOUR>(car(),c.value,c.extra); return "Body colours applied.";
    case Action::VehicleExtraPaint:
        if(c.value>133||c.extra>133) return "Paint index must be 0-133.";
        call<NATIVE_SET_EXTRA_CAR_COLOURS>(car(),c.value,c.extra); return "Extra colours applied.";
    case Action::VehicleDirt:
        if(!finite(c.number)||c.number<0||c.number>15) return "Dirt must be 0-15.";
        call<NATIVE_SET_VEHICLE_DIRT_LEVEL>(car(),c.number); return "Dirt level applied.";
    case Action::VehicleLivery: {
        auto h=car(); i32 n{}; call<NATIVE_GET_NUM_CAR_LIVERIES>(h,&n);
        if(n<=0||c.value>=static_cast<unsigned>(n)) return "Livery unavailable on this vehicle.";
        call<NATIVE_SET_CAR_LIVERY>(h,c.value); return "Livery applied.";
    }
    case Action::VehicleSpeed:
        if(!finite(c.number)) return "Invalid speed.";
        call<NATIVE_SET_CAR_FORWARD_SPEED>(car(),c.number/3.6f); return "Forward speed requested.";
    case Action::VehicleStrong: call<NATIVE_SET_CAR_STRONG>(car(),c.enabled); return "Vehicle strength changed.";
    case Action::VehicleVisible: call<NATIVE_SET_CAR_VISIBLE>(car(),c.enabled); return "Vehicle visibility changed.";
    case Action::VehicleTyres: call<NATIVE_SET_CAN_BURST_CAR_TYRES>(car(),c.enabled); return "Tyre burst setting changed.";
    case Action::VehicleEngine: call<NATIVE_SET_CAR_ENGINE_ON>(car(),c.enabled,true); return "Engine state requested.";
    case Action::VehicleUnlock: call<NATIVE_LOCK_CAR_DOORS>(car(),u32{1}); return "Doors unlocked.";
    case Action::VehicleLock: call<NATIVE_LOCK_CAR_DOORS>(car(),u32{2}); return "Doors locked.";
    case Action::VehicleUpright: (void)call<NATIVE_SET_CAR_ON_GROUND_PROPERLY,u32>(car()); return "Vehicle placement corrected.";
    case Action::VehicleExtra:
        // GTA IV native flag means turn OFF, not enable.
        call<NATIVE_TURN_OFF_VEHICLE_EXTRA>(car(),c.value,!c.enabled); return "Vehicle extra requested.";
    case Action::FreezeClock:
        frozenHour_=p.hour; frozenMinute_=p.minute; a.freezeClock=c.enabled; return toggled("Freeze clock",c.enabled);
    case Action::TimeScale:
        if(!finite(c.number)||c.number<=0.f) return "Time scale must be positive.";
        call<NATIVE_SET_TIME_SCALE>(c.number); a.timeScale=c.number; return "Time scale applied.";
    case Action::TrafficDensity:
        if(!finite(c.number)||c.number<0.f) return "Density cannot be negative.";
        call<NATIVE_SET_CAR_DENSITY_MULTIPLIER>(c.number); a.traffic=c.number; return "Traffic density applied.";
    case Action::PedDensity:
        if(!finite(c.number)||c.number<0.f) return "Density cannot be negative.";
        call<NATIVE_SET_PED_DENSITY_MULTIPLIER>(c.number); a.pedestrians=c.number; return "Pedestrian density applied.";
    case Action::DayForward: call<NATIVE_SET_TIME_ONE_DAY_FORWARD>(); return "Moved one day forward.";
    case Action::DayBack: call<NATIVE_SET_TIME_ONE_DAY_BACK>(); return "Moved one day back.";
    case Action::GiveEpisodeWeapon:
        grantEpisodeWeapon(p.ped,c.value,call<NATIVE_GET_CURRENT_EPISODE,u32>()); return "Episode weapon granted.";
    case Action::GiveAllWeapons: {
        for(unsigned i=0;i<weaponNames.size();++i) giveWeapon(p.ped,i);
        const auto episode=call<NATIVE_GET_CURRENT_EPISODE,u32>();
        for(unsigned i=0;i<std::size(episodeWeapons);++i) if(availableWeapon(episodeWeapons[i],episode)) grantEpisodeWeapon(p.ped,i,episode);
        return "Story and episode weapon grants requested (one weapon per slot).";
    }
    default:return studioCommand(c,p,a,now);
    }
}
std::optional<std::string> IvGame::advancedTick(const PlayerState& p,AdvancedView& a,Clock::time_point now) {
    if(lastPed_!=p.ped) {
        a.outfitPed=0; lastPed_=p.ped; nextRefresh_={};
        // Player-index toggles and visibility are re-applied to the replacement character.
        if(a.stamina) call<NATIVE_SET_PLAYER_NEVER_GETS_TIRED>(p.player,true);
        if(a.fastReload) call<NATIVE_SET_PLAYER_FAST_RELOAD>(p.player,true);
        if(a.invisible) call<NATIVE_SET_CHAR_VISIBLE>(p.ped,false);
        if(a.policeIgnore) call<NATIVE_SET_POLICE_IGNORE_PLAYER>(p.player,true);
        if(a.everyoneIgnore) call<NATIVE_SET_EVERYONE_IGNORE_PLAYER>(p.player,true);
    }
    if(a.freezeClock) time(frozenHour_,frozenMinute_);
    if(a.timeScale!=1.f) call<NATIVE_SET_TIME_SCALE>(a.timeScale);
    if(a.traffic!=1.f) call<NATIVE_SET_CAR_DENSITY_MULTIPLIER>(a.traffic);
    if(a.pedestrians!=1.f) call<NATIVE_SET_PED_DENSITY_MULTIPLIER>(a.pedestrians);
    if(!refreshUnavailable_&&now>=nextRefresh_) {
        nextRefresh_=now+std::chrono::milliseconds(500);
        try { refreshAdvanced(p,a); }
        catch(const std::exception& e) { refreshUnavailable_=true; return std::string("Extended telemetry unavailable: ")+e.what(); }
    }
    if(!job_) return {};
    const auto j=*job_;
    if(j.ped!=p.ped||now>=j.deadline) { cancelModel(a); return "Model request cancelled or timed out."; }
    try {
        if(!yes<NATIVE_HAS_MODEL_LOADED>(j.model)) return {};
    } catch(...) {
        try { cancelModel(a); } catch(...) {}
        throw;
    }
    // Clear job before executing creation so a failed native is never retried each frame.
    job_.reset(); a.modelPending=false;
    auto release=[&](){call<NATIVE_MARK_MODEL_AS_NO_LONGER_NEEDED>(j.model);};
    std::string result;
    try {
        if(j.kind==ModelKind::Skin) {
            if(yes<NATIVE_IS_CHAR_IN_ANY_CAR>(p.ped)) result="Exit the vehicle before changing model.";
            else {
                u32 room{};
                call<NATIVE_GET_KEY_FOR_CHAR_IN_ROOM>(p.ped,&room);
                call<NATIVE_CHANGE_PLAYER_MODEL>(p.player,j.model);
                Handle replacement{};
                call<NATIVE_GET_PLAYER_CHAR>(p.player,&replacement);
                if(replacement&&yes<NATIVE_DOES_CHAR_EXIST>(replacement)) {
                    call<NATIVE_SET_ROOM_FOR_CHAR_BY_KEY>(replacement,room);
                    a.outfitPed=0; a.playerModel=j.model; result="Player model changed.";
                } else result="Player model requested; new character not yet available.";
            }
        } else {
            Vec3 v{}; float heading{}; Handle h{};
            call<NATIVE_GET_OFFSET_FROM_CHAR_IN_WORLD_COORDS>(p.ped,0.f,j.kind==ModelKind::Vehicle?6.f:3.f,0.f,&v.x,&v.y,&v.z);
            call<NATIVE_GET_CHAR_HEADING>(p.ped,&heading);
            bool exists=false;
            if(j.kind==ModelKind::Vehicle) {
                call<NATIVE_CREATE_CAR>(j.model,v.x,v.y,v.z,&h,true);
                exists=validCar(h);
                if(exists) {
                    a.entities.push_back({++serial_,j.model,h,j.kind});
                    call<NATIVE_SET_CAR_HEADING>(h,heading);
                    (void)call<NATIVE_SET_CAR_ON_GROUND_PROPERLY,u32>(h);
                    if(j.preset) applyVehiclePreset(h,*j.preset);
                    if(j.flag&&!yes<NATIVE_IS_CHAR_IN_ANY_CAR>(p.ped)) call<NATIVE_WARP_CHAR_INTO_CAR>(p.ped,h);
                }
            } else if(j.kind==ModelKind::Ped) {
                call<NATIVE_CREATE_CHAR>(j.pedType,j.model,v.x,v.y,v.z,&h,true);
                exists=h&&yes<NATIVE_DOES_CHAR_EXIST>(h);
                if(exists) {
                    a.entities.push_back({++serial_,j.model,h,j.kind});
                    call<NATIVE_SET_CHAR_HEADING>(h,heading);
                    if(j.flag) call<NATIVE_TASK_WANDER_STANDARD>(h);
                }
            } else {
                call<NATIVE_CREATE_OBJECT>(j.model,v.x,v.y,v.z,&h,true);
                exists=h&&yes<NATIVE_DOES_OBJECT_EXIST>(h);
                if(exists) {
                    a.entities.push_back({++serial_,j.model,h,j.kind});
                    call<NATIVE_SET_OBJECT_HEADING>(h,heading);
                    if(j.flag) call<NATIVE_FREEZE_OBJECT_POSITION>(h,true);
                }
            }
            result=exists?"Entity spawned and tracked.":"Model loaded but creation returned no valid handle.";
        }
    } catch(...) { try { release(); } catch(...) {} throw; }
    release();
    return result;
}
void IvGame::resetAdvanced(const PlayerState& p,AdvancedView& a) {
    // Preserve ownership list; individual entity management remains available.
    cancelModel(a);
    resetStudio(p,a);
    if(a.stamina) { call<NATIVE_SET_PLAYER_NEVER_GETS_TIRED>(p.player,false); a.stamina=false; }
    if(a.fastReload) { call<NATIVE_SET_PLAYER_FAST_RELOAD>(p.player,false); a.fastReload=false; }
    if(a.invisible) { call<NATIVE_SET_CHAR_VISIBLE>(p.ped,true); a.invisible=false; }
    if(a.policeIgnore) { call<NATIVE_SET_POLICE_IGNORE_PLAYER>(p.player,false); a.policeIgnore=false; }
    if(a.everyoneIgnore) { call<NATIVE_SET_EVERYONE_IGNORE_PLAYER>(p.player,false); a.everyoneIgnore=false; }
    a.freezeClock=false;
    if(a.timeScale!=1.f) { call<NATIVE_SET_TIME_SCALE>(1.f); a.timeScale=1.f; }
    if(a.traffic!=1.f) { call<NATIVE_SET_CAR_DENSITY_MULTIPLIER>(1.f); a.traffic=1.f; }
    if(a.pedestrians!=1.f) { call<NATIVE_SET_PED_DENSITY_MULTIPLIER>(1.f); a.pedestrians=1.f; }
    refreshUnavailable_=false; nextRefresh_={};
}
}

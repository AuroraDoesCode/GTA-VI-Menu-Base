#include "trainer.hpp"
#include "core/teleport.hpp"
#include <cmath>
#include <utility>
#include <exception>

namespace iv {
namespace {
constexpr auto waitLimit = std::chrono::seconds(5);
using teleportation::positionValid;
}
bool Bridge::submit(Command c) {
    std::lock_guard lock(mutex_);
    if (queue_.size() >= 32) return false;
    queue_.push_back(c);
    return true;
}
std::vector<Command> Bridge::drain() {
    std::lock_guard lock(mutex_);
    std::vector<Command> result(queue_.begin(), queue_.end());
    queue_.clear();
    return result;
}
void Bridge::publish(const View& view) {
    std::lock_guard lock(mutex_);
    view_ = view;
}
View Bridge::view() const {
    std::lock_guard lock(mutex_);
    return view_;
}
void Bridge::setControls(ControlInput c) {
    std::lock_guard lock(mutex_);
    controls_=c;
}
ControlInput Bridge::controls(Clock::time_point now) const {
    std::lock_guard lock(mutex_);
    if(now<controls_.captured||now-controls_.captured>std::chrono::milliseconds(200)) return {};
    return controls_;
}
Trainer::Trainer(Game& g, Bridge& b, LogFn log) : game_(g), bridge_(b), log_(log) {}
void Trainer::status(std::string s) {
    view_.status = std::move(s);
    if (log_) log_(view_.status);
}
void Trainer::publish() {
    view_.spawnPending = spawn_.has_value();
    view_.waypointPending = waypoint_.has_value();
    bridge_.publish(view_);
}
void Trainer::resetSession() {
    bridge_.drain();
    bridge_.setControls({});
    game_.resetAdvancedSession();
    view_ = {};
    spawn_.reset();
    waypoint_.reset();
    godPlayer_.reset();
    proofCar_.reset();
    failed_ = false;
    publish();
}
void Trainer::fail(const std::string& why) {
    try { game_.releaseMenuControl(); } catch(...) {}
    failed_ = true;
    bridge_.drain();
    view_.player = {};
    view_.options = {};
    spawn_.reset();
    waypoint_.reset();
    godPlayer_.reset();
    proofCar_.reset();
    status("Trainer suspended: " + why + ". Reload the save or restart the game.");
    publish();
}
void Trainer::cancelSpawn() {
    if (spawn_) game_.releaseModel(spawn_->index);
    spawn_.reset();
}
void Trainer::resetActive() {
    view_.options = {};
    // Clear only settings the trainer actually applied.
    if (godPlayer_ && *godPlayer_ == view_.player.player) game_.god(*godPlayer_, false);
    godPlayer_.reset();
    if (proofCar_ && game_.validCar(*proofCar_)) game_.carGod(*proofCar_, false);
    proofCar_.reset();
    if (view_.weatherForced) game_.releaseWeather();
    view_.weatherForced = false;
    cancelSpawn();
    waypoint_.reset();
}
void Trainer::handle(const Command& c, Clock::time_point now) {
    const auto& p = view_.player;
    if(view_.advanced.studio.trainDriverSerial&&c.action!=Action::TrainDriverExit&&c.action!=Action::TrainDriverCamera&&c.action!=Action::Reset) {
        status("Exit train driver mode before using other trainer actions.");return;
    }
    if(c.action==Action::TrainDriverEnter&&(spawn_||waypoint_||view_.advanced.modelPending||view_.advanced.studio.trainPending)) {
        status("Wait for the active streaming job before boarding.");return;
    }
    switch(c.action) {
    case Action::God: view_.options.god = c.enabled; status(c.enabled ? "Player god mode enabled." : "Player god mode disabled."); break;
    case Action::NeverWanted: view_.options.neverWanted = c.enabled; status(c.enabled ? "Never wanted enabled." : "Never wanted disabled."); break;
    case Action::CarGod: view_.options.carGod = c.enabled; status(c.enabled ? "Vehicle protection enabled for driven vehicles." : "Vehicle protection disabled."); break;
    case Action::Ammo: view_.options.ammo = c.enabled; status(c.enabled ? "Equipped weapon ammo refill enabled." : "Ammo refill disabled."); break;
    case Action::RestoreHealth: game_.restoreHealth(p.ped); status("Health restoration requested."); break;
    case Action::FillArmour: game_.fillArmour(p.player,p.ped); status("Armour fill requested."); break;
    case Action::ClearWanted: game_.clearWanted(p.player); status("Wanted level clear requested."); break;
    case Action::RepairCar:
        if (!p.car) { status("Drive a vehicle first."); break; }
        game_.repair(p.car); status("Vehicle repair requested."); break;
    case Action::SpawnCar:
        if (spawn_ || waypoint_ || view_.advanced.modelPending || view_.advanced.studio.trainPending) { status("A vehicle model is already loading."); break; }
        if (!game_.requestModel(c.value)) { status("Vehicle model unavailable."); break; }
        spawn_ = Spawn{c.value,p.ped,now+waitLimit}; status("Waiting for vehicle model..."); break;
    case Action::GiveWeapon:
        status(game_.giveWeapon(p.ped,c.value) ? "Weapon grant requested." : "Unknown weapon."); break;
    case Action::RemoveWeapons: game_.removeWeapons(p.ped); status("Weapon removal requested."); break;
    case Action::SetTime:
        if(c.value > 23 || c.extra > 59) { status("Invalid clock time."); break; }
        game_.time(c.value,c.extra);
        if(view_.advanced.freezeClock) { view_.advanced.freezeClock=false; status("Game clock changed; clock freeze released."); }
        else status("Game clock change requested.");
        break;
    case Action::Weather:
        if (game_.weather(c.value)) { view_.weatherForced = true; status("Weather override requested."); }
        else status("Unknown weather.");
        break;
    case Action::ReleaseWeather:
        if (view_.weatherForced) game_.releaseWeather();
        view_.weatherForced = false; status("Normal weather cycle released."); break;
    case Action::Teleport:
        if (spawn_ || waypoint_ || view_.advanced.modelPending || view_.advanced.studio.trainPending) { status("Wait for the pending streaming job."); break; }
        if (!positionValid(c.position)) { status("Coordinates outside supported bounds."); break; }
        try {
            game_.requestCollision(c.position);
            game_.loadScene(c.position);
            game_.requestCollision(c.position);
            game_.teleport(p,c.position);
            status("Coordinate teleport requested at the supplied height.");
        } catch(const std::exception& e) {status(std::string("Coordinate teleport failed: ")+e.what());}
        break;
    case Action::Waypoint: {
        if (spawn_ || waypoint_ || view_.advanced.modelPending || view_.advanced.studio.trainPending) { status("A streaming job is already resolving."); break; }
        auto w = game_.waypoint();
        if (!w || !positionValid(*w)) { status("Place a valid map waypoint first."); break; }
        waypoint_ = Waypoint{*w,p.ped,p.car,now+waitLimit,now+std::chrono::seconds(1),now,false};
        status("Resolving waypoint at "+std::to_string(w->x)+", "+std::to_string(w->y)+"...");
        break;
    }
    case Action::CancelWaypoint:
        if(waypoint_) {waypoint_.reset();status("Waypoint teleport cancelled.");}
        break;
    case Action::Reset:
        resetActive();
        try { game_.resetAdvanced(p,view_.advanced); status("Trainer toggles and pending jobs reset."); }
        catch (const std::exception& e) { status(std::string("Extended reset: ")+e.what()); }
        break;
    default:
        try {
            if ((c.action==Action::SpawnModel||c.action==Action::VehiclePresetSpawn||c.action==Action::OutfitPresetModel||c.action==Action::EntityClone||c.action==Action::TrainSpawn) && (spawn_ || waypoint_ || view_.advanced.modelPending || view_.advanced.studio.trainPending)) { status("Wait for the active streaming job."); break; }
            status(game_.advancedCommand(c,p,view_.advanced,now));
        } catch (const std::exception& e) { status(std::string("Extended action failed: ")+e.what()); }
        break;
    }
}
void Trainer::apply() {
    const auto& p = view_.player;
    if (godPlayer_ && (!view_.options.god || *godPlayer_ != p.player)) {
        // An old player index is unsafe after a world transition.
        if (*godPlayer_ == p.player) game_.god(*godPlayer_, false);
        godPlayer_.reset();
    }
    if (view_.options.god) {
        game_.god(p.player,true);
        godPlayer_ = p.player;
    }
    if (view_.options.neverWanted && p.wanted) game_.clearWanted(p.player);
    if (proofCar_ && (!view_.options.carGod || *proofCar_ != p.car)) {
        if (game_.validCar(*proofCar_)) game_.carGod(*proofCar_,false);
        proofCar_.reset();
    }
    if (view_.options.carGod && p.car) {
        game_.carGod(p.car,true);
        proofCar_ = p.car;
    }
    if (view_.options.ammo) game_.refillAmmo(p.ped);
}
void Trainer::progress(Clock::time_point now) {
    const auto& p = view_.player;
    if (spawn_) {
        if (spawn_->ped != p.ped || now >= spawn_->deadline) {
            cancelSpawn(); status("Spawn cancelled: player changed or model timed out.");
        } else if (game_.modelLoaded(spawn_->index)) {
            const bool spawned = game_.spawn(spawn_->index,p.ped);
            cancelSpawn();
            status(spawned ? "Vehicle spawned." : "Vehicle creation did not return a valid handle.");
        }
    }
    if (waypoint_) {
        auto& job=*waypoint_;
        if (job.ped!=p.ped||job.car!=p.car) {
            waypoint_.reset();status("Waypoint cancelled: player or vehicle changed.");return;
        }
        if(now>=job.deadline) {
            waypoint_.reset();status("Waypoint failed: no ground or usable nearby road. Try another marker or use coordinates.");return;
        }
        if(now<job.nextProbe)return;
        job.nextProbe=now+std::chrono::milliseconds(50);
        try {
            auto target=job.target;
            auto exact=[&]() {
                game_.requestCollision(target);
                const auto z=game_.ground(target);
                if(!z||!std::isfinite(*z))return false;
                auto landing=target;landing.z=*z+1.f;
                if(!positionValid(landing))return false;
                game_.teleport(p,landing);
                waypoint_.reset();
                status("Waypoint teleport: ground Z "+std::to_string(*z)+".");
                return true;
            };
            // Fast path for destinations already streamed into memory.
            if(exact())return;
            if(!job.sceneRequested) {
                // Load the destination scene once, not on every tick. This is a
                // synchronous IV native; the game may briefly stall while loading.
                job.sceneRequested=true;
                status("Loading waypoint scene...");
                try {game_.loadScene(target);}
                catch(const std::exception& e) {status(std::string("Scene load unavailable; trying ground/road: ")+e.what());}
                if(exact())return;
            }
            if(now>=job.fallbackAt) {
                // The waypoint has no usable height: use an actual path node,
                // not a guessed fixed Z. Prefer exact ground whenever available.
                if(auto road=game_.nearestRoad(target);road&&teleportation::nearbyRoadValid(target,*road)) {
                    auto landing=*road;landing.z+=1.f;
                    if(positionValid(landing)) {
                        game_.requestCollision(landing);
                        game_.loadScene(landing);
                        game_.requestCollision(landing);
                        game_.teleport(p,landing);
                        waypoint_.reset();
                        status("Waypoint teleport: nearby road fallback (within 100 m of marker).");
                        return;
                    }
                }
            }
        } catch(const std::exception& e) {
            waypoint_.reset();status(std::string("Waypoint teleport failed: ")+e.what());
        }
    }
}
void Trainer::tick(Clock::time_point now) {
    if (failed_) { bridge_.drain(); return; }
    const auto previous = view_.player;
    game_.setControls(bridge_.controls(now));
    view_.player = game_.sample();
    auto commands = bridge_.drain();
    if (!view_.player.ready) {
        // Do not touch handles from a world that is unloading. Pending requests are
        // released on the next controllable tick (or discarded by OnKill on reload).
        if (previous.ready || !commands.empty()) status("Waiting for a live local character; actions discarded.");
        publish(); return;
    }
    if (!view_.player.controllable) {
        if (!previous.ready || previous.controllable || !commands.empty()) status("Close pause menus or finish the cutscene before using trainer actions.");
        publish(); return;
    }
    if (!previous.ready || !previous.controllable) status("Story-mode character ready.");
    if (previous.ready && previous.ped != view_.player.ped) {
        if (spawn_) cancelSpawn();
        waypoint_.reset();
    }
    for (const auto& c : commands) handle(c,now);
    apply();
    progress(now);
    try {
        if(auto message=game_.studioTick(view_.player,view_.advanced,now)) status(*message);
    } catch(const std::exception& e) { status(std::string("Studio update failed: ")+e.what()); }
    try {
        if (auto message=game_.advancedTick(view_.player,view_.advanced,now)) status(*message);
    } catch (const std::exception& e) { status(std::string("Extended update failed: ")+e.what()); }
    publish();
}
}

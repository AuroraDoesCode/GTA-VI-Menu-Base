#pragma once
#include <chrono>
#include <cstdint>
#include <deque>
#include <mutex>
#include <optional>
#include <string>
#include <vector>
#include "core/presets.hpp"
#include "core/train_motion.hpp"
#include "core/train_driver.hpp"
#include "core/neon.hpp"

namespace iv {
using Handle = std::uint32_t;
using Clock = std::chrono::steady_clock;
struct Vec3 { float x{}, y{}, z{}; };
struct PlayerState {
    bool ready{};              // Live local character, not loading/dead.
    bool controllable{};       // Not paused or in a scripted control lock.
    Handle player{}, ped{}, car{}; // car is only the vehicle the player drives.
    Vec3 pos{};
    unsigned health{}, armour{}, wanted{};
    unsigned hour{}, minute{};
    float carSpeed{};          // m/s
    bool menuOwnsControl{};
};
struct Options { bool god{}, neverWanted{}, carGod{}, ammo{}; };
enum class Action {
    God, NeverWanted, CarGod, Ammo, RestoreHealth, FillArmour, ClearWanted,
    RepairCar, SpawnCar, GiveWeapon, RemoveWeapons, SetTime, Weather,
    ReleaseWeather, Teleport, Waypoint, Reset,
    Wanted, Cash, Health, Stamina, FastReload, Invisible, PoliceIgnore, EveryoneIgnore,
    Launch, SpawnModel, DeleteEntity, ReleaseEntity, OutfitQuery, OutfitApply,
    OutfitRandom, OutfitDefault, VehiclePaint, VehicleExtraPaint, VehicleDirt,
    VehicleLivery, VehicleSpeed, VehicleStrong, VehicleVisible, VehicleTyres,
    VehicleEngine, VehicleUnlock, VehicleUpright, VehicleLock, VehicleExtra,
    FreezeClock, TimeScale, TrafficDensity, PedDensity, DayForward, DayBack,
    GiveAllWeapons, GiveEpisodeWeapon, CancelModel, SetWeaponAmmo, EntityBring, EntityFreeze, EntityHeading, EntityGuard, EntityWander, EntityInvincible, MaxHealth, BikeSeatbelt, Windscreen,
    // v0.3 studio/sandbox actions
    Noclip, NoclipSpeed, Camera, CameraSpeed, CameraFov, CameraReset,
    AutoHeal, NoReload, NoDrown, NoCritical, NoDrag, NoTarget, MoveSpeed, PlayerHeading,
    PlayerDash, PlayerFireClear, PlayerRagdoll, PlayerClearTasks, PlayerDriveby,
    WeaponDrop, WeaponUnequip, WeaponClip, InventoryRead, AnimStart, AnimStop, AnimHandsUp, AnimStand,
    VehicleRead, VehicleBody, VehicleEngineHealth, VehicleTank, VehicleDoor, VehicleTyre,
    VehicleHorn, VehicleAlpha, VehicleSiren, VehicleLights, VehicleHeavy, VehicleFireClear,
    VehicleHeliBlades, VehicleBoost, VehicleBrake, VehicleCruise, VehicleFreeze,
    VehicleNearest, VehicleEnterTracked,
    WorldHud, WorldRadar, WorldClear, WorldFireClear, WorldMaxWanted, WorldTimecycle, WorldTimecycleClear,
    WorldMarkerAdd, WorldMarkerRemove, WorldMarkerClear,
    RandomPed, EntityMassDelete, EntityMassRelease, EntityClone, EntityBlip, EntityHealth,
    EntityAccuracy, EntityWeapon, EntityDisarm, EntityStand, EntityHandsUp, EntityFollow,
    EntityGuardPosition, EntityEnterCar, EntityExitCar, EntityBlockEvents, EntityClearTasks,
    EntityNoLeaveGroup, EntityArmour,
    TrainSpawn, TrainCancel, TrainSpeed, TrainDelete, TrainRelease,
    PresetReload, VehiclePresetSave, VehiclePresetApply, VehiclePresetSpawn, VehiclePresetDelete,
    OutfitPresetSave, OutfitPresetApply, OutfitPresetModel, OutfitPresetDelete,
    LoadoutPresetSave, LoadoutPresetApply, LoadoutPresetDelete, CancelWaypoint,
    TrainAdjust, TrainBrake, TrainStop, TrainResume, TrainNative, TrainStationStops,
    TrainDriverEnter, TrainDriverExit, TrainDriverCamera, NeonApply, NeonRemove, NeonClear
};
struct Command {
    Action action{};
    bool enabled{};
    unsigned value{}, extra{};
    Vec3 position{};
    float number{};
    unsigned third{};
    std::string text{}, detail{};
    TrainRates trainRates{};
    NeonSettings neon{};
};
enum class ModelKind : unsigned { Vehicle, Ped, Object, Skin };
struct EntityRecord { unsigned serial{}, model{}; Handle handle{}; ModelKind kind{}; Handle blip{}; };
struct ControlInput {
    float forward{}, strafe{}, vertical{}, yaw{}, pitch{};
    bool fast{}, menuCapture{};
    Clock::time_point captured{};
    TrainKeys train{};
};
struct TrainRecord {
    unsigned serial{}; Handle handle{}; unsigned model{};
    TrainMotion motion{};
    std::optional<float> measured{}; // Last real GET_CAR_SPEED result, m/s.
    bool stationStops{}, stationStopsKnown{};
};
struct NeonRecord { Handle handle{}; unsigned model{}; NeonSettings settings{}; bool fault{}; };
struct MarkerRecord { unsigned serial{}; Handle blip{}; std::string name; };
struct StudioView {
    bool noclip{}, camera{}, autoHeal{}, noReload{}, noDrown{}, noCritical{}, noDrag{}, noTarget{};
    bool hudHidden{}, radarHidden{}, timecycle{}, cruise{}, vehicleFrozen{}, animPending{}, animActive{}, trainPending{};
    float noclipSpeed{15.f}, cameraSpeed{15.f}, cameraFov{60.f}, moveSpeed{1.f}, cruiseSpeed{};
    Vec3 cameraPos{},cameraRot{};
    std::string animName{}, animDictionary{};
    unsigned armour{},currentWeapon{},clipAmmo{},maxClip{};
    std::vector<LoadoutPreset::Weapon> inventory;
    VehiclePreset currentVehicle{};
    Handle inspectedCar{};
    std::vector<TrainRecord> trains;
    unsigned trainDriverSerial{};
    bool trainDriverReverse{},trainDriverChase{};
    float trainDriverCommand{};
    std::vector<NeonRecord> neons;
    std::vector<MarkerRecord> markers;
    PresetStore presets{};
    bool presetsLoaded{};
};
struct AdvancedView {
    bool stamina{}, fastReload{}, invisible{}, policeIgnore{}, everyoneIgnore{}, freezeClock{};
    bool modelPending{};
    unsigned cash{}, episode{99}, playerModel{}, carModel{};
    unsigned component{}, drawable{}, texture{}, drawableCount{}, textureCount{}, liveries{};
    Handle outfitPed{};
    float timeScale{1.f}, traffic{1.f}, pedestrians{1.f};
    std::vector<EntityRecord> entities;
    StudioView studio{};
};
struct View {
    PlayerState player{};
    Options options{};
    bool spawnPending{}, waypointPending{}, weatherForced{};
    std::string status{"Waiting for a story-mode save..."};
    AdvancedView advanced{};
};

class Bridge {
public:
    bool submit(Command command);
    std::vector<Command> drain();
    void publish(const View& view);
    View view() const;
    void setControls(ControlInput controls);
    ControlInput controls(Clock::time_point now) const;
private:
    mutable std::mutex mutex_;
    std::deque<Command> queue_;
    View view_;
    ControlInput controls_{};
};

class Game {
public:
    virtual ~Game() = default;
    virtual PlayerState sample() = 0;
    virtual void god(Handle player, bool on) = 0;
    virtual void clearWanted(Handle player) = 0;
    virtual void restoreHealth(Handle ped) = 0;
    virtual void fillArmour(Handle player, Handle ped) = 0;
    virtual bool validCar(Handle car) = 0;
    virtual void carGod(Handle car, bool on) = 0;
    virtual void repair(Handle car) = 0;
    virtual bool requestModel(unsigned index) = 0;
    virtual bool modelLoaded(unsigned index) = 0;
    virtual void releaseModel(unsigned index) = 0;
    virtual bool spawn(unsigned index, Handle ped) = 0;
    virtual bool giveWeapon(Handle ped, unsigned index) = 0;
    virtual void refillAmmo(Handle ped) = 0;
    virtual void removeWeapons(Handle ped) = 0;
    virtual void time(unsigned hour, unsigned minute) = 0;
    virtual bool weather(unsigned index) = 0;
    virtual void releaseWeather() = 0;
    virtual std::optional<Vec3> waypoint() = 0;
    virtual void requestCollision(Vec3 position) = 0;
    virtual void loadScene(Vec3 position) = 0;
    virtual std::optional<Vec3> nearestRoad(Vec3 position) = 0;
    virtual std::optional<float> ground(Vec3 position) = 0;
    virtual void teleport(const PlayerState& player, Vec3 position) = 0;
    virtual std::string advancedCommand(const Command&, const PlayerState&, AdvancedView&, Clock::time_point) { return "Extended action not supported."; }
    virtual std::optional<std::string> advancedTick(const PlayerState&, AdvancedView&, Clock::time_point) { return {}; }
    virtual void resetAdvanced(const PlayerState&, AdvancedView&) {}
    virtual void resetAdvancedSession() {}
    virtual void setControls(ControlInput) {}
    virtual void releaseMenuControl() {}
    virtual std::optional<std::string> studioTick(const PlayerState&, AdvancedView&, Clock::time_point) {return {};}
};

using LogFn = void(*)(const std::string&);
class Trainer {
public:
    Trainer(Game& game, Bridge& bridge, LogFn log = nullptr);
    void tick(Clock::time_point now = Clock::now());
    // ScriptHook may kill a thread during a world reload; never invoke natives here.
    void resetSession();
    void fail(const std::string& why);
private:
    struct Spawn { unsigned index{}; Handle ped{}; Clock::time_point deadline{}; };
    struct Waypoint {
        Vec3 target{}; Handle ped{}, car{};
        Clock::time_point deadline{}, fallbackAt{}, nextProbe{};
        bool sceneRequested{};
    };
    Game& game_;
    Bridge& bridge_;
    LogFn log_;
    View view_;
    std::optional<Spawn> spawn_;
    std::optional<Waypoint> waypoint_;
    std::optional<Handle> godPlayer_;
    std::optional<Handle> proofCar_;
    bool failed_{};
    void status(std::string message);
    void publish();
    void handle(const Command& c, Clock::time_point now);
    void apply();
    void progress(Clock::time_point now);
    void cancelSpawn();
    void resetActive();
};
}

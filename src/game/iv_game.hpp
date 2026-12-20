#pragma once
#include "core/trainer.hpp"
#include <array>

namespace iv {
inline constexpr std::array vehicleNames{
    "Banshee", "Comet", "Infernus", "Turismo", "Sultan", "Sultan RS",
    "Futo", "Feltzer", "Sabre GT", "Sentinel", "Cognoscenti"
};
inline constexpr std::array weaponNames{
    "Baseball bat", "Knife", "Pistol", "Combat pistol", "Shotgun",
    "Combat shotgun", "Micro SMG", "SMG", "Assault rifle", "Carbine rifle",
    "Sniper rifle", "Combat sniper", "Grenades", "Molotovs", "Rocket launcher"
};
inline constexpr std::array weatherNames{
    "Extra sunny", "Sunny", "Sunny and windy", "Cloudy", "Rain",
    "Drizzle", "Fog", "Thunderstorm"
};
class IvGame final : public Game {
public:
    PlayerState sample() override;
    void god(Handle, bool) override;
    void clearWanted(Handle) override;
    void restoreHealth(Handle) override;
    void fillArmour(Handle, Handle) override;
    bool validCar(Handle) override;
    void carGod(Handle, bool) override;
    void repair(Handle) override;
    bool requestModel(unsigned) override;
    bool modelLoaded(unsigned) override;
    void releaseModel(unsigned) override;
    bool spawn(unsigned, Handle) override;
    bool giveWeapon(Handle, unsigned) override;
    void refillAmmo(Handle) override;
    void removeWeapons(Handle) override;
    void time(unsigned, unsigned) override;
    bool weather(unsigned) override;
    void releaseWeather() override;
    std::optional<Vec3> waypoint() override;
    void requestCollision(Vec3) override;
    void loadScene(Vec3) override;
    std::optional<Vec3> nearestRoad(Vec3) override;
    std::optional<float> ground(Vec3) override;
    void teleport(const PlayerState&, Vec3) override;
    std::string advancedCommand(const Command&, const PlayerState&, AdvancedView&, Clock::time_point) override;
    std::optional<std::string> advancedTick(const PlayerState&, AdvancedView&, Clock::time_point) override;
    void resetAdvanced(const PlayerState&, AdvancedView&) override;
    void resetAdvancedSession() override;
    void setControls(ControlInput input) override {controls_=input;}
    void releaseMenuControl() override;
    std::optional<std::string> studioTick(const PlayerState&, AdvancedView&, Clock::time_point) override;
private:
    struct ModelJob { ModelKind kind; unsigned model; Handle ped; bool flag; unsigned pedType; Clock::time_point deadline; std::optional<VehiclePreset> preset{}; };
    std::optional<ModelJob> job_;
    Clock::time_point nextRefresh_{};
    unsigned serial_{};
    Handle lastPed_{}, lastCar_{};
    unsigned frozenHour_{}, frozenMinute_{};
    bool refreshUnavailable_{};
    ControlInput controls_{};
    std::optional<Handle> inputPlayer_{};
    Handle inputPed_{};
    bool cameraControlCaptured_{};
    std::string studioCommand(const Command&,const PlayerState&,AdvancedView&,Clock::time_point);
    void resetStudio(const PlayerState&,AdvancedView&);
    void resetStudioSession();
    struct Identity { Handle handle{}; unsigned model{}; bool vehicle{}; };
    std::optional<Identity> noclipEntity_, frozenVehicle_, cruiseVehicle_;
    Handle studioPed_{},cameraHandle_{};
    unsigned autoHealFloor_{200}, studioSerial_{};
    bool maxWantedChanged_{}, presetsAttempted_{};
    Clock::time_point lastMotion_{}, lastAnimCheck_{};
    struct AnimJob {Handle ped;std::string dictionary,clip;float speed;unsigned flags;int duration;Clock::time_point deadline;};
    std::optional<AnimJob> animJob_;
    std::optional<AnimJob> activeAnim_;
    struct TrainJob {Handle ped;Vec3 pos;bool direction;Clock::time_point deadline;};
    std::optional<TrainJob> trainJob_;
    struct TrainDriverSession {
        unsigned serial{}; Identity train{}; Handle ped{},player{},cam{};
        Vec3 boarding{};float heading{};
        bool attachmentRequested{};
        ManualTrain motion{};
    };
    std::optional<TrainDriverSession> trainDriver_;
    unsigned stoppedDriverSerial_{};
    void stopTrainDriver(bool returnToBoarding) noexcept;
    void updateDriverCamera();
    std::string enterTrainDriver(const Command&,const PlayerState&,StudioView&,TrainRecord&);
    std::optional<std::string> updateTrainDriver(const PlayerState&,StudioView&,float elapsed);
    std::optional<std::string> updateNeons(const PlayerState&,StudioView&,Clock::time_point);

    void cancelAnimation(StudioView&,bool);
    void cancelTrain(StudioView&);
    std::optional<std::string> updateTrains(StudioView&,float elapsed);
    void stopNoclip(StudioView&);
    void stopCamera(StudioView&);
    bool identityValid(const Identity&);
    Identity identity(Handle,bool);
    VehiclePreset inspectVehicle(Handle,const std::string&);
    void applyVehiclePreset(Handle,const VehiclePreset&);
    void readInventory(Handle,StudioView&);
    void removeEntityBlip(EntityRecord&);

    void cancelModel(AdvancedView&);
    void refreshOutfit(Handle, unsigned, unsigned, AdvancedView&);
    bool entityValid(const EntityRecord&);
    void refreshAdvanced(const PlayerState&, AdvancedView&);
    void grantEpisodeWeapon(Handle, unsigned, unsigned);

};
}

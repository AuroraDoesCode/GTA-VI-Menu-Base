#pragma once
#include "core/trainer.hpp"
#include "lua/lua_engine.hpp"
#include <Services/D3DHook.h>
#include <mutex>
#include <string>
#include <filesystem>
#include <array>

struct ImGuiContext;
namespace iv {
class Menu final : public ID3DDeviceHook {
public:
    explicit Menu(Bridge& bridge,LuaControl* lua=nullptr) : bridge_(bridge),lua_(lua) {}
    bool attach();
    void detach();
    void OnCreateDevice(ID3DDevice*, PresentParameters*) override;
    void OnResetDevice(ID3DDevice*, PresentParameters*) override;
    void OnLostDevice(ID3DDevice*) override;
    void OnDestroyDevice(ID3DDevice*) override;
    void OnRender(ID3DDevice*) override;
private:
    Bridge& bridge_;
    LuaControl* lua_{};
    std::string selectedScript_;
    void drawLuaPage();
    void drawOnlinePage();
    ID3DHookService* service_{};
    std::mutex renderMutex_;
    ImGuiContext* context_{};
    IDirect3DDevice9* device_{};
    HWND window_{};
    bool open_{}, f4Held_{}, lost_{}, initFailed_{};
    bool inputPriority_{true}, inputFilterInstalled_{};
    std::string imguiIni_;
    std::filesystem::path prefs_;
    int page_{18}, model_{}, weapon_{}, weather_{}, hour_{12}, minute_{};
    unsigned collapsedGroups_{};
    char quickSearch_[96]{};
    friend struct UiSmoke;
    Vec3 coordinates_{};
    std::string uiNotice_;
    std::array<std::array<char,96>,4> filters_{}, modelInput_{};
    std::array<bool,256> keyPressed_{};
    bool speedometer_{true}, mph_{}, enterVehicle_{}, wander_{true}, freezeProp_{}, femalePed_{};
    float uiScale_{1.f}, launch_{25.f}, speed_{120.f}, dirt_{}, scale_{1.f}, traffic_{1.f}, density_{1.f};
    int wanted_{0}, cash_{10000}, health_{200}, primary_{}, secondary_{}, pearl_{}, wheel_{}, livery_{}, extra_{1};
    int clothingComponent_{}, drawable_{}, texture_{}, episodeWeapon_{};
    int ammoAmount_{300};
    float entityHeading_{};
    int selectedLocation_{-1};
    unsigned selectedEntity_{};
    char locationName_[96]{};
    struct Location { std::string name; Vec3 position; };
    std::vector<Location> locations_;
    std::filesystem::path locationsFile_;
    void loadLocations();
    bool saveLocations();
    void modelPicker(ModelKind, const View&, bool);
    void speedometer(const View&);
    void drawStudio(int page,const View&);
    struct StudioUi {
        float moveSpeed{1.f},dashSpeed{20.f},noclipSpeed{15.f},cameraSpeed{15.f},fov{60.f},heading{};
        float engine{1000.f},tank{1000.f},boost{50.f},cruise{80.f},nearRadius{25.f},clearRadius{50.f},trainSpeed{10.f},animSpeed{8.f};
        float trainAccel{2.f},trainBrake{4.f},trainStep{5.f};
        NeonSettings neon{};
        int healFloor{200},ragdollTime{3000},door{},tyre{},horn{1000},alpha{255},body{1000},clip{30},wantedMax{6};
        int animDuration{4000},animFlags{},clearType{},pedHealth{200},pedArmour{100},pedAccuracy{80},pedWeapon{7},pedAmmo{100},pedDuration{5000},pedSeat{},massType{3};
        bool loop{},clearArmed{},massArmed{},trainDirection{},presetEnter{},loadoutReplace{true},randomWander{true};
        int randomType{},presetTab{};
        unsigned selectedTrain{},selectedMarker{},selectedPed{};
        Vec3 trainPosition{1402.1f,810.9f,47.8f},markerPosition{};
        char dictionary[96]{},clipName[96]{},animationSearch[96]{},timecycle[96]{},markerName[96]{},presetName[96]{};
        std::string selectedVehiclePreset,selectedOutfitPreset,selectedLoadoutPreset;
    } studioUi_;
    void publishControls(bool focused);


    bool initialize(IDirect3DDevice9* device);
    void shutdown();
    void theme();
    void pollInput(bool focused);
    void draw();
    void submit(Command command);
    void load();
    void save();
};
}

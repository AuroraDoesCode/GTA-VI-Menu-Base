#pragma once
#include <array>
#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace iv {
struct Variation { unsigned drawable{},texture{}; bool valid{}; };
struct OutfitPreset {
    std::string name;
    unsigned model{};
    std::array<Variation,11> parts{};
};
struct VehiclePreset {
    std::string name;
    unsigned model{},primary{},secondary{},extra1{},extra2{},body{1000};
    float dirt{},engine{1000.f},tank{1000.f};
    int livery{-1}; // -1 means no known livery.
};
struct LoadoutPreset {
    std::string name;
    unsigned episode{},equipped{};
    struct Weapon { unsigned id{},ammo{}; };
    std::vector<Weapon> weapons;
};
struct PresetStore {
    std::vector<OutfitPreset> outfits;
    std::vector<VehiclePreset> vehicles;
    std::vector<LoadoutPreset> loadouts;
};
bool validPresetName(const std::string&);
bool validVehiclePreset(const VehiclePreset&);
bool validOutfitPreset(const OutfitPreset&);
bool validLoadoutPreset(const LoadoutPreset&);
std::string serializePresets(const PresetStore&);
bool parsePresets(const std::string&,PresetStore&,std::string& error);
bool readPresets(const std::filesystem::path&,PresetStore&,std::string& error);
bool writePresets(const std::filesystem::path&,const PresetStore&,std::string& error);
}

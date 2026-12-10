#pragma once
#include "balanced_loadout.hpp"
#include <array>
#include <string_view>
#include <vector>

namespace aurora::vi::weapons {
// Display labels only, selected from Kerosene data/weapons.txt (MIT).
// Categories inferred from explicit names, not queried from the game.
// No weapon identifiers, live inventory scanning or execution callbacks.
struct ReferenceLabel { std::string_view name; std::size_t category; };
inline constexpr std::array<ReferenceLabel, 150> reference_labels{{
    {".50 Cal Pistol", 0},
    {"Automatic Pistol", 0},
    {"Burst Pistol", 0},
    {"Compact Pistol", 0},
    {"Compact Revolver", 0},
    {"Double Action Revolver", 0},
    {"Duke 1922 Pistol", 0},
    {"Duke Mustang .357 Revolver", 0},
    {"Flasher Flare Gun", 0},
    {"Girardi ES18 Pistol", 0},
    {"Girardi ES9 Pistol", 0},
    {"H&L .38 Revolver", 0},
    {"H&L Morgan Revolver", 0},
    {"Heavy Pistol", 0},
    {"Heavy Revolver", 0},
    {"Kalinga .50 Pistol", 0},
    {"Klose K17 MCD Pistol", 0},
    {"Klose K17 Pistol", 0},
    {"Machine Pistol", 0},
    {"Magnum Revolver", 0},
    {"Military Pistol", 0},
    {"Nipper .38 Pistol", 0},
    {"Pistol", 0},
    {"Revolver", 0},
    {"Schlamm DRX Pistol", 0},
    {"Scorpio Akulus Revolver", 0},
    {"Service Pistol", 0},
    {"Shocker Stun Gun", 0},
    {"Special Revolver", 0},
    {"Tactical Pistol", 0},
    {"WCR1 Compact Revolver", 0},
    {"Assault SMG", 1},
    {"Combat SMG", 1},
    {"Compact Military SMG", 1},
    {"Deever Tech DSG SMG", 1},
    {"Heavy SMG", 1},
    {"Micro SMG", 1},
    {"Military SMG", 1},
    {"PD-90 SMG", 1},
    {"Schlamm DW-9 SMG", 1},
    {"SMG", 1},
    {"Tactical SMG", 1},
    {"Type 9 SMG", 1},
    {"Vatra SMG", 1},
    {"VF5 SMG", 1},
    {"VF5C SMG", 1},
    {"W-10 SMG", 1},
    {"Advanced Sniper Rifle", 2},
    {"Assault Rifle", 2},
    {"Battle Rifle", 2},
    {"Bullpup Rifle", 2},
    {"Carbine Rifle", 2},
    {"Combat Rifle", 2},
    {"Combat Sniper Rifle", 2},
    {"Compact Assault Rifle", 2},
    {"Duke 556 Assault Rifle", 2},
    {"FF-50 Sniper", 2},
    {"FF-SR Sniper", 2},
    {"FRA Assault Rifle", 2},
    {"H&L Mediator Rifle", 2},
    {"Heathen Assault Rifle", 2},
    {"Heavy Sniper Rifle", 2},
    {"Hunting Sniper Rifle", 2},
    {"Kozlov Hind Assault Rifle", 2},
    {"KZ-59 Assault Rifle", 2},
    {"Laird 350 Sniper", 2},
    {"M306 Rifle", 2},
    {"M306 TMR Rifle", 2},
    {"Marksman Elite Rifle", 2},
    {"Marksman Rifle", 2},
    {"SM-69 Sniper", 2},
    {"Small Game Rifle", 2},
    {"SMS-01 Sniper", 2},
    {"Sniper Rifle", 2},
    {"Special Carbine", 2},
    {"Sporting Sniper Rifle", 2},
    {"Tactical Rifle", 2},
    {"VF-G1 Assault Rifle", 2},
    {"W-14 Rifle", 2},
    {"W-22 Small Game Rifle", 2},
    {"Auto Shotgun", 3},
    {"Combat Shotgun", 3},
    {"Comshot 12 Shotgun", 3},
    {"Double Barrel Sawed-Off", 3},
    {"Double Barrel Shotgun", 3},
    {"Girardi AZ1200 Shotgun", 3},
    {"Girardi Super400 Shotgun", 3},
    {"Girardi Verro Shotgun", 3},
    {"Gorse 425 Shotgun", 3},
    {"Heavy Shotgun", 3},
    {"KVGA-12 Shotgun", 3},
    {"MK Longshot Shotgun", 3},
    {"MK Shortstraw Shotgun", 3},
    {"Moreland 850 Shotgun", 3},
    {"Pump Action Shotgun", 3},
    {"Semi-Auto Shotgun", 3},
    {"Semi-Auto Stubby Shotgun", 3},
    {"Shotgun", 3},
    {"Shrewsbury Drifter Shotgun", 3},
    {"Shrewsbury Hobo Shotgun", 3},
    {"Sporting Sawed-Off", 3},
    {"Sporting Shotgun", 3},
    {"Stubby Shotgun", 3},
    {"Assault Machine Gun", 4},
    {"Boomer Launcher", 4},
    {"Combat Machine Gun", 4},
    {"Compact Grenade Launcher", 4},
    {"Flash Grenade", 4},
    {"Frag Grenade", 4},
    {"GLR40 Launcher", 4},
    {"Goodwin LMG 6", 4},
    {"H-AT Launcher", 4},
    {"Launcher", 4},
    {"LMG 6 Machine Gun", 4},
    {"M350 LMG", 4},
    {"Machine Gun", 4},
    {"Molotov", 4},
    {"Rocket Launcher", 4},
    {"Rotary Grenade Launcher", 4},
    {"Sticky Bomb", 4},
    {"Aluminum Bat", 5},
    {"Baseball Bat", 5},
    {"Baton", 5},
    {"Brass Knuckles", 5},
    {"Bushcraft Knife", 5},
    {"Chef's Knife", 5},
    {"Claw Hammer", 5},
    {"Cleaver", 5},
    {"Club Hammer", 5},
    {"Combat Knife", 5},
    {"Crowbar", 5},
    {"Diving Knife", 5},
    {"EDC Knife", 5},
    {"Fillet Knife", 5},
    {"Golf Club", 5},
    {"Hammer", 5},
    {"Hunting Knife", 5},
    {"Knife", 5},
    {"Machete", 5},
    {"Mallet", 5},
    {"Pipe Wrench", 5},
    {"Pool Cue", 5},
    {"Shovel", 5},
    {"Sledgehammer", 5},
    {"Spade", 5},
    {"Survival Knife", 5},
    {"Switchblade", 5},
    {"Torque Wrench", 5},
    {"Vegetable Knife", 5},
    {"Wrench", 5},
}};
inline std::string fold_label(std::string_view text) {
    std::string result(text);
    for (char& ch : result) if (ch >= 'A' && ch <= 'Z') ch = static_cast<char>(ch - 'A' + 'a');
    return result;
}
inline std::vector<Entry> reference_catalogue() {
    std::vector<Entry> result;
    result.reserve(reference_labels.size());
    for (const auto& row : reference_labels) result.push_back({std::string(row.name), row.category});
    return result;
}
inline void merge_display_entries(std::vector<Entry>& target, const std::vector<Entry>& extra) {
    for (const auto& entry : extra) {
        if (entry.name.empty() || entry.category >= classes.size()) continue;
        const auto key = fold_label(entry.name);
        if (std::none_of(target.begin(), target.end(), [&](const Entry& current) {
            return fold_label(current.name) == key;
        })) target.push_back(entry);
    }
}
inline std::vector<Entry> filter_catalogue(const std::vector<Entry>& source, int category,
                                            std::string_view query) {
    std::vector<Entry> result;
    const auto needle = fold_label(query);
    for (const auto& entry : source) {
        if (category >= 0 && entry.category != static_cast<std::size_t>(category)) continue;
        if (fold_label(entry.name).find(needle) != std::string::npos) result.push_back(entry);
    }
    return result;
}
}

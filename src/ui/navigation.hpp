#pragma once
#include <array>
#include <string_view>
#include <cstdint>
namespace iv::aurora {
struct Page { const char* label; std::uint16_t code; const char* icon; const char* fallback; };
inline constexpr std::array<Page,21> pages{{
    {"Player", 0xf007, "\xef\x80\x87", "PL"},
    {"Vehicles", 0xf1b9, "\xef\x86\xb9", "VE"},
    {"Weapons", 0xe19b, "\xee\x86\x9b", "WE"},
    {"Appearance", 0xf553, "\xef\x95\x93", "AP"},
    {"World", 0xf0ac, "\xef\x82\xac", "WO"},
    {"Teleport", 0xf3c5, "\xef\x8f\x85", "TE"},
    {"Spawning", 0xf1b3, "\xef\x86\xb3", "SP"},
    {"Entities", 0xf1b2, "\xef\x86\xb2", "EN"},
    {"Settings", 0xf1de, "\xef\x87\x9e", "SE"},
    {"Movement", 0xf70c, "\xef\x9c\x8c", "MV"},
    {"Animations", 0xf008, "\xef\x80\x88", "AN"},
    {"Workshop", 0xf0ad, "\xef\x82\xad", "WK"},
    {"Inventory", 0xf468, "\xef\x91\xa8", "IN"},
    {"World tools", 0xe2ca, "\xee\x8b\x8a", "WT"},
    {"Companions", 0xf0c0, "\xef\x83\x80", "CO"},
    {"Trains", 0xf238, "\xef\x88\xb8", "TR"},
    {"Presets", 0xf02e, "\xef\x80\xae", "PR"},
    {"Director", 0xf03d, "\xef\x80\xbd", "DI"},
    {"Overview", 0xf009, "\xef\x80\x89", "OV"},
    {"Online", 0xf0ac, "\xef\x82\xac", "ON"},
    {"Lua", 0xf121, "\xef\x84\xa1", "LU"},
}};
struct Group { const char* name; std::array<int,8> ids; int count; };
inline constexpr std::array<Group,5> groups{{
    {"GENERAL", {18,0,9},3},
    {"GAMEPLAY", {1,11,2,12,4,13,14,15},8},
    {"CATALOGUES", {3,10,5,6,7,16},6},
    {"SYSTEM", {17,20,8},3},
    {"ONLINE", {19},1}
}};
inline constexpr unsigned allGroupsMask=(1u<<groups.size())-1u;
}

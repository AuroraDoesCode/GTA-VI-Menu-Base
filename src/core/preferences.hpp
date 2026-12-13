#pragma once
#include <algorithm>
#include <atomic>
#include <chrono>
#include <array>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <sstream>
#include <string>
#include <vector>
#include <utility>
#include "core/vehicle_catalog.hpp"
#include "ui/quick_navigation.hpp"
namespace aurora {

struct NamedLocation {
    std::string name;
    std::array<float,3> position{};
    bool favourite = false;
    bool operator==(const NamedLocation&) const = default;
};
inline constexpr std::size_t location_limit=64, recent_limit=12;
struct Preferences {
    bool purple = true, notices = true, animation = true, closed_notices = false, speedometer = false;
    bool closed_menu_hint = true;
    bool gamepad_navigation = false;
    bool hud_player = false, hud_performance = false, hud_crosshair = false, hud_clean = false;
    int speed_unit = 0, crosshair_style = 0;
    float crosshair_size = 10.f, crosshair_opacity = .9f;
    std::array<float,3> crosshair_color{.78f,.21f,.88f};
    bool spawn_warp = false, spawn_ground = true;
    float saved_power = 1.f, saved_top = 0.f;
    int saved_hour = 12, saved_minute = 0, saved_weather = 0;
    float saved_world_speed = 1.f;
    bool custom_accent = false;
    float glow = 1.f;
    std::array<float, 3> accent{.78f,.21f,.88f};
    bool bookmark_valid = false;
    std::array<float, 3> bookmark{};
    std::vector<std::uint64_t> favourites;
    std::vector<std::string> autoload;
    std::vector<NamedLocation> locations;
    std::vector<std::string> pinned_pages, recent_pages;
    std::array<std::string,4> shortcuts{};
    std::array<bool,4> collapsed_groups{};
};
inline bool valid_bookmark(const std::array<float, 3>& xyz) noexcept {
    return std::isfinite(xyz[0]) && std::isfinite(xyz[1]) && std::isfinite(xyz[2]) &&
        std::abs(xyz[0]) <= 20000 && std::abs(xyz[1]) <= 20000 && std::abs(xyz[2]) <= 3000;
}
inline bool valid_location(const NamedLocation& l) {
    return !l.name.empty() && l.name.size() <= 96 &&
        l.name.find_first_not_of(" \t") != std::string::npos &&
        std::none_of(l.name.begin(),l.name.end(),[](unsigned char c){return c<32 || c==127 || c=='#';}) &&
        valid_bookmark(l.position);
}
inline bool put_location(std::vector<NamedLocation>& entries, NamedLocation item, int edit=-1) {
    if (!valid_location(item) || edit < -1 || (edit >= 0 && std::size_t(edit)>=entries.size()) ||
        (edit == -1 && entries.size() >= location_limit)) return false;
    for (std::size_t i=0;i<entries.size();++i) {
        const auto& n=entries[i].name;
        if (int(i)!=edit && n.size()==item.name.size() && ui::contains(n,item.name)) return false;
    }
    if(edit<0) entries.push_back(std::move(item)); else entries[edit]=std::move(item);
    return true;
}
inline bool remember_page(std::vector<std::string>& entries, std::string_view label) {
    if (!ui::destination(label) || label=="Favourites" || (!entries.empty() && entries.front()==label)) return false;
    entries.erase(std::remove(entries.begin(),entries.end(),label),entries.end());
    entries.insert(entries.begin(),std::string(label));
    if(entries.size()>recent_limit) entries.resize(recent_limit);
    return true;
}
inline bool pin_page(std::vector<std::string>& entries, std::string_view label) {
    if(!ui::destination(label) || label=="Favourites") return false;
    const auto it=std::find(entries.begin(),entries.end(),label);
    if(it!=entries.end()) entries.erase(it); else entries.emplace_back(label);
    return true;
}
inline bool valid_script_filename(const std::string& file) {
    return file.size() <= 200 && !file.empty() && file.find_first_of("/\\:\r\n") == std::string::npos &&
        file.size() > 4 && file.ends_with(".lua") &&
        std::none_of(file.begin(),file.end(),[](unsigned char c){return c<32 || c==127;});
}
inline Preferences read_preferences(std::istream& in) {
    Preferences p;

    std::string line;
    for (int n = 0; n < 1024 && std::getline(in, line); ++n) {
        if (line.size() > 512) continue;
        std::istringstream row(line);
        std::string key; row >> key;
        auto flag = [&](bool& value) { int v; if (row >> v && (v == 0 || v == 1)) value = v != 0; };
        if (key == "purple") flag(p.purple);
        else if (key == "notices") flag(p.notices);
        else if (key == "animation") flag(p.animation);
        else if (key == "closed_notices") flag(p.closed_notices);
        else if (key == "speedometer") flag(p.speedometer);
        else if (key == "closed_menu_hint") flag(p.closed_menu_hint);
        else if (key == "gamepad_navigation") flag(p.gamepad_navigation);
        else if (key == "hud_player") flag(p.hud_player);
        else if (key == "hud_performance") flag(p.hud_performance);
        else if (key == "hud_crosshair") flag(p.hud_crosshair);
        else if (key == "hud_clean") flag(p.hud_clean);
        else if (key == "spawn_warp") flag(p.spawn_warp);
        else if (key == "spawn_ground") flag(p.spawn_ground);
        else if (key == "speed_unit") { int v; if (row >> v && v>=0 && v<=2) p.speed_unit=v; }
        else if (key == "crosshair_style") { int v; if (row >> v && v>=0 && v<=2) p.crosshair_style=v; }
        else if (key == "crosshair_size") { float v; if (row >> v && std::isfinite(v)) p.crosshair_size=std::clamp(v,3.f,20.f); }
        else if (key == "crosshair_opacity") { float v; if (row >> v && std::isfinite(v)) p.crosshair_opacity=std::clamp(v,.1f,1.f); }
        else if (key == "crosshair_color") { std::array<float,3> rgb{}; if (row >> rgb[0] >> rgb[1] >> rgb[2] && std::all_of(rgb.begin(),rgb.end(),[](float v){return std::isfinite(v) && v>=0 && v<=1;})) p.crosshair_color=rgb; }
        else if (key == "saved_power") { float v; if (row >> v && std::isfinite(v)) p.saved_power=std::clamp(v,1.f,5.f); }
        else if (key == "saved_top") { float v; if (row >> v && std::isfinite(v)) p.saved_top=std::clamp(v,0.f,100.f); }
        else if (key == "saved_hour") { int v; if (row >> v && v>=0 && v<24) p.saved_hour=v; }
        else if (key == "saved_minute") { int v; if (row >> v && v>=0 && v<60) p.saved_minute=v; }
        else if (key == "saved_weather") { int v; if (row >> v && v>=0 && v<11) p.saved_weather=v; }
        else if (key == "saved_world_speed") { float v; if (row >> v && std::isfinite(v)) p.saved_world_speed=std::clamp(v,.1f,1.f); }
        else if (key == "custom_accent") flag(p.custom_accent);
        else if (key == "glow") { float v; if (row >> v && std::isfinite(v)) p.glow = std::clamp(v,0.f,2.f); }
        else if (key == "accent") { std::array<float,3> rgb{}; if (row >> rgb[0] >> rgb[1] >> rgb[2] && std::all_of(rgb.begin(),rgb.end(),[](float v){return std::isfinite(v) && v>=0 && v<=1;})) p.accent=rgb; }
        else if (key == "bookmark") { std::array<float,3> xyz{}; if (row >> xyz[0] >> xyz[1] >> xyz[2] && valid_bookmark(xyz)) {p.bookmark=xyz;p.bookmark_valid=true;} }
        else if (key == "favourite") { std::uint64_t v; if (row >> std::hex >> v && find_vehicle_model(v) && !has_model(p.favourites,v)) p.favourites.push_back(v); }
        else if (key == "location") {
            NamedLocation l; int f;
            if(row>>std::quoted(l.name)>>l.position[0]>>l.position[1]>>l.position[2]>>f && (f==0||f==1)) {
                l.favourite=f!=0; put_location(p.locations,std::move(l));
            }
        }
        else if (key == "pin_page" || key == "recent_page") {
            std::string label; auto& list=key=="pin_page"?p.pinned_pages:p.recent_pages;
            if(row>>std::quoted(label) && ui::destination(label) && label!="Favourites" &&
               list.size()<(key=="pin_page"?ui::destinations.size():recent_limit) && std::find(list.begin(),list.end(),label)==list.end()) list.push_back(label);
        }
        else if (key == "shortcut") {
            int slot; std::string label;
            if(row>>slot>>std::quoted(label) && slot>=0 && slot<4 && ui::destination(label)) p.shortcuts[slot]=label;
        }
        else if (key == "collapsed_group") {int group; if(row>>group && group>=0 && group<4) p.collapsed_groups[group]=true;}
        else if (key == "autoload") { std::string f; if (row >> std::quoted(f) && valid_script_filename(f) && p.autoload.size()<8 && std::find(p.autoload.begin(),p.autoload.end(),f)==p.autoload.end()) p.autoload.push_back(f); }
    }
    return p;
}
inline void write_preferences(std::ostream& out, const Preferences& p) {
    out << "purple " << p.purple << '\n' << "notices " << p.notices << '\n' << "animation " << p.animation << '\n'
        << "closed_notices " << p.closed_notices << '\n' << "speedometer " << p.speedometer << '\n'
        << "closed_menu_hint " << p.closed_menu_hint << '\n'
        << "gamepad_navigation " << p.gamepad_navigation << '\n'
        << "custom_accent " << p.custom_accent << '\n' << "glow " << p.glow << '\n'
        << "accent " << p.accent[0] << ' ' << p.accent[1] << ' ' << p.accent[2] << '\n';
    out << std::setprecision(9);
    out << "hud_player " << p.hud_player << '\n' << "hud_performance " << p.hud_performance << '\n'
        << "hud_crosshair " << p.hud_crosshair << '\n' << "hud_clean " << p.hud_clean << '\n'
        << "speed_unit " << p.speed_unit << '\n' << "crosshair_style " << p.crosshair_style << '\n'
        << "crosshair_size " << p.crosshair_size << '\n' << "crosshair_opacity " << p.crosshair_opacity << '\n'
        << "crosshair_color " << p.crosshair_color[0] << ' ' << p.crosshair_color[1] << ' ' << p.crosshair_color[2] << '\n'
        << "spawn_warp " << p.spawn_warp << '\n' << "spawn_ground " << p.spawn_ground << '\n'
        << "saved_power " << p.saved_power << '\n' << "saved_top " << p.saved_top << '\n'
        << "saved_hour " << p.saved_hour << '\n' << "saved_minute " << p.saved_minute << '\n'
        << "saved_weather " << p.saved_weather << '\n' << "saved_world_speed " << p.saved_world_speed << '\n';
    if (p.bookmark_valid && valid_bookmark(p.bookmark)) out << "bookmark " << p.bookmark[0] << ' ' << p.bookmark[1] << ' ' << p.bookmark[2] << '\n';
    for (auto key : p.favourites) if (find_vehicle_model(key)) out << "favourite " << std::hex << key << std::dec << '\n';
    for (const auto& l : p.locations) if(valid_location(l)) out << "location " << std::quoted(l.name) << ' ' << l.position[0] << ' ' << l.position[1] << ' ' << l.position[2] << ' ' << l.favourite << '\n';
    for (const auto& label : p.pinned_pages) if(ui::destination(label)) out << "pin_page " << std::quoted(label) << '\n';
    for (const auto& label : p.recent_pages) if(ui::destination(label)) out << "recent_page " << std::quoted(label) << '\n';
    for (int i=0;i<4;++i) {
        if(ui::destination(p.shortcuts[i])) out << "shortcut " << i << ' ' << std::quoted(p.shortcuts[i]) << '\n';
        if(p.collapsed_groups[i]) out << "collapsed_group " << i << '\n';
    }
    for (const auto& file : p.autoload) if (valid_script_filename(file)) out << "autoload " << std::quoted(file) << '\n';
}
inline Preferences load_preferences(const std::filesystem::path& file) {
    std::error_code ec;
    auto size = std::filesystem::file_size(file, ec);
    if (ec || size > 65536) return {};
    std::ifstream in(file);
    return read_preferences(in);
}
inline bool save_preferences(const std::filesystem::path& file, const Preferences& p) {
    // Write in a private sibling directory, then replace the destination.
    // Never truncate the existing preferences file before a successful write.
    static std::atomic<unsigned long long> sequence{0};
    std::filesystem::path staging;
    std::error_code ec;
    const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
    for (int attempt = 0; attempt < 8; ++attempt) {
        staging = file;
        staging += ".tmp-" + std::to_string(stamp) + "-" +
            std::to_string(sequence.fetch_add(1, std::memory_order_relaxed));
        if (std::filesystem::create_directory(staging, ec)) break;
        if (ec) return false;
        staging.clear();
    }
    if (staging.empty()) return false;
    struct Cleanup {
        std::filesystem::path directory;
        ~Cleanup() { std::error_code ignored; std::filesystem::remove_all(directory, ignored); }
    } cleanup{staging};
    const auto temporary = staging / "preferences.cfg";
    std::ofstream out(temporary, std::ios::trunc);
    if (!out) return false;
    write_preferences(out,p);
    out.flush();
    out.close();
    if (!out) return false;
    std::filesystem::rename(temporary, file, ec);
    return !ec;
}
}

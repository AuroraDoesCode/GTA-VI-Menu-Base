#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <sstream>
#include <string>
#include <vector>
#include "vehicle_catalog.hpp"
namespace aurora {
// UI preferences only. Never persist native toggles or execute scripts implicitly.
struct Preferences {
    bool purple = true, notices = true, animation = true, closed_notices = false, speedometer = false;
    bool custom_accent = false;
    float glow = 1.f;
    std::array<float, 3> accent{.78f,.21f,.88f};
    bool bookmark_valid = false;
    std::array<float, 3> bookmark{};
    std::vector<std::uint64_t> favourites;
    std::vector<std::string> autoload;
};
inline bool valid_bookmark(const std::array<float, 3>& xyz) noexcept {
    return std::isfinite(xyz[0]) && std::isfinite(xyz[1]) && std::isfinite(xyz[2]) &&
        std::abs(xyz[0]) <= 20000 && std::abs(xyz[1]) <= 20000 && std::abs(xyz[2]) <= 3000;
}
inline bool valid_script_filename(const std::string& file) {
    return file.size() <= 200 && !file.empty() && file.find_first_of("/\\:\r\n") == std::string::npos &&
        file.size() > 4 && file.ends_with(".lua") &&
        std::none_of(file.begin(),file.end(),[](unsigned char c){return c<32 || c==127;});
}
inline Preferences read_preferences(std::istream& in) {
    Preferences p;
    // Each record is independent. Ignore malformed or unknown keys.
    std::string line;
    for (int n = 0; n < 400 && std::getline(in, line); ++n) {
        if (line.size() > 512) continue;
        std::istringstream row(line);
        std::string key; row >> key;
        auto flag = [&](bool& value) { int v; if (row >> v && (v == 0 || v == 1)) value = v != 0; };
        if (key == "purple") flag(p.purple);
        else if (key == "notices") flag(p.notices);
        else if (key == "animation") flag(p.animation);
        else if (key == "closed_notices") flag(p.closed_notices);
        else if (key == "speedometer") flag(p.speedometer);
        else if (key == "custom_accent") flag(p.custom_accent);
        else if (key == "glow") { float v; if (row >> v && std::isfinite(v)) p.glow = std::clamp(v,0.f,2.f); }
        else if (key == "accent") { std::array<float,3> rgb{}; if (row >> rgb[0] >> rgb[1] >> rgb[2] && std::all_of(rgb.begin(),rgb.end(),[](float v){return std::isfinite(v) && v>=0 && v<=1;})) p.accent=rgb; }
        else if (key == "bookmark") { std::array<float,3> xyz{}; if (row >> xyz[0] >> xyz[1] >> xyz[2] && valid_bookmark(xyz)) {p.bookmark=xyz;p.bookmark_valid=true;} }
        else if (key == "favourite") { std::uint64_t v; if (row >> std::hex >> v && find_vehicle_model(v) && !has_model(p.favourites,v)) p.favourites.push_back(v); }
        else if (key == "autoload") { std::string f; if (row >> std::quoted(f) && valid_script_filename(f) && p.autoload.size()<8 && std::find(p.autoload.begin(),p.autoload.end(),f)==p.autoload.end()) p.autoload.push_back(f); }
    }
    return p;
}
inline void write_preferences(std::ostream& out, const Preferences& p) {
    out << "purple " << p.purple << '\n' << "notices " << p.notices << '\n' << "animation " << p.animation << '\n'
        << "closed_notices " << p.closed_notices << '\n' << "speedometer " << p.speedometer << '\n'
        << "custom_accent " << p.custom_accent << '\n' << "glow " << p.glow << '\n'
        << "accent " << p.accent[0] << ' ' << p.accent[1] << ' ' << p.accent[2] << '\n';
    out << std::setprecision(9);
    if (p.bookmark_valid && valid_bookmark(p.bookmark)) out << "bookmark " << p.bookmark[0] << ' ' << p.bookmark[1] << ' ' << p.bookmark[2] << '\n';
    for (auto key : p.favourites) if (find_vehicle_model(key)) out << "favourite " << std::hex << key << std::dec << '\n';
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
    std::ofstream out(file, std::ios::trunc);
    if (!out) return false;
    write_preferences(out,p);
    out.close();
    return bool(out);
}
} // namespace aurora

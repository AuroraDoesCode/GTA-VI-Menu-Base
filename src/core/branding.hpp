#pragma once
#include <filesystem>
#include <string>
#include <system_error>

namespace iv::branding {
inline constexpr char name[] = "Aurora IV";
inline constexpr char version[] = "0.3.10";
inline constexpr char scriptName[] = "AuroraIV";
enum class File { Preferences, Layout, Locations, Presets, Log };

inline const wchar_t* extension(File type) {
    switch (type) {
    case File::Preferences: return L".cfg";
    case File::Layout: return L".imgui.ini";
    case File::Locations: return L".locations";
    case File::Presets: return L".presets";
    case File::Log: return L".log";
    }
    return L"";
}
inline std::filesystem::path dataFile(const std::filesystem::path& root, File type) {
    return root / (std::wstring(L"AuroraIV") + extension(type));
}
// Retain legacy files untouched. Read an existing Aurora file first, even if
// invalid. Only fall back to the legacy path when the new path is missing.
inline std::filesystem::path readFile(const std::filesystem::path& root, File type) {
    auto preferred = dataFile(root,type);
    if(type==File::Log) return preferred;
    std::error_code ec;
    if(std::filesystem::exists(preferred,ec)||ec) return preferred;
    auto legacy = root / (std::wstring(L"IVStoryTrainer") + extension(type));
    if(std::filesystem::exists(legacy,ec)&&!ec) return legacy;
    return preferred;
}
}

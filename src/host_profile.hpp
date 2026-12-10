#pragma once
#include "game_identity.hpp"
#include "startup_config.hpp"

namespace aurora::host_profile {
struct Profile {
    GameTarget target;
    const wchar_t* directory;
    const wchar_t* window_class;
    const wchar_t* window_caption;
    bool composition_only;
};
constexpr Profile profile(GameTarget target) noexcept {
    switch (target) {
    case GameTarget::GtaVLegacy:
        return {target, L"AuroraVLegacy", L"AuroraVLegacy.Composition", L"Aurora V Legacy", true};
    case GameTarget::GtaVEnhanced:
        return {target, L"AuroraVEnhanced", L"AuroraVEnhanced.Composition", L"Aurora V Enhanced", true};
    case GameTarget::GtaVI:
        return {target, L"AuroraVI", L"AuroraVI.Composition", L"AuroraVI Composition", false};
    default:
        return {target, L"AuroraStandalone", L"AuroraStandalone.Composition", L"Aurora", true};
    }
}
constexpr bool equal_ascii(std::wstring_view a, std::wstring_view b) noexcept {
    if (a.size() != b.size()) return false;
    for (std::size_t i = 0; i < a.size(); ++i)
        if (startup_config::ascii_lower(a[i]) != startup_config::ascii_lower(b[i])) return false;
    return true;
}
constexpr bool matches_process(GameTarget target, std::wstring_view exe) noexcept {
    if (exe.empty()) return false;
    const bool legacy = equal_ascii(exe, L"GTA5.exe");
    const bool enhanced = equal_ascii(exe, L"GTA5_Enhanced.exe");
    switch (target) {
    case GameTarget::GtaVLegacy: return legacy;
    case GameTarget::GtaVEnhanced: return enhanced;
    // Preserve VI's flexible executable names, but never scan a known V process.
    case GameTarget::GtaVI: return !legacy && !enhanced;
    default: return false;
    }
}
constexpr bool matches_window(GameTarget target, std::wstring_view title) noexcept {
    switch (target) {
    case GameTarget::GtaVLegacy:
        return equal_ascii(title, L"Grand Theft Auto V") || equal_ascii(title, L"Grand Theft Auto V Legacy");
    case GameTarget::GtaVEnhanced:
        return equal_ascii(title, L"Grand Theft Auto V") || equal_ascii(title, L"Grand Theft Auto V Enhanced");
    case GameTarget::GtaVI: return startup_config::matches_game_title(title);
    default: return false;
    }
}
constexpr bool matches_host(GameTarget target, std::wstring_view exe, std::wstring_view title) noexcept {
    return matches_process(target, exe) && matches_window(target, title);
}
constexpr GameTarget detect_host(std::wstring_view exe, std::wstring_view title) noexcept {
    for (auto target : {GameTarget::GtaVLegacy, GameTarget::GtaVEnhanced, GameTarget::GtaVI})
        if (matches_host(target, exe, title)) return target;
    return GameTarget::Unknown;
}
} // namespace aurora::host_profile

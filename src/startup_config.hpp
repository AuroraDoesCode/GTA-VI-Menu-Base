#pragma once
#include <filesystem>
#include <fstream>
#include <string>
#include <string_view>
#include <system_error>

namespace aurora::startup_config {
// Match the stable ASCII title marker regardless of launcher branding or FPS suffix.
inline constexpr wchar_t ascii_lower(wchar_t c) noexcept {
    return c >= L'A' && c <= L'Z' ? static_cast<wchar_t>(c + (L'a' - L'A')) : c;
}
inline constexpr bool matches_game_title(std::wstring_view title) noexcept {
    constexpr std::wstring_view marker = L"americas |";
    if (title.size() < marker.size())
        return false;
    for (std::size_t i = 0; i <= title.size() - marker.size(); ++i) {
        std::size_t j = 0;
        while (j < marker.size() && ascii_lower(title[i + j]) == marker[j])
            ++j;
        if (j == marker.size())
            return true;
    }
    return false;
}
enum class Source { Default, Override, Invalid };
struct Setting {
    std::string_view value;
    Source source;
};
inline constexpr std::string_view default_renderer = "composition", default_game = "native-vehicle";

// A missing file means normal defaults; malformed/unreadable explicit files
// fail closed. All returned views refer to static literals, not stream buffers.
inline Setting read(const std::filesystem::path& path, bool renderer) {
    const auto fallback = renderer ? default_renderer : default_game;
    const std::string_view safe = renderer ? "observe" : "off";
    std::error_code ec;
    const bool exists = std::filesystem::exists(path, ec);
    if (ec)
        return {safe, Source::Invalid};
    if (!exists)
        return {fallback, Source::Default};
    std::ifstream f(path, std::ios::binary);
    std::string token, extra;
    if (!(f >> token))
        return {safe, Source::Invalid};
    if (token.starts_with("\xEF\xBB\xBF"))
        token.erase(0, 3);
    if ((f >> extra) || !f.eof() || f.bad())
        return {safe, Source::Invalid};
    if (renderer) {
        for (auto value :
             {"observe", "present", "capture", "attach", "label", "menu", "overlay", "composition"})
            if (token == value)
                return {value, Source::Override};
    } else {
        for (auto value : {"off", "discover", "native-readonly", "native-player", "native-vehicle"})
            if (token == value)
                return {value, Source::Override};
    }
    return {safe, Source::Invalid};
}
inline const char* source_name(Source source) noexcept {
    switch (source) {
    case Source::Default:
        return "built-in default (no file)";
    case Source::Override:
        return "optional file override";
    case Source::Invalid:
        return "invalid/unreadable override; safe fallback";
    }
    return "unknown";
}
} // namespace aurora::startup_config

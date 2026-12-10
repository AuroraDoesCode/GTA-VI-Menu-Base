#include "native_dictionary.hpp"
#include <charconv>
#include <cstdint>

namespace aurora::native_dictionary {
namespace {
// Source metadata only, not runtime mappings or addresses.
// Legacy: https://alloc8or.re/gta5/nativedb/ (archived generated Stand/natives.hpp)
// Enhanced: https://github.com/YimMenu/YimMenuV2/blob/enhanced/src/game/gta/invoker/natives_gen9.json
// VI: GTAVI-Native-Database-main.zip / natives.json (see README provenance).
#include "native_dictionary_data.inc"
constexpr char fold(char c) noexcept { return c >= 'a' && c <= 'z' ? static_cast<char>(c - 'a' + 'A') : c; }
bool contains(std::string_view value, std::string_view q) noexcept {
    if (q.size() > value.size()) return false;
    for (std::size_t i = 0; i <= value.size() - q.size(); ++i)
        if (equal(value.substr(i, q.size()), q)) return true;
    return false;
}
bool parse_hash(std::string_view input, std::uint64_t& value) noexcept {
    if (input.size() >= 2 && input[0] == '0' && fold(input[1]) == 'X') input.remove_prefix(2);
    if (input.empty() || input.size() > 16) return false;
    const auto r = std::from_chars(input.data(), input.data() + input.size(), value, 16);
    return r.ec == std::errc{} && r.ptr == input.data() + input.size();
}
}
std::span<const NativeEntry> entries(GameTarget target) noexcept {
    switch (target) {
        case GameTarget::GtaVLegacy: return legacy_entries;
        case GameTarget::GtaVEnhanced: return enhanced_entries;
        case GameTarget::GtaVI: return vi_entries;
        default: return {};
    }
}
const char* source(GameTarget target) noexcept {
    switch (target) {
        case GameTarget::GtaVLegacy: return "GTA V reference snapshot (2023-12-19)";
        case GameTarget::GtaVEnhanced: return "GTA V Gen9 reference snapshot (2026-11-26 archive)";
        case GameTarget::GtaVI: return "GTA VI reference snapshot (2026-12-06 archive)";
        default: return "No selected game dictionary";
    }
}
bool equal(std::string_view a, std::string_view b) noexcept {
    if (a.size() != b.size()) return false;
    for (std::size_t i = 0; i < a.size(); ++i) if (fold(a[i]) != fold(b[i])) return false;
    return true;
}
bool name_matches(const NativeEntry& e, std::string_view q) noexcept {
    auto sep = q.find("::");
    if (sep == q.npos) return equal(e.name, q);
    return equal(e.name_space, q.substr(0, sep)) && equal(e.name, q.substr(sep + 2));
}
bool hash_matches(const NativeEntry& e, std::string_view q) noexcept {
    std::uint64_t a = 0, b = 0;
    return e.hash && parse_hash(e.hash, a) && parse_hash(q, b) && a == b;
}
bool search_matches(const NativeEntry& e, std::string_view q) noexcept {
    return contains(e.name, q) || contains(e.name_space, q) || (e.hash && contains(e.hash, q)) || name_matches(e, q);
}
} // namespace aurora::native_dictionary

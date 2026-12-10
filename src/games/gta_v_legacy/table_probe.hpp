#pragma once
#include "games/gta_v_legacy/native_map.hpp"
#include "games/gta_v_legacy/validation_summary.hpp"
#include <array>
#include <iterator>
// Portable core of the provider's handler-table probe, so that acceptance rules are covered by tests without
// the game. The probe resolves handler addresses and classifies them; it never executes a handler.
namespace aurora::legacy {
enum class Probe { Ready, Unresolved };
struct ProbeReport {
    TableSummary table;
    ValidationSummary validation;
};
inline constexpr std::size_t allowed_count = std::size(native_mappings);
// Resolve the full crossmap through the game's lookup, classify every entry with `valid`, then require the
// whole allowlist to be valid with at most one shared handler (the Enhanced all-or-nothing rule).
template <class Valid> Probe probe_table(Resolver resolver, Valid valid, ProbeReport& report) noexcept {
    NativeTable::resolve(resolver);
    report.table = NativeTable::classify(valid);
    std::array<std::uint64_t, allowed_count> required{};
    for (std::size_t i = 0; i < allowed_count; ++i) {
        const auto index = allowed_native(native_mappings[i].original);
        required[i] = index ? NativeTable::entry(*index) : 0;
    }
    report.validation = summarize_validation(required, valid);
    return report.validation.ready() ? Probe::Ready : Probe::Unresolved;
}
} // namespace aurora::legacy

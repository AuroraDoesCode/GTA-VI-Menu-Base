#pragma once
#include "games/gta_v_legacy/native_map.hpp"
#include <cstddef>
#include <iterator>


namespace aurora::legacy {
enum class Probe { Ready, Unresolved };
struct ProbeReport {
    TableSummary table;
    // Informational: how many of the reference natives (native_map.hpp) resolved. Never gates readiness.
    std::size_t reference_usable = 0;
};
inline constexpr std::size_t reference_count = std::size(native_mappings);


// The table is ready once at least one handler is accepted. No particular native is required to resolve, and
// shared handlers are reported (TableSummary::shared) but tolerated, as many natives legitimately share one.
template <class Valid> Probe probe_table(Resolver resolver, Valid valid, ProbeReport& report) noexcept {
    NativeTable::resolve(resolver);
    report.table = NativeTable::classify(valid);
    report.reference_usable = reference_usable();
    return report.table.usable != 0 ? Probe::Ready : Probe::Unresolved;
}
}

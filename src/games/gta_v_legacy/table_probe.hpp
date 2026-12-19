#pragma once
#include "games/gta_v_legacy/native_map.hpp"
#include <cstddef>
#include <iterator>


namespace aurora::legacy {
enum class Probe { Ready, Unresolved };
struct ProbeReport {
    TableSummary table;

    std::size_t reference_usable = 0;
};
inline constexpr std::size_t reference_count = std::size(native_mappings);




template <class Valid> Probe probe_table(Resolver resolver, Valid valid, ProbeReport& report) noexcept {
    NativeTable::resolve(resolver);
    report.table = NativeTable::classify(valid);
    report.reference_usable = reference_usable();
    return report.table.usable != 0 ? Probe::Ready : Probe::Unresolved;
}
}

#pragma once
#include <cstddef>
namespace aurora::legacy {
struct ValidationSummary {
    std::size_t unique = 0, invalid = 0, duplicate = 0;
    constexpr bool ready() const noexcept { return invalid == 0 && duplicate <= 1 && unique != 0; }
};
// Diagnostics only: the all-or-nothing acceptance rule is the same as Enhanced. No raw handler values are logged.
template <class Range, class Valid> ValidationSummary summarize_validation(const Range& values, Valid valid) noexcept {
    ValidationSummary result;
    for (std::size_t i = 0; i < values.size(); ++i) {
        if (!valid(values[i])) { ++result.invalid; continue; }
        bool duplicate = false;
        for (std::size_t j = 0; j < i; ++j)
            if (values[i] == values[j]) { duplicate = true; break; }
        if (duplicate) ++result.duplicate; else ++result.unique;
    }
    return result;
}
} // namespace aurora::legacy

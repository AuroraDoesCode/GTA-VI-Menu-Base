#pragma once
#include <cstddef>
namespace aurora {
struct QueueChoice {
    std::size_t matches{};
    std::size_t index{};
    bool unique() const noexcept {
        return matches == 1;
    }
};


template <class Match> QueueChoice choose_queue(std::size_t count, bool overflow, Match match) {
    if (overflow)
        return {2, 0};
    QueueChoice choice{};
    for (std::size_t i = 0; i < count; ++i)
        if (match(i)) {
            choice.index = i;
            ++choice.matches;
        }
    return choice;
}

template <class Identity> bool all_buffers_share_queue(std::size_t count, Identity identity) {
    if (!count || count > 16)
        return false;
    auto first = identity(0);
    if (!first)
        return false;
    for (std::size_t i = 1; i < count; ++i)
        if (identity(i) != first)
            return false;
    return true;
}
}

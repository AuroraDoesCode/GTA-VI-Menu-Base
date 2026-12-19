#pragma once
#include <cstdint>

namespace aurora::vi_sampling {


struct Cadence {
    static constexpr std::uint64_t interval_ms = 250;
    std::uint64_t last_attempt{};
    std::int32_t last_frame{-1};
    bool due(std::uint64_t now) const noexcept {
        return now >= last_attempt && now - last_attempt >= interval_ms;
    }
    bool accept(std::uint64_t now, std::int32_t frame) noexcept {
        if (!due(now) || frame == last_frame) return false;
        last_attempt = now;
        last_frame = frame;
        return true;
    }
};
}

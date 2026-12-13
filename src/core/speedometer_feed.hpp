#pragma once
#include "core/game_api.hpp"
namespace aurora {
// Caller owns synchronization. Publication time and tick are independent of the full snapshot.
struct SpeedometerFeed {
    GameSnapshot value{};
    std::uint64_t stamp{}, sequence{};
    bool published{};
    void clear() noexcept { value = {}; stamp = 0; published = false; }
    void publish(GameSnapshot sample, std::uint64_t now) noexcept {
        sample.ticks = ++sequence;
        sample.sample_age_ms = 0;
        value = sample;
        stamp = now;
        published = true;
    }
    GameSnapshot read(std::uint64_t now) const noexcept {
        if (!published || now < stamp) return {};
        auto sample = value;
        sample.sample_age_ms = now - stamp;
        if (sample.sample_age_ms > 2000) sample.player_valid = false;
        return sample;
    }
};
struct SpeedometerFrameGate {
    std::int32_t last{};
    bool seen{};
    bool accept(std::int32_t frame) noexcept {
        if (seen && frame == last) return false;
        last = frame; seen = true; return true;
    }
};
} // namespace aurora

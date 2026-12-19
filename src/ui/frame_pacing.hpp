#pragma once
#include <chrono>
namespace aurora::ui {

constexpr std::chrono::milliseconds remaining_frame_sleep(std::chrono::steady_clock::duration elapsed) noexcept {
    using namespace std::chrono;
    constexpr auto budget = microseconds(16667);
    if (elapsed >= budget) return milliseconds(0);
    return duration_cast<milliseconds>(budget - elapsed);
}
}

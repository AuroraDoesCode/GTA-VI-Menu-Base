#pragma once
#include <chrono>
namespace aurora::ui {
// A total frame budget, rather than a fixed sleep after rendering/presentation.
constexpr std::chrono::milliseconds remaining_frame_sleep(std::chrono::steady_clock::duration elapsed) noexcept {
    using namespace std::chrono;
    constexpr auto budget = microseconds(16667);
    if (elapsed >= budget) return milliseconds(0);
    return duration_cast<milliseconds>(budget - elapsed);
}
}

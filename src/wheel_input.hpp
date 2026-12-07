#pragma once
#include <algorithm>
namespace aurora {
struct WheelDelta {
    float x{}, y{};
};
// Win32 wheel units are 120 per notch; preserve high-resolution deltas.
// Called only by the composition input thread.
class WheelInput {
    int x_ = 0, y_ = 0;

  public:
    void add(int delta, bool horizontal) noexcept {
        auto& axis = horizontal ? x_ : y_;
        axis = std::clamp(axis + std::clamp(delta, -12000, 12000), -12000, 12000);
    }
    WheelDelta take() noexcept {
        WheelDelta d{-x_ / 120.f, y_ / 120.f};
        clear();
        return d;
    }
    void clear() noexcept {
        x_ = y_ = 0;
    }
};
constexpr bool wheel_inside(int x, int y, int left, int top, int right, int bottom) noexcept {
    return x >= left && x < right && y >= top && y < bottom;
}
} // namespace aurora

#pragma once
#include <algorithm>
namespace aurora {
struct CompositionLayout {
    int x, y, w, h;
};
// Used for the composition HWND's input region. Keep the dashboard inside the
// game client and leave space at its edges; reject invalid client dimensions.
constexpr CompositionLayout composition_layout(int width, int height) noexcept {
    if (width < 640 || height < 360)
        return {};
    const int w = std::min(1240, width - 48), h = std::min(760, height - 48);
    return {width - w - 24, std::max(24, (height - h) / 2), w, h};
}
// Bottom-left display-only HUD; shared by renderer and HWND clipping.
constexpr CompositionLayout speedometer_layout(int width, int height) noexcept {
    if (width < 640 || height < 360) return {};
    return {24, height - 96, 260, 72};
}
} // namespace aurora

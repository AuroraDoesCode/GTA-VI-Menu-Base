#pragma once
#include <algorithm>
namespace aurora {
struct CompositionLayout {
    int x, y, w, h;
};


constexpr CompositionLayout composition_layout(int width, int height) noexcept {
    if (width < 640 || height < 360)
        return {};
    const int w = std::min(1240, width - 48), h = std::min(760, height - 48);
    return {width - w - 24, std::max(24, (height - h) / 2), w, h};
}

// Non-interactive closed-menu hint, sharing the renderer's client coordinates.
constexpr CompositionLayout menu_hint_layout(int width, int height) noexcept {
    if (width < 292 || height < 90) return {};
    return {12, 12, 220, 34};
}

constexpr CompositionLayout speedometer_layout(int width, int height) noexcept {
    if (width < 640 || height < 360) return {};
    return {width - 324, height - 172, 300, 148};
}
}

#pragma once
#include <algorithm>
#include "game_identity.hpp"
namespace aurora {
// Share the existing GTA V Player, Vehicles and World workspaces across editions.
constexpr bool uses_gta_v_gameplay_workspace(GameTarget target, int page) noexcept {
    return is_gta_v(target) && page >= 1 && page <= 3;
}
struct DashboardLayout {
    float left, right, width, header, footer, content_top, content_height;
};
constexpr DashboardLayout dashboard_layout(float width, float height, float rail) noexcept {
    const float left = rail + 16.f;
    const float right = width - 16.f;
    const float footer = height - 40.f;
    constexpr float content_top = 114.f;
    return {left, right, std::max(1.f, right - left), 57.f, footer,
            content_top, std::max(1.f, footer - content_top - 8.f)};
}
}

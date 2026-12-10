#pragma once
#include <algorithm>
#include <cstddef>

namespace aurora {
// Shared by the foreground draw list and the composition window clip region.
struct NotificationLayout {
    int x{}, y{}, width{}, height{}, gap{};
    std::size_t count{};
};
constexpr NotificationLayout notification_layout(int width, int height, std::size_t count) noexcept {
    constexpr int margin = 24, card_height = 84, gap = 9;
    if (width < 280 || height < 2 * margin + card_height || !count)
        return {};
    const int card_width = std::min(420, width - 2 * margin);
    const auto fit = static_cast<std::size_t>((height - 2 * margin + gap) / (card_height + gap));
    return {width - margin - card_width, margin, card_width, card_height, gap,
            std::min({count, fit, std::size_t{3}})};
}
} // namespace aurora

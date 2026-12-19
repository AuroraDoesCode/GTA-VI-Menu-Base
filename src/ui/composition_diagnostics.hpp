#pragma once
#include <algorithm>
#include <cstdint>
namespace aurora::ui {

struct CompositionDiagnostics {
    std::uint64_t frames{}, slow_frames{}, inactive_polls{}, focus_misses{}, hidden_targets{},
        minimised_targets{}, invalid_bounds{}, shows{}, hides_inactive{}, hides_empty{},
        region_updates{}, bounds_updates{}, resize_count{}, nonstandard_presents{}, frame_ready_waits{}, frame_ready_timeouts{};
    double max_draw_ms{}, max_render_ms{}, max_frame_ms{}, max_present_gap_ms{};
    std::uint32_t last_nonstandard_present{};
    void inactive(bool visible, bool iconic, bool foreground, bool bounds) noexcept {
        ++inactive_polls;
        if (!visible) ++hidden_targets;
        if (iconic) ++minimised_targets;
        if (!foreground) ++focus_misses;
        if (!bounds) ++invalid_bounds;
    }
    void presented(double draw_ms, double render_ms, double frame_ms, double gap_ms,
                   std::uint32_t status) noexcept {
        ++frames;
        if (gap_ms > 25.0 || frame_ms > 25.0) ++slow_frames;
        max_draw_ms = std::max(max_draw_ms, draw_ms);
        max_render_ms = std::max(max_render_ms, render_ms);
        max_frame_ms = std::max(max_frame_ms, frame_ms);
        max_present_gap_ms = std::max(max_present_gap_ms, gap_ms);
        if (status != 0) { ++nonstandard_presents; last_nonstandard_present = status; }
    }
};
}

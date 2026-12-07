#pragma once
#include <cstdint>
#include <cstddef>
namespace aurora {
// Observed legacy barriers are evidence of work on a backbuffer, not a DXGI
// ownership guarantee. No resource pointers or COM references are retained here.
struct BufferActivity {
    std::uint32_t touched{}, enter{}, write{}, exit{}, unsupported{};
    void merge(const BufferActivity& a) noexcept {
        touched |= a.touched;
        enter |= a.enter;
        write |= a.write;
        exit |= a.exit;
        unsupported |= a.unsupported;
    }
};
struct BackbufferEvidence {
    static constexpr unsigned required_frames = 12;
    std::uintptr_t queue{};
    BufferActivity pending{};
    std::uint32_t seen{};
    unsigned streak{};
    bool conflict{}, unsupported{};
    void submit(std::uintptr_t id, const BufferActivity& a) noexcept {
        if (!a.touched)
            return;
        if (!id || (queue && queue != id))
            conflict = true;
        if (!queue)
            queue = id;
        if (a.unsupported)
            unsupported = true;
        pending.merge(a);
    }
    std::uintptr_t present(unsigned index, unsigned count) noexcept {
        const auto a = pending;
        pending = {};
        if (!count || count > 16 || index >= count || conflict || unsupported || !queue) {
            streak = 0;
            seen = 0;
            return 0;
        }
        const auto bit = std::uint32_t{1} << index;
        if (!(a.enter & bit) || !(a.write & bit) || !(a.exit & bit)) {
            streak = 0;
            seen = 0;
            return 0;
        }
        if (streak < required_frames)
            ++streak;
        seen |= bit;
        const auto all = (std::uint32_t{1} << count) - 1;
        return streak >= required_frames && seen == all ? queue : 0;
    }
};
} // namespace aurora

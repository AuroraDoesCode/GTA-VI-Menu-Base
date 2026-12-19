#pragma once
#include "vehicle_actions.hpp"
#include <algorithm>
#include <cstdint>
#include <span>

namespace aurora::native::tracker {
enum class Presence : int { Unknown = -1, Clear = 0, Fitted = 1 };
struct Observation {
    Presence presence = Presence::Unknown;
    std::uint32_t item = 0;
};
inline bool known_item(std::uint32_t item) noexcept {
    return std::find(std::begin(tracker_items), std::end(tracker_items), item) != std::end(tracker_items);
}

inline Observation observe(bool slot_read, std::uint32_t slot_item,
                           std::span<const std::uint32_t> items = {}) noexcept {
    if (slot_read && known_item(slot_item)) return {Presence::Fitted, slot_item};
    for (auto item : items) if (known_item(item)) return {Presence::Fitted, item};
    if (slot_read && slot_item == 0) return {Presence::Clear, 0};

    return {Presence::Unknown, slot_read ? slot_item : 0};
}

enum class Result { Idle, Working, Clear, StillFitted, Unconfirmed, Fault, Cancelled };
struct Watch {
    Result result = Result::Idle;
    std::uint64_t born = 0, due = 0, clear_since = 0;
    unsigned attempts = 0, clear_reads = 0;
    bool clear_seen = false, fallback_tried = false, allow_fallback = false;

    void start(std::uint64_t now, bool spawned) noexcept {
        *this = {};
        result = Result::Working;
        born = now;
        due = now + (spawned ? 250 : 0);
        allow_fallback = spawned;
    }
    bool active() const noexcept { return result == Result::Working; }
    bool ready(std::uint64_t now) const noexcept { return active() && now >= due; }



    template<class Remove, class Fallback>
    void tick(std::uint64_t now, Observation observed, Remove&& remove, Fallback&& fallback) noexcept {
        if (!ready(now)) return;
        if (now - born > 12000) {
            result = observed.presence == Presence::Fitted ? Result::StillFitted : Result::Unconfirmed;
            return;
        }
        if (observed.presence == Presence::Clear) {
            if (!clear_seen) { clear_seen = true; clear_since = now; clear_reads = 0; }
            ++clear_reads;
            if (now - clear_since >= 5000 && clear_reads >= 3) { result = Result::Clear; return; }
            if (now - born >= 12000) { result = Result::Unconfirmed; return; }
            due = now < clear_since + 5000 ? std::min(now + 1500, clear_since + 5000) : now + 500;
            return;
        }
        clear_seen = false;
        clear_reads = 0;
        if (now - born >= 12000 || (attempts >= 4 && now - born >= 5000)) {
            result = observed.presence == Presence::Fitted ? Result::StillFitted : Result::Unconfirmed;
            return;
        }
        if (allow_fallback && !fallback_tried && attempts >= 2 && observed.presence == Presence::Fitted) {
            fallback_tried = true;
            if (fallback()) { due = now + 500; return; }

        }
        if (attempts < 4) {
            ++attempts;
            if (!remove()) { result = Result::Fault; return; }
        }
        due = now + 500;
    }
};
}

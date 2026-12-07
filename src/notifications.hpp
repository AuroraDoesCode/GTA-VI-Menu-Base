#pragma once
#include <algorithm>
#include <chrono>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>
#include <utility>

namespace aurora {
enum class NoticeTone { Info, Success, Warning, Error };

// Owned and consumed by the UI/Lua thread. No engine calls or global hooks.
class Notifications {
  public:
    using Clock = std::chrono::steady_clock;
    using Time = Clock::time_point;
    static constexpr auto lifetime = std::chrono::milliseconds(4200);
    struct Notice {
        std::string message;
        NoticeTone tone;
        Time start;
        bool preview;
    };
    static std::string clean(std::string_view input) {
        std::string out;
        // Remove formatting tokens and flatten control characters; preserve UTF-8 bytes.
        for (unsigned char c : input.substr(0, 4096)) {
            if (c == '~') continue;
            out += c < 32 || c == 127 ? ' ' : static_cast<char>(c);
        }
        const auto first = out.find_first_not_of(' ');
        if (first == std::string::npos) return "An unexpected error occurred";
        out = out.substr(first, out.find_last_not_of(' ') - first + 1);
        if (out.size() > 140) {
            std::size_t end = 137;
            while (end && (static_cast<unsigned char>(out[end]) & 0xc0) == 0x80) --end;
            out.resize(end);
            out += "...";
        }
        return out;
    }
    void expire(Time now = Clock::now()) {
        std::erase_if(items_, [now](const Notice& n) { return now - n.start >= lifetime; });
    }
    bool push(std::string_view message, NoticeTone tone = NoticeTone::Info,
              bool preview = false, Time now = Clock::now()) {
        expire(now);
        auto cleaned = clean(message);
        if (!preview && !items_.empty()) {
            const auto& last = items_.back();
            if (last.message == cleaned && now - last.start < std::chrono::milliseconds(500)) return false;
        }
        if (preview) std::erase_if(items_, [](const Notice& n) { return n.preview; });
        if (items_.size() == 3) items_.erase(items_.begin());
        items_.push_back({std::move(cleaned), tone, now, preview});
        return true;
    }
    void clear() { items_.clear(); }
    const std::vector<Notice>& items() const { return items_; }
    static float progress(const Notice& n, Time now) {
        return std::clamp(1.f - std::chrono::duration<float>(now - n.start).count() / 4.2f, 0.f, 1.f);
    }
    static float opacity(const Notice& n, Time now, bool animate) {
        if (!animate) return 1.f;
        float age = std::chrono::duration<float, std::milli>(now - n.start).count();
        float alpha = std::clamp(std::min(age / 180.f, (4200.f - age) / 350.f), 0.f, 1.f);
        return n.preview ? std::max(.88f, alpha) : alpha;
    }
  private:
    std::vector<Notice> items_;
};
} // namespace aurora

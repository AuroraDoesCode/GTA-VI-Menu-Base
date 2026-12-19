#pragma once







#include "games/rdr2/entry.hpp"
#include "games/rdr2/native_gameplay_adapter.hpp"
#include "games/rdr2/live/locate.hpp"
#include <chrono>

namespace aurora::rdr2::live {

class Driver {
  public:
    static constexpr unsigned wait_every_frames = 30, max_bind_attempts = 20;
    static constexpr std::chrono::milliseconds tick_period{100};
    using Clock = std::chrono::steady_clock;

    Driver(const Memory& memory, const Located& located, const typed::Resolver& resolver, SessionProbe probe,
           void (*log)(const char*) noexcept = nullptr) noexcept
        : memory_(memory), located_(located), resolver_(resolver), probe_(probe), log_(log) {}

    bool bound() const noexcept { return bound_; }
    bool gave_up() const noexcept { return gave_up_; }
    unsigned attempts() const noexcept { return attempts_; }

    void restart() noexcept { bound_ = gave_up_ = false; frames_ = attempts_ = 0; last_tick_ = {}; }




    template <class RunAs> void frame(Clock::time_point now, RunAs&& run_as) noexcept {
        if (gave_up_) return;
        ++frames_;
        if (bound_) {
            if (now - last_tick_ < tick_period) return;
            last_tick_ = now;
        } else if (frames_ % wait_every_frames != 0) {
            return;
        }
        const auto startup = find_thread(memory_, located_, hash_startup);
        if (!startup) return;
        run_as(startup, [this] { step(); });
    }

  private:
    void step() noexcept {
        if (bound_) { tick_rdr2_native_provider(); return; }
        if (!typed::NativeTable::registration_complete(resolver_)) return;
        if (bind_rdr2_native_provider(resolver_, probe_)) {
            bound_ = true;
            note("RDR2 live provider: native table bound on the game script thread");
        } else if (++attempts_ >= max_bind_attempts) {
            gave_up_ = true;
            note("RDR2 live provider: session validated but binding repeatedly refused (required natives missing?); provider left off");
        }
    }
    void note(const char* text) const noexcept { if (log_) log_(text); }

    const Memory& memory_;
    Located located_;
    typed::Resolver resolver_;
    SessionProbe probe_;
    void (*log_)(const char*) noexcept;
    bool bound_ = false, gave_up_ = false;
    unsigned frames_ = 0, attempts_ = 0;
    Clock::time_point last_tick_{};
};
}

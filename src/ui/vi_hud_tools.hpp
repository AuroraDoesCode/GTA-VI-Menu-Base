#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <array>
#include "core/game_api.hpp"
#include "ui/composition_layout.hpp"
namespace aurora::ui {
inline constexpr const char* speed_units[]{"km/h", "mph", "m/s"};
inline float display_speed(float metres_per_second, int unit) noexcept {
    return metres_per_second * (unit == 1 ? 2.236936f : unit == 2 ? 1.f : 3.6f);
}
// Display-only grace period; never treat retained readings as fresh telemetry.
struct SpeedometerState {
    static constexpr double grace_seconds = 1.5;
    static constexpr double exit_seconds = .25;
    GameTarget target = GameTarget::Unknown;
    double last_good{}, exit_since = -1.;
    float speed{};
    bool visible{}, stale{};
    void reset() noexcept { *this = {}; }
    void observe(const GameSnapshot& s, GameTarget game, double now, bool enabled) noexcept {
        if (!enabled || !std::isfinite(now)) { reset(); return; }
        if (target != game || (visible && now < last_good)) { reset(); target = game; }
        const bool fresh = game != GameTarget::GtaVI || s.sample_age_ms <= 500;
        if (fresh && s.player_valid && s.vehicle_valid && s.in_vehicle &&
            std::isfinite(s.vehicle_speed) && s.vehicle_speed >= 0.f) {
            speed = s.vehicle_speed;
            // Repeated overlay frames must not extend the life of an old game reading.
            last_good = game == GameTarget::GtaVI ? now - double(s.sample_age_ms) / 1000. : now;
            exit_since = -1.;
            visible = true; stale = false; return;
        }
        if (!visible) return;
        stale = true;
        if (fresh && s.player_valid && !s.in_vehicle) {
            if (exit_since < 0.) exit_since = now;
            if (now - exit_since >= exit_seconds) { reset(); return; }
        } else exit_since = -1.;
        if (now - last_good >= grace_seconds) reset();
    }
};
// Observe already published snapshots only; repeated UI frames are not new samples.
// This is a lower bound on publication rate when the UI misses intermediate ticks.
struct SpeedTelemetryMonitor {
    GameTarget target = GameTarget::Unknown;
    std::uint64_t last_tick{}, age_ms{};
    double window_start{}, last_time{};
    unsigned observations{};
    double hz{};
    bool active{}, measured{}, age_known{}, valid{};
    void reset() noexcept { *this = {}; }
    void observe(const GameSnapshot& s, GameTarget game, double now) noexcept {
        if (!std::isfinite(now)) { reset(); return; }
        if (target != game || (active && now < last_time) || (last_tick && s.ticks < last_tick)) {
            reset(); target = game;
        }
        age_known = s.ticks != 0 && (game == GameTarget::GtaVI || game == GameTarget::GtaVEnhanced);
        age_ms = s.sample_age_ms;
        valid = s.player_valid && s.vehicle_valid && s.in_vehicle &&
            std::isfinite(s.vehicle_speed) && s.vehicle_speed >= 0.f && (!age_known || age_ms <= 500);
        if (!age_known) { active = measured = false; last_tick = 0; hz = 0.; observations = 0; return; }
        if (!active) { active = true; window_start = now; last_tick = s.ticks; }
        else if (s.ticks != last_tick) {
            last_tick = s.ticks;
            if (valid) ++observations;
        }
        last_time = now;
        const double elapsed = now - window_start;
        if (elapsed >= 1.) {
            hz = observations / elapsed; measured = true;
            observations = 0; window_start = now;
        }
    }
};
// Estimate distance from successive displayed speed samples. Never bridge missing samples.
struct Journey {
    double distance_m{}, seconds{};
    float peak_mps{}, previous_speed{};
    std::uint64_t low{}, high{}, model{};
    bool tracking{};
    void reset() noexcept { *this = {}; }
    void observe(const GameSnapshot& s, float dt) noexcept {
        if (!s.player_valid || !s.vehicle_valid || !s.in_vehicle || s.sample_age_ms > 500 ||
            !std::isfinite(s.vehicle_speed) || s.vehicle_speed < 0.f) { tracking = false; return; }
        if (!tracking || low != s.vehicle_low || high != s.vehicle_high || model != s.vehicle_model) {
            // Pause on leaving the vehicle; a different vehicle begins a new journey.
            if (low != s.vehicle_low || high != s.vehicle_high || model != s.vehicle_model) reset();
            low=s.vehicle_low; high=s.vehicle_high; model=s.vehicle_model;
            tracking=true; previous_speed=s.vehicle_speed;
            peak_mps=std::max(peak_mps,s.vehicle_speed); return;
        }
        if (std::isfinite(dt) && dt > 0.f && dt <= .5f) {
            distance_m += (double(previous_speed)+s.vehicle_speed)*.5*dt;
            seconds += dt;
        }
        previous_speed=s.vehicle_speed;
        peak_mps=std::max(peak_mps,s.vehicle_speed);
    }
    float average_mps() const noexcept { return seconds>0 ? float(distance_m/seconds) : 0.f; }
};
struct FrameHistory {
    std::array<float,120> samples{};
    std::size_t next{}, count{};
    void push(float dt) noexcept {
        if (!std::isfinite(dt) || dt <= 0.f || dt > 1.f) return;
        samples[next]=dt*1000.f; next=(next+1)%samples.size(); count=std::min(count+1,samples.size());
    }
    float average_ms() const noexcept {
        if (!count) return 0.f;
        float sum=0; for (std::size_t i=0;i<count;++i) sum+=samples[i]; return sum/float(count);
    }
    float fps() const noexcept { const float ms=average_ms(); return ms>0 ? 1000.f/ms : 0.f; }
};
constexpr CompositionLayout visual_layout(int width,int height,int slot) noexcept {
    if (width<640 || height<360) return {};
    switch(slot) {
    case 0: return {24,80,260,82}; // player information below menu hint
    case 1: return {24,174,260,64}; // overlay performance (not game FPS)
    case 2: return {width/2-24,height/2-24,49,49}; // custom crosshair
    default: return {};
    }
}
} // namespace aurora::ui

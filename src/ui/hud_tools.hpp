#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <array>
#include "core/game_api.hpp"
#include "core/speedometer_feed.hpp"
#include "ui/composition_layout.hpp"
namespace aurora::ui {
inline constexpr const char* speed_units[]{"km/h", "mph", "m/s"};
inline float display_speed(float metres_per_second, int unit) noexcept {
    return metres_per_second * (unit == 1 ? 2.236936f : unit == 2 ? 1.f : 3.6f);
}

struct SpeedometerState {
    static constexpr double grace_seconds = 1.5;
    static constexpr double exit_seconds = .25;
    static constexpr double vi_grace_seconds = 3.;
    static constexpr double vi_exit_seconds = .65;
    GameTarget target = GameTarget::Unknown;
    double last_good{}, exit_since = -1., last_exit_sample = -1.;
    std::uint64_t last_good_tick{}, last_exit_tick{};
    unsigned exit_samples{};
    float speed{},fuel_fraction=-1.f;
    bool visible{}, stale{};
    const char* reason = "Waiting for vehicle data";
    const char* last_interruption = "None", *last_hide = "None";
    void reset() noexcept { *this = {}; }
    void clear_exit() noexcept {
        exit_since = last_exit_sample = -1.;
        last_exit_tick = 0; exit_samples = 0;
    }
    void hide(const char* why) noexcept {
        const auto game = target;
        const auto interruption = last_interruption;
        reset(); target = game; reason = why;
        last_interruption = interruption; last_hide = why;
    }
    void observe(const GameSnapshot& s, GameTarget game, double now, bool enabled) noexcept {
        if (!enabled || !std::isfinite(now)) { reset(); reason = "Disabled or unavailable"; return; }
        if (target != game || (visible && now < last_good)) { reset(); target = game; }
        const bool vi = game == GameTarget::GtaVI;
        const bool fresh = s.sample_age_ms <= 500 && (!vi || s.ticks != 0);
        const double sample_time = now - double(s.sample_age_ms) / 1000.;
        if (fresh && s.player_valid && s.vehicle_valid && s.in_vehicle &&
            std::isfinite(s.vehicle_speed) && s.vehicle_speed >= 0.f) {
            speed = s.vehicle_speed;
            fuel_fraction=valid_fuel_fraction(s.vehicle_fuel_fraction)?s.vehicle_fuel_fraction:-1.f;

            if (!vi || !visible || s.ticks != last_good_tick) last_good = sample_time;
            last_good_tick = s.ticks;
            clear_exit();
            visible = true; stale = false; reason = "Valid vehicle speed"; return;
        }
        reason = !s.ticks && vi ? "No dedicated speed sample" : !fresh ? "Speed sample expired" :
            !s.player_valid ? "Player sample unavailable" : !s.in_vehicle ? "Awaiting confirmed vehicle exit" :
            !s.vehicle_valid ? "Vehicle sample unavailable" : "Invalid speed reading";
        fuel_fraction=-1.f;
        if (!visible) return;
        last_interruption = reason;
        stale = true;
        if (fresh && s.player_valid && !s.in_vehicle) {
            if (vi) {


                if (s.ticks != last_exit_tick) {
                    if (last_exit_sample < 0. || sample_time < last_exit_sample ||
                        sample_time - last_exit_sample > .5 || s.ticks < last_exit_tick) clear_exit();
                    if (exit_samples == 0) exit_since = sample_time;
                    ++exit_samples; last_exit_tick = s.ticks; last_exit_sample = sample_time;
                    if (exit_samples >= 3 && sample_time - exit_since >= vi_exit_seconds) {
                        hide("Confirmed vehicle exit"); return;
                    }
                }
            } else {
                if (exit_since < 0.) exit_since = now;
                if (now - exit_since >= exit_seconds) { hide("Confirmed vehicle exit"); return; }
            }
        } else clear_exit();
        if (now - last_good >= (vi ? vi_grace_seconds : grace_seconds))
            hide("Display hold expired");
    }
};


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
        age_known = s.ticks != 0 && (game == GameTarget::GtaVI || game == GameTarget::GtaVEnhanced || game == GameTarget::GtaVLegacy);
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

struct Journey {
    double distance_m{}, seconds{};
    float peak_mps{}, previous_speed{};
    std::uint64_t low{}, high{}, model{};
    bool tracking{};
    bool published_seen{}, dedicated_source{};
    std::uint64_t published_tick{};
    double published_time{};
    void reset() noexcept { *this = {}; }
    void observe(const GameSnapshot& s, float dt) noexcept {
        if (!s.player_valid || !s.vehicle_valid || !s.in_vehicle || s.sample_age_ms > 500 ||
            !std::isfinite(s.vehicle_speed) || s.vehicle_speed < 0.f) { tracking = false; return; }
        if (!tracking || low != s.vehicle_low || high != s.vehicle_high || model != s.vehicle_model) {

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


    void observe_published(const GameSnapshot& s, double now, bool dedicated) noexcept {
        if (!s.ticks || !s.player_valid || !s.vehicle_valid || !s.in_vehicle ||
            s.sample_age_ms > 500 || !std::isfinite(now) || !std::isfinite(s.vehicle_speed) ||
            s.vehicle_speed < 0.f || (!s.vehicle_low && !s.vehicle_high)) {
            tracking = false; published_seen = false; return;
        }
        const double time = now - double(s.sample_age_ms)/1000.;
        const bool different = low != s.vehicle_low || high != s.vehicle_high ||
            (model && s.vehicle_model && model != s.vehicle_model);
        if (different) reset();
        if (published_seen && dedicated_source == dedicated && s.ticks == published_tick) return;
        if (tracking && published_seen && dedicated_source == dedicated && s.ticks > published_tick) {
            const double dt = time - published_time;
            if (dt > 0. && dt <= .5) {
                distance_m += (double(previous_speed)+s.vehicle_speed)*.5*dt;
                seconds += dt;
            }
        }
        low=s.vehicle_low; high=s.vehicle_high;
        if (s.vehicle_model) model=s.vehicle_model;
        tracking=true; published_seen=true; dedicated_source=dedicated;
        published_tick=s.ticks; published_time=time; previous_speed=s.vehicle_speed;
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
    case 0: return {24,80,260,82};
    case 1: return {24,174,260,64};
    case 2: return {width/2-24,height/2-24,49,49};
    default: return {};
    }
}
}

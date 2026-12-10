#pragma once
#include "games/gta_v_enhanced/backend.hpp"
#include "game_api.hpp"
#include <array>
#include <chrono>
#include <mutex>
#include <string_view>

namespace aurora::legacy {
using Mode = enhanced::Mode;
using enhanced::parse_mode;

// GTA V Legacy uses the same public GTA V native hashes and action semantics as Enhanced,
// but dispatch is provided by the Legacy crossmap/invoker. Keep the application-facing
// backend independent of the edition-specific provider and call frame.
class Backend final : public GamePort {
    using Clock = std::chrono::steady_clock;
    struct Request {
        bool is_vehicle = false;
        PlayerAction player_action{};
        VehicleAction vehicle_action{};
        std::uint64_t ped = 0, vehicle_handle = 0, model = 0, vehicle_model = 0;
        std::int32_t player = -1;
        Clock::time_point time{};
    };

    mutable std::mutex mutex_;
    Mode mode_ = Mode::Off;
    bool attached_ = false, stopped_ = false;
    GameSnapshot state_{};
    std::int32_t player_ = -1;
    Clock::time_point sample_time_{};
    std::array<Request, 32> queue_{};
    std::size_t queue_size_ = 0;
    std::uint64_t ticks_ = 0, completed_ = 0, failed_ = 0, vehicle_completed_ = 0, vehicle_failed_ = 0;
    const char* action_status_ = "No Legacy action";
    const char* vehicle_status_ = "No Legacy vehicle action";

    void fail(bool vehicle, const char* reason) noexcept {
        if (vehicle) { ++vehicle_failed_; vehicle_status_ = reason; }
        else { ++failed_; action_status_ = reason; }
    }
    void discard(const char* reason) noexcept {
        for (std::size_t i = 0; i < queue_size_; ++i)
            fail(queue_[i].is_vehicle, reason);
        queue_size_ = 0;
    }
    bool fresh() const noexcept {
        return state_.player_valid && Clock::now() - sample_time_ <= std::chrono::milliseconds(500);
    }

  public:
    Backend() noexcept { state_.status = "Legacy native provider not installed; UI/SDK only"; }

    GameIdentity identity() const noexcept override {
        std::lock_guard lock(mutex_);
        return {GameTarget::GtaVLegacy, attached_ ? BackendKind::Native : BackendKind::Preview};
    }

    void start(bool attached, Mode mode, const char* reason = nullptr) noexcept {
        std::lock_guard lock(mutex_);
        if (stopped_) return;
        discard("Provider configuration reset");
        attached_ = attached;
        mode_ = attached ? mode : Mode::Off;
        state_ = {};
        player_ = -1;
        sample_time_ = {};
        state_.status = reason ? reason : !attached
            ? "Legacy native provider unavailable; UI/SDK only"
            : mode == Mode::Off ? "Legacy gameplay disabled by configuration"
                                : "Legacy: waiting for a validated story-script callback";
    }

    // Diagnostic-only publication while the provider resolves the table; this never enables native calls.
    void publish(const char* status, std::uint64_t usable_natives) noexcept {
        std::lock_guard lock(mutex_);
        if (stopped_) return;
        state_ = {};
        state_.status = status ? status : "Legacy diagnostic status unavailable";
        state_.native_count = usable_natives;
        player_ = -1;
        sample_time_ = {};
    }

    void waiting(const char* reason) noexcept {
        std::lock_guard lock(mutex_);
        if (stopped_ || mode_ == Mode::Off) return;
        discard("Provider waiting");
        state_ = {};
        state_.status = reason ? reason : "Legacy: waiting for native runtime";
        player_ = -1;
        sample_time_ = {};
    }

    void stop(const char* reason = "Legacy backend stopped by host") noexcept {
        std::lock_guard lock(mutex_);
        if (stopped_) return;
        stopped_ = true;
        attached_ = false;
        mode_ = Mode::Off;
        discard("Stopped before execution");
        state_ = {};
        state_.status = reason;
        player_ = -1;
        sample_time_ = {};
    }

    GameSnapshot snapshot() const noexcept override {
        std::lock_guard lock(mutex_);
        auto out = state_;
        if (out.player_valid && !fresh()) {
            out = {};
            out.status = "Legacy script sample stale";
        }
        if (sample_time_ != Clock::time_point{})
            out.sample_age_ms = static_cast<std::uint64_t>(
                std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now() - sample_time_).count());
        out.ticks = ticks_;
        out.action_completed = completed_;
        out.action_failed = failed_;
        out.vehicle_completed = vehicle_completed_;
        out.vehicle_failed = vehicle_failed_;
        out.action_status = action_status_;
        out.vehicle_status = vehicle_status_;
        return out;
    }

    StatsSnapshot stats_snapshot() const noexcept override {
        std::lock_guard lock(mutex_);
        StatsSnapshot out{};
        out.status = stopped_ ? "Legacy backend stopped" : "Stats backend unavailable on Legacy";
        return out;
    }

    bool request_mission_hash() noexcept override { return false; }
    bool request_stat(StatRequest) noexcept override { return false; }

    bool request_player_action(PlayerAction action) noexcept override {
        std::lock_guard lock(mutex_);
        if (stopped_ || !fresh() || !enhanced::valid(action, state_) || queue_size_ == queue_.size()) return false;
        queue_[queue_size_++] = {false, action, {}, state_.ped_low, 0, state_.model, 0, player_, Clock::now()};
        return true;
    }

    bool request_vehicle_action(VehicleAction action) noexcept override {
        std::lock_guard lock(mutex_);
        if (stopped_ || !fresh() || !enhanced::valid(action, state_) || queue_size_ == queue_.size()) return false;
        queue_[queue_size_++] = {true, {}, action, state_.ped_low, state_.vehicle_low, state_.model,
                                 state_.vehicle_model, player_, Clock::now()};
        return true;
    }

    // Called only from the verified game ScriptVM callback with a Legacy NativeInvoker::Scope active.
    // One sample and at most one queued action are processed per selected main_persistent VM tick.
    void tick(enhanced::NativePort& natives) noexcept {
        Mode mode;
        {
            std::lock_guard lock(mutex_);
            mode = mode_;
            if (stopped_ || !attached_ || mode == Mode::Off) return;
        }

        auto next = enhanced::sample(natives, mode);
        if (next.state.player_valid)
            next.state.status = next.state.writes_enabled ? "Legacy: offline player ready" : "Legacy: read-only player ready";
        else if (std::string_view(next.state.status) == "Online or session state unknown: gameplay blocked")
            next.state.status = "Legacy: online/session state unknown; gameplay blocked";
        else
            next.state.status = "Legacy: waiting for a valid offline story-mode player";

        Request request;
        bool run_request = false;
        {
            std::lock_guard lock(mutex_);
            if (mode_ != mode || stopped_) return;
            ++ticks_;
            if (!next.state.player_valid)
                discard("Offline player unavailable");
            else if (state_.ped_low != next.state.ped_low || state_.model != next.state.model || player_ != next.player)
                discard("Player identity changed");

            if (queue_size_) {
                request = queue_[0];
                for (std::size_t i = 1; i < queue_size_; ++i) queue_[i - 1] = queue_[i];
                --queue_size_;
                run_request = Clock::now() - request.time <= std::chrono::milliseconds(500) &&
                    request.ped == next.state.ped_low && request.model == next.state.model && request.player == next.player &&
                    (!request.is_vehicle || (request.vehicle_handle == next.state.vehicle_low &&
                     request.vehicle_model == next.state.vehicle_model));
                if (!run_request) fail(request.is_vehicle, "Expired or changed target");
            }
            state_ = next.state;
            player_ = next.player;
            sample_time_ = Clock::now();
        }

        if (!run_request) return;
        std::lock_guard lock(mutex_);
        if (stopped_ || mode_ != mode) { fail(request.is_vehicle, "Stopped before dispatch"); return; }
        const bool success = request.is_vehicle
            ? enhanced::execute(natives, request.vehicle_action, next)
            : enhanced::execute(natives, request.player_action, next);
        if (success) {
            if (request.is_vehicle) { ++vehicle_completed_; vehicle_status_ = "Legacy vehicle readback matched"; }
            else { ++completed_; action_status_ = "Legacy action readback matched"; }
        } else {
            fail(request.is_vehicle, "Action refused or readback not matched");
        }
    }
};
} // namespace aurora::legacy

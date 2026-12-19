#pragma once
#include "core/game_api.hpp"
#include "games/rdr2/gameplay_adapter.hpp"
#include <chrono>
#include <cmath>
#include <memory>
#include <mutex>
#include <optional>
#include <utility>

namespace aurora::rdr2 {
using Clock = std::chrono::steady_clock;
using Now = Clock::time_point (*)() noexcept;
struct BackendView {
    bool attached = false, fresh = false;
    Sample sample{};
    Capabilities capabilities{};
    Result result = Result::None;
    bool pending = false;
    NativeCounts natives{};
};
inline const char* result_label(Result r) noexcept {
    switch (r) {
    case Result::Queued: return "Request queued";
    case Result::Rejected: return "Request rejected";
    case Result::Cancelled: return "Request cancelled: session or target changed";
    case Result::Failed: return "Action failed";
    case Result::Returned: return "Action returned; effect not verified";
    case Result::Confirmed: return "Action confirmed successful";
    default: return "No action";
    }
}
class Backend final : public GamePort {
    enum class Mode { Stopped, Preview, CompositionUi };
    struct Pending { Request request; std::uint64_t player, mount; Clock::time_point queued; };
    mutable std::mutex mutex_;
    Mode mode_ = Mode::Stopped;
    std::shared_ptr<GameplayAdapter> adapter_;
    Sample sample_{};
    Capabilities capabilities_{};
    NativeCounts natives_{};
    std::optional<Pending> pending_;
    Result result_ = Result::None;
    Now now_;
    Clock::time_point time_{};
    bool sampled_ = false;
    std::uint64_t ticks_ = 0, completed_ = 0, failed_ = 0;
    static bool valid_clock(WorldClock c) noexcept { return c.hour >= 0 && c.hour < 24 && c.minute >= 0 && c.minute < 60; }
    static bool valid_vitals(Vitals v) noexcept { return v.max_health > 0 && v.health >= 0 && v.health <= v.max_health; }
    static void validate_percent(std::optional<float>& value) noexcept {
        if (value && (!std::isfinite(*value) || *value < 0 || *value > 100)) value.reset();
    }
    static void validate_vitals(Vitals& v) noexcept { validate_percent(v.stamina); validate_percent(v.dead_eye); for(auto& c:v.cores)if(c<0||c>100)c=-1; for(auto& r:v.ranks)if(r<0||r>100)r=-1; }
    static Sample validated(Sample s) noexcept {
        if (s.clock && !valid_clock(*s.clock)) s.clock.reset();
        if (s.player) {
            auto& p = *s.player;
            if (!p.id || !valid_vitals(p.vitals) || !std::isfinite(p.x) || !std::isfinite(p.y) || !std::isfinite(p.z) || !std::isfinite(p.heading)) s.player.reset();
            else {
                validate_vitals(p.vitals);
                if (p.mount && (!p.mount->id || !valid_vitals(p.mount->vitals))) p.mount.reset();
                if (p.mount) validate_vitals(p.mount->vitals);
            }
        }
        return s;
    }
    bool fresh_unlocked() const noexcept {
        return adapter_ && sampled_ && now_() >= time_ && now_() - time_ <= std::chrono::milliseconds(500);
    }
    bool ready_unlocked() const noexcept { return fresh_unlocked() && sample_.player.has_value(); }
    bool permitted_unlocked(Request r) const noexcept {
        if (!ready_unlocked()) return false;
        const auto& p = *sample_.player;
        switch (r.operation) {
        case Operation::OutfitPreset:return capabilities_.outfit_presets&&p.on_foot&&p.vitals.health>0&&r.model&&p.model==r.model&&r.amount>=0&&r.amount<p.outfit_count;
        case Operation::CharacterScale:return capabilities_.character_scale&&p.on_foot&&p.vitals.health>0&&r.model&&p.model==r.model&&std::isfinite(r.value)&&r.value>=.75f&&r.value<=1.25f;
        case Operation::RestoreHealth: return capabilities_.restore_health;
        case Operation::Teleport:return capabilities_.teleport&&p.on_foot&&valid_position(r.position);
        case Operation::SetCurrentAmmo:return capabilities_.ammo_write&&r.weapon&&p.weapon==r.weapon&&r.amount>=0&&r.amount<=p.max_ammo;
        case Operation::RestoreMountHealthCore:return capabilities_.mount_cores&&p.mount&&p.mount->vitals.cores[0]>=0;
        case Operation::RestoreMountStaminaCore:return capabilities_.mount_cores&&p.mount&&p.mount->vitals.cores[1]>=0;
        case Operation::SetStoryCash:return capabilities_.cash_write&&sample_.cash_cents&&r.amount>=0&&r.amount<=2000000000;
        case Operation::SetAttributeRank:return capabilities_.rank_write&&r.slot>=0&&r.slot<3&&r.amount>=1&&r.amount<=p.vitals.max_ranks[r.slot]&&p.vitals.base_ranks[r.slot]>=0;
        case Operation::RestoreHealthCore: return capabilities_.cores&&p.vitals.cores[0]>=0;
        case Operation::RestoreStaminaCore: return capabilities_.cores&&p.vitals.cores[1]>=0;
        case Operation::RestoreDeadEyeCore: return capabilities_.cores&&p.vitals.cores[2]>=0;
        case Operation::RestoreStamina: return capabilities_.restore_stamina && p.vitals.stamina.has_value();
        case Operation::RestoreDeadEye: return capabilities_.restore_dead_eye && p.vitals.dead_eye.has_value();
        case Operation::RestoreMountHealth: return capabilities_.restore_mount_health && p.mount.has_value();
        case Operation::RestoreMountStamina: return capabilities_.restore_mount_stamina && p.mount && p.mount->vitals.stamina.has_value();
        case Operation::SetClock: return capabilities_.set_clock && sample_.clock && valid_clock(r.clock);
        case Operation::HealthPercent: return capabilities_.health_percent && std::isfinite(r.value) && r.value >= 1 && r.value <= 100;
        case Operation::Heading: return capabilities_.heading && std::isfinite(r.value) && r.value >= 0 && r.value <= 360;
        case Operation::Visibility: return capabilities_.visibility && p.visible.has_value();
        case Operation::Ragdoll: return capabilities_.ragdoll && p.ragdoll.has_value();
        case Operation::Clean: return capabilities_.clean;
        case Operation::God: return capabilities_.god && p.invincible.has_value();
        case Operation::PauseClock: return capabilities_.pause_clock;
        case Operation::TimeScale: return capabilities_.time_scale && std::isfinite(r.value) && r.value >= .1f && r.value <= 1.f;
        }
        return false;
    }
    static bool mount_operation(Operation op) noexcept { return op == Operation::RestoreMountHealth || op == Operation::RestoreMountStamina || op == Operation::RestoreMountHealthCore || op == Operation::RestoreMountStaminaCore; }
    void reset_unlocked() noexcept {
        adapter_.reset(); sample_ = {}; capabilities_ = {}; natives_ = {}; pending_.reset(); sampled_ = false;
        result_ = Result::None; ticks_ = completed_ = failed_ = 0;
    }
public:
    explicit Backend(Now now = &Clock::now) noexcept : now_(now ? now : &Clock::now) {}
    void start(bool composition_ui = false) noexcept {
        std::lock_guard lock(mutex_);
        const auto mode = composition_ui ? Mode::CompositionUi : Mode::Preview;
        if (mode_ != mode) { reset_unlocked(); mode_ = mode; }
    }
    void stop() noexcept { std::lock_guard lock(mutex_); reset_unlocked(); mode_ = Mode::Stopped; }
    bool started() const noexcept { std::lock_guard lock(mutex_); return mode_ != Mode::Stopped; }

    bool attach(std::shared_ptr<GameplayAdapter> adapter) noexcept {
        std::lock_guard lock(mutex_);
        if (mode_ != Mode::CompositionUi || !adapter || adapter_) return false;
        reset_unlocked(); adapter_ = std::move(adapter); return true;
    }
    void detach() noexcept { std::lock_guard lock(mutex_); reset_unlocked(); }


    void tick() noexcept {
        std::lock_guard lock(mutex_);
        if (mode_ != Mode::CompositionUi || !adapter_) return;
        natives_ = adapter_->native_counts(); capabilities_ = adapter_->capabilities(); sample_ = validated(adapter_->sample()); time_ = now_(); sampled_ = true; ++ticks_;
        if (!pending_) return;
        auto p = *pending_; pending_.reset();
        if (time_ < p.queued || time_ - p.queued > std::chrono::milliseconds(500) ||
            !permitted_unlocked(p.request) || sample_.player->id != p.player ||
            (mount_operation(p.request.operation) && (!sample_.player->mount || sample_.player->mount->id != p.mount))) {
            result_ = Result::Cancelled; ++failed_; return;
        }
        const auto result = adapter_->execute(p.request, p.player, p.mount);
        result_ = result == Result::Confirmed || result == Result::Returned || result == Result::Cancelled || result == Result::Rejected ? result : Result::Failed;
        if (result_ == Result::Confirmed || result_ == Result::Returned) ++completed_; else ++failed_;

    }
    bool request(Request request) noexcept {
        std::lock_guard lock(mutex_);
        if (pending_) return false;
        if (!permitted_unlocked(request)) { result_ = Result::Rejected; ++failed_; return false; }
        auto& player = *sample_.player;
        pending_ = Pending{request, player.id, mount_operation(request.operation) ? player.mount->id : 0, now_()};
        result_ = Result::Queued; return true;
    }
    BackendView view() const noexcept {
        std::lock_guard lock(mutex_);
        BackendView v{}; v.attached = !!adapter_; v.fresh = fresh_unlocked(); v.result = result_; v.pending = pending_.has_value(); v.natives = natives_;
        if (v.fresh) { v.sample = sample_; if (ready_unlocked()) v.capabilities = capabilities_; }
        return v;
    }
    GameIdentity identity() const noexcept override {
        std::lock_guard lock(mutex_);
        return {GameTarget::Rdr2, adapter_ ? BackendKind::Native : BackendKind::Preview, nullptr};
    }
    GameSnapshot snapshot() const noexcept override {
        std::lock_guard lock(mutex_);
        GameSnapshot s{};
        if (mode_ == Mode::Stopped) s.status = "RDR2 backend stopped";
        else if (!adapter_) s.status = mode_ == Mode::CompositionUi ? "RDR2 UI backend ready (composition; no gameplay adapter)" : "RDR2 backend ready (standalone preview; no gameplay adapter)";
        else if (!fresh_unlocked()) s.status = "RDR2 adapter waiting for fresh telemetry";
        else if (!ready_unlocked()) s.status = "Waiting for player";
        else s.status = "Player ready";
        s.action_status = adapter_ ? result_label(result_) : "RDR2 gameplay adapter unavailable";
        s.vehicle_status = "RDR2 uses dedicated mount controls"; s.weapon_status = "RDR2 weapon adapter unavailable";
        s.native_count = natives_.resolved;
        s.ticks = ticks_; s.action_completed = completed_; s.action_failed = failed_;
        if (sampled_ && now_() >= time_) s.sample_age_ms = static_cast<std::uint64_t>(std::chrono::duration_cast<std::chrono::milliseconds>(now_() - time_).count());
        if (ready_unlocked()) {
            auto& p = *sample_.player; s.player_valid = s.calls_enabled = true;
            s.writes_enabled = capabilities_.outfit_presets || capabilities_.character_scale || capabilities_.teleport || capabilities_.ammo_write || capabilities_.mount_cores || capabilities_.rank_write || capabilities_.cash_write || capabilities_.cores || capabilities_.restore_health || capabilities_.health_percent || capabilities_.heading || capabilities_.visibility || capabilities_.ragdoll || capabilities_.clean || capabilities_.god || capabilities_.pause_clock || capabilities_.time_scale || (capabilities_.set_clock && sample_.clock.has_value()) || capabilities_.restore_stamina || capabilities_.restore_dead_eye || (p.mount && (capabilities_.restore_mount_health || capabilities_.restore_mount_stamina));
            s.extras_valid = p.visible.has_value(); s.visible = p.visible.value_or(true);
            s.ragdoll_available = capabilities_.ragdoll && p.ragdoll.has_value();
            s.god_requested = p.invincible.value_or(false);
            s.model = p.model.value_or(0); s.frame = sample_.frame.value_or(0); s.timer_ms = sample_.timer_ms.value_or(0);
            s.stamina_percent=p.vitals.stamina.value_or(-1.f);s.stamina_write=capabilities_.restore_stamina&&p.vitals.stamina.has_value();
            s.ped_low = p.id; s.health = p.vitals.health; s.max_health = p.vitals.max_health; s.attribute_cores=p.vitals.cores; s.attribute_ranks=p.vitals.ranks; s.story_cash_cents=sample_.cash_cents.value_or(-1);s.story_cash_write=capabilities_.cash_write&&sample_.cash_cents.has_value();s.attribute_rank_write=capabilities_.rank_write;s.base_attribute_ranks=p.vitals.base_ranks;s.max_attribute_ranks=p.vitals.max_ranks; s.core_write=capabilities_.cores;
            s.current_weapon=p.weapon;s.current_ammo=p.ammo;s.current_ammo_write=capabilities_.ammo_write&&p.weapon&&p.max_ammo>=0;
            s.weapon_status=p.weapon?"Current weapon available":"No supported current weapon";
            s.x = p.x; s.y = p.y; s.z = p.z; s.heading = p.heading;
            if (sample_.clock) { s.clock_valid = true; s.clock_hour = sample_.clock->hour; s.clock_minute = sample_.clock->minute; }
        }
        return s;
    }
    bool request_player_action(PlayerAction action) noexcept override {
        switch (action.kind) {
        case ActionKind::RdrOutfitPreset:{Request r{Operation::OutfitPreset};r.model=action.target_hash;r.amount=action.amount;return request(r);}
        case ActionKind::RdrCharacterScale:{Request r{Operation::CharacterScale};r.model=action.target_hash;r.value=action.x;return request(r);}
        case ActionKind::Heal: return request({Operation::RestoreHealth});
        case ActionKind::Teleport:{Request r{Operation::Teleport};r.position={action.x,action.y,action.z};return request(r);}
        case ActionKind::SetCurrentAmmo:{if(!std::isfinite(action.x)||action.x<0||action.x>100000||std::floor(action.x)!=action.x)return false;Request r{Operation::SetCurrentAmmo};r.weapon=action.target_hash;r.amount=int(action.x);return request(r);}
        case ActionKind::RestoreStamina: return request({Operation::RestoreStamina});
        case ActionKind::SetStoryCash:{Request r{Operation::SetStoryCash};r.amount=action.amount;return request(r);}
        case ActionKind::SetAttributeRank:{if(!std::isfinite(action.x)||action.x<0||action.x>2||std::floor(action.x)!=action.x)return false;Request r{Operation::SetAttributeRank};r.slot=int(action.x);r.amount=action.amount;return request(r);}
        case ActionKind::RestoreHealthCore: return request({Operation::RestoreHealthCore});
        case ActionKind::RestoreStaminaCore: return request({Operation::RestoreStaminaCore});
        case ActionKind::RestoreDeadEyeCore: return request({Operation::RestoreDeadEyeCore});
        case ActionKind::God: return request({Operation::God, {}, 0, action.on});
        case ActionKind::HealthPercent: return request({Operation::HealthPercent, {}, action.x});
        case ActionKind::Heading: return request({Operation::Heading, {}, action.x});
        case ActionKind::Visible: return request({Operation::Visibility, {}, 0, action.on});
        case ActionKind::Ragdoll: return request({Operation::Ragdoll, {}, 0, action.on});
        case ActionKind::CleanPlayer: return request({Operation::Clean});
        case ActionKind::PauseClock: return request({Operation::PauseClock, {}, 0, action.on});
        case ActionKind::TimeScale: return request({Operation::TimeScale, {}, action.x});
        default: break;
        }
        if (action.kind == ActionKind::SetClock && std::isfinite(action.x) && std::isfinite(action.y) &&
            action.x >= 0 && action.x < 24 && action.y >= 0 && action.y < 60 && std::floor(action.x) == action.x && std::floor(action.y) == action.y)
            return request({Operation::SetClock, {static_cast<int>(action.x), static_cast<int>(action.y)}});
        return false;
    }
    bool request_mission_hash() noexcept override { return false; }
};
}

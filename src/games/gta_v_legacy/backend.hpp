#pragma once
#include "core/feature_feedback.hpp"
#include "core/game_api.hpp"
#include "core/game_checks.hpp"
#include "games/common/gta_v_player_features.hpp"
#include "games/common/gta_v_player_stream.hpp"
#include "games/common/gta_v_vehicle_features.hpp"
#include "games/common/gta_v_mod_profiles.hpp"
#include "games/common/gta_v_black_hole.hpp"
#include "games/common/gta_v_auto_drive.hpp"
#include <algorithm>
#include <array>
#include <bit>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <initializer_list>
#include <mutex>
#include <optional>
#include <string_view>








namespace aurora::legacy {

namespace hash {
inline constexpr uint64_t pause_clock=0x4055E40BD2DBEC1DULL, time_scale=0x1D408577D440E81EULL;
inline constexpr std::uint64_t
    network_game = GameChecks::network_game, network_session = GameChecks::network_session, network_in_session = GameChecks::network_in_session,
    network_started = GameChecks::network_started, switching = 0xD9D2CFFF49FAB35F, player_id = 0x4F8644AF03D0E0D6,
    playing = 0x5E9564D8246B909A, ped_id = 0xD80958FC74E988A6, exists = 0x7239B21A38F536BA,
    is_player = 0x12534C348C6CB68B, dead = 0x5F9532F3B5CC2551, health = 0xEEF059FAD016D209,
    max_health = 0x15D757606D170C3C, coords = 0x3FEF770D40960D5A, heading = 0xE83D4F9BA2A38914,
    model = 0x9F47B058362C84B5, visible = 0x47D6F43D77935C75, wanted = 0xE28E54788CE8F12D,
    invincible = 0xB721981B2B939E07, frame = 0xFC8202EFC642E6F2, timer = 0x9CD27B0045628463,
    hour = 0x25223CA6B4D20B7F, minute = 0x13D2B8ADD79640F2, in_vehicle = 0x997ABD671D25CA0B,
    vehicle = 0x9A9112A0FE9A4713, is_vehicle = 0x6AC7003FA6E5575E, driver = 0xBB40DD2270B65366,
    speed = 0xD5037BA82E12416F, engine = 0xC45D23BAF168AAB8, body = 0xF271147EB7B40F12, dirt = 0x8F17BC8BA08DA62B,
    set_health = 0x6B76DC1F3AE6E6A3, set_visible = 0xEA1C610A04DB6BBB, set_invincible = 0x239528EACDC3E7DE,
    clear_wanted = 0xB302540597885499, set_heading = 0x8E2530AA8ADA980E, fix = 0x115722B1B9C14C1C,
    set_dirt = 0x79D3B596FE44EE8B, set_clock = 0x47C3B5848C3E45D8;
}

using Cells = std::array<std::uint64_t, 3>;



class NativePort {
  public:
    virtual bool player_native_available(uint64_t) const noexcept { return false; }
    virtual bool black_hole_ready() const noexcept { return false; }
    virtual auto_drive::Capabilities auto_drive_caps() const noexcept { return {}; }
    virtual std::optional<auto_drive::Point> auto_drive_node(auto_drive::Point) noexcept { return {}; }
    virtual std::optional<black_hole::Vec3> black_hole_hit(int) noexcept { return {}; }
    virtual ~NativePort() = default;
    virtual std::uint64_t registered_count() const noexcept { return 0; }
    virtual std::optional<Cells> invoke(std::uint64_t, std::initializer_list<std::uint64_t>,
                                        unsigned result_cells = 1) noexcept = 0;
};

inline std::uint64_t float_cell(float v) noexcept { return std::bit_cast<std::uint32_t>(v); }
inline float as_float(std::uint64_t v) noexcept { return std::bit_cast<float>(static_cast<std::uint32_t>(v)); }
inline std::int32_t as_int(std::uint64_t v) noexcept { return std::bit_cast<std::int32_t>(static_cast<std::uint32_t>(v)); }
inline std::uint64_t int_cell(std::int32_t v) noexcept { return static_cast<std::uint32_t>(v); }

inline std::optional<std::int32_t> integer(NativePort& n, std::uint64_t h, std::initializer_list<std::uint64_t> a = {}) noexcept {
    const auto r = n.invoke(h, a);
    if (!r) return {};
    return as_int((*r)[0]);
}
inline std::optional<float> real(NativePort& n, std::uint64_t h, std::initializer_list<std::uint64_t> a = {}) noexcept {
    const auto r = n.invoke(h, a);
    if (!r) return {};
    const float f = as_float((*r)[0]);
    if (!std::isfinite(f)) return {};
    return f;
}
inline bool yes(NativePort& n, std::uint64_t h, std::initializer_list<std::uint64_t> a = {}) noexcept { return integer(n, h, a) == 1; }
inline bool no(NativePort& n, std::uint64_t h, std::initializer_list<std::uint64_t> a = {}) noexcept { return integer(n, h, a) == 0; }


enum class Mode { Off, ReadOnly, Player, Vehicle };
inline Mode parse_mode(std::string_view m) noexcept {
    if (m == "native-readonly") return Mode::ReadOnly;
    if (m == "native-player") return Mode::Player;
    if (m == "native-vehicle") return Mode::Vehicle;
    return Mode::Off;
}
inline bool writes(Mode m) noexcept { return m == Mode::Player || m == Mode::Vehicle; }

inline bool valid(PlayerAction a, const GameSnapshot& s) noexcept {
    if (!s.player_valid || !s.writes_enabled) return false;
    if(v_player::handles(a.kind))return v_player::valid(a,s);
    switch (a.kind) {
    case ActionKind::Heal: case ActionKind::God: case ActionKind::Visible: case ActionKind::ClearWanted: return true;
    case ActionKind::HealthPercent: return std::isfinite(a.x) && a.x >= 1 && a.x <= 100;
    case ActionKind::Heading: return !s.in_vehicle && std::isfinite(a.x) && a.x >= 0 && a.x <= 360;
    case ActionKind::PauseClock: return s.clock_valid;
    case ActionKind::TimeScale: return std::isfinite(a.x)&&a.x>=.1f&&a.x<=1.f;
    case ActionKind::SetClock:
        return s.clock_valid && std::isfinite(a.x) && std::isfinite(a.y) && a.x >= 0 && a.x <= 23 && a.y >= 0 &&
               a.y <= 59 && std::floor(a.x) == a.x && std::floor(a.y) == a.y;
    default: return false;
    }
}
inline bool valid(VehicleAction a, const GameSnapshot& s) noexcept {
    if (!s.vehicle_valid || !s.vehicle_controls) return false;
    switch (a.kind) {
    case VehicleKind::Repair: case VehicleKind::Wash: case VehicleKind::InspectMods: return true;
    case VehicleKind::ModSlot: case VehicleKind::Turbo: case VehicleKind::WindowTint: case VehicleKind::WheelType: case VehicleKind::Livery: case VehicleKind::MaxPerformance: case VehicleKind::PlateStyle: case VehicleKind::VehicleExtra: case VehicleKind::PaintColours: case VehicleKind::ExtraColours: case VehicleKind::ToggleVehicleMod: return v_vehicle::tuning_action(a);
    case VehicleKind::Dirt: return std::isfinite(a.value) && a.value >= 0 && a.value <= 15;
    default: return false;
    }
}

struct Sample {
    GameSnapshot state{};
    std::int32_t player = -1;
};

inline Sample sample(NativePort& n, Mode m) noexcept {
    Sample out;
    auto& s = out.state;
    s.native_count = n.registered_count();
    s.status = "Waiting for player";
    if (!no(n, hash::switching)) return out;
    const auto player = integer(n, hash::player_id), ped = integer(n, hash::ped_id);
    if (!player || *player < 0 || *player > 31 || !ped || !*ped || !yes(n, hash::playing, {int_cell(*player)}) ||
        !yes(n, hash::exists, {int_cell(*ped)}) || !yes(n, hash::is_player, {int_cell(*ped)}) ||
        !no(n, hash::dead, {int_cell(*ped), 0}))
        return out;
    const std::uint64_t p = int_cell(*ped), id = int_cell(*player);
    const auto hp = integer(n, hash::health, {p}), max = integer(n, hash::max_health, {p}),
               mdl = integer(n, hash::model, {p}), wanted = integer(n, hash::wanted, {id});
    const auto frame = integer(n, hash::frame), timer = integer(n, hash::timer), vis = integer(n, hash::visible, {p}),
               inv = integer(n, hash::invincible, {id}), riding = integer(n, hash::in_vehicle, {p, 0});
    const auto pos = n.invoke(hash::coords, {p, 1}, 3);
    const auto head = real(n, hash::heading, {p});
    if (!hp || !max || *hp <= 0 || *max <= 0 || *hp > *max || *max > 65535 || !mdl || !*mdl || !wanted || *wanted < 0 ||
        *wanted > 5 || !frame || !timer || !vis || (*vis != 0 && *vis != 1) || !inv || (*inv != 0 && *inv != 1) ||
        !riding || (*riding != 0 && *riding != 1) || !pos || !head)
        return out;
    const float x = as_float((*pos)[0]), y = as_float((*pos)[1]), z = as_float((*pos)[2]);
    if (!std::isfinite(x) || !std::isfinite(y) || !std::isfinite(z) || std::abs(x) > 100000 || std::abs(y) > 100000 ||
        std::abs(z) > 100000 || *head < 0 || *head > 360)
        return out;
    out.player = *player;
    s.ped_low = p; s.health = *hp; s.max_health = *max; s.model = static_cast<std::uint32_t>(*mdl);
    s.wanted = *wanted; s.frame = *frame; s.timer_ms = *timer;
    s.x = x; s.y = y; s.z = z; s.heading = *head;
    s.visible = *vis != 0; s.god_requested = *inv != 0; s.in_vehicle = *riding != 0;
    const auto h = integer(n, hash::hour), mi = integer(n, hash::minute);
    if (h && mi && *h >= 0 && *h <= 23 && *mi >= 0 && *mi <= 59) {
        s.clock_valid = true; s.clock_hour = *h; s.clock_minute = *mi;
    }
    if (s.in_vehicle) {
        const auto v = integer(n, hash::vehicle, {p, 0});
        if (v && *v && yes(n, hash::exists, {int_cell(*v)}) && yes(n, hash::is_vehicle, {int_cell(*v)})) {
            const auto handle = int_cell(*v);
            const auto vm = integer(n, hash::model, {handle});
            const auto sp = real(n, hash::speed, {handle}), eng = real(n, hash::engine, {handle}),
                       body = real(n, hash::body, {handle});
            if (vm && *vm && sp && *sp >= 0 && eng && body) {
                s.vehicle_low = handle; s.vehicle_model = static_cast<std::uint32_t>(*vm); s.vehicle_speed = *sp;
                s.engine_health = *eng; s.body_health = *body; s.vehicle_valid = true;
                s.vehicle_controls = m == Mode::Vehicle && integer(n, hash::driver, {handle, int_cell(-1), 0}) == *ped;
            }
        }
    }
    v_player::sample(n,s,p,id);
    s.player_valid = s.result_valid = s.extras_valid = s.calls_enabled = true;
    s.writes_enabled = writes(m); s.spawn_available = m == Mode::Vehicle; s.scenario_playback_available &= s.writes_enabled; s.animation_stop_available &= s.writes_enabled;
    s.status = s.writes_enabled ? "Player ready" : "Player ready (read-only)";
    return out;
}

inline bool execute(NativePort& n, PlayerAction a, const Sample& sample,GameSnapshot* result=nullptr) noexcept {
    const auto& s = sample.state;
    const std::uint64_t p = s.ped_low, id = int_cell(sample.player);
    if (!valid(a, s) ||  integer(n, hash::ped_id) != as_int(p) ||
        integer(n, hash::player_id) != sample.player || !yes(n, hash::exists, {p}) || !no(n, hash::dead, {p, 0}) ||
        !no(n, hash::switching))
        return false;
    if(v_player::handles(a.kind))return v_player::execute(n,a,s,p,id,result);
    switch (a.kind) {
    case ActionKind::Heal: case ActionKind::HealthPercent: {
        const int target = a.kind == ActionKind::Heal
                               ? s.max_health
                               : std::clamp(int(std::lround(s.max_health * a.x / 100.f)), std::min(101, s.max_health), s.max_health);
        return n.invoke(hash::set_health, {p, int_cell(target), 0, 0}) && integer(n, hash::health, {p}) == target;
    }
    case ActionKind::God:
        return n.invoke(hash::set_invincible, {id, a.on}) && integer(n, hash::invincible, {id}) == int(a.on);
    case ActionKind::Visible:
        return n.invoke(hash::set_visible, {p, a.on, 0}) && integer(n, hash::visible, {p}) == int(a.on);
    case ActionKind::ClearWanted:
        return n.invoke(hash::clear_wanted, {id}) && integer(n, hash::wanted, {id}) == 0;
    case ActionKind::Heading: {
        if (!n.invoke(hash::set_heading, {p, float_cell(a.x)})) return false;
        const auto h = real(n, hash::heading, {p});
        return h && std::abs(std::remainder(*h - a.x, 360.f)) < 2.f;
    }
    case ActionKind::PauseClock: return bool(n.invoke(hash::pause_clock,{a.on}));
    case ActionKind::TimeScale: return bool(n.invoke(hash::time_scale,{float_cell(a.x)}));
    case ActionKind::SetClock:
        return n.invoke(hash::set_clock, {int_cell(int(a.x)), int_cell(int(a.y)), 0}) &&
               integer(n, hash::hour) == int(a.x) && integer(n, hash::minute) == int(a.y);
    default: return false;
    }
}
inline bool execute(NativePort& n, VehicleAction a, const Sample& sample,ModReadback* mods=nullptr) noexcept {
    const auto& s = sample.state;
    const auto p = s.ped_low, v = s.vehicle_low;
    if (!valid(a, s) || integer(n, hash::ped_id) != as_int(p) || !no(n, hash::switching) ||
        integer(n, hash::vehicle, {p, 0}) != as_int(v) || integer(n, hash::driver, {v, int_cell(-1), 0}) != as_int(p) ||
        !yes(n, hash::exists, {v}))
        return false;
    if(a.kind==VehicleKind::InspectMods){if(!mods)return false;*mods=v_vehicle::inspect(s,[&](uint64_t h,std::initializer_list<uint64_t> args){return integer(n,h,args);},int_cell);return mods->valid;}
    if(v_vehicle::tuning_action(a)) return v_vehicle::tune(a,v,
        [&](uint64_t h,std::initializer_list<uint64_t> args){return bool(n.invoke(h,args));},
        [&](uint64_t h,std::initializer_list<uint64_t> args){return integer(n,h,args);},int_cell);
    if (a.kind == VehicleKind::Repair) {
        if (!n.invoke(hash::fix, {v})) return false;
        const auto e = real(n, hash::engine, {v}), b = real(n, hash::body, {v});
        return e && b && *e >= 999 && *b >= 999;
    }
    const float target = a.kind == VehicleKind::Wash ? 0.f : a.value;
    if (!n.invoke(hash::set_dirt, {v, float_cell(target)})) return false;
    const auto d = real(n, hash::dirt, {v});
    return d && std::abs(*d - target) < .1f;
}

class Backend final : public GamePort {
    using Clock = std::chrono::steady_clock;
    struct Request {
        bool vehicle = false;
        PlayerAction p{};
        VehicleAction v{};
        std::uint64_t ped = 0, car = 0, model = 0, vehicle_model = 0;
        std::int32_t player = -1;
        Clock::time_point time{};
    };
    mutable std::mutex mutex_;
    Mode mode_ = Mode::Off;
    bool attached_ = false, stopped_ = false;
    v_vehicle::SpawnJob spawn_;
    ModReadback mods_{};
    std::vector<VehicleAction> restore_;
    std::size_t restore_at_=0;
    uint64_t restore_car_=0,restore_model_=0;
    void cancel_restore() noexcept {restore_.clear();restore_at_=0;restore_car_=restore_model_=0;}
    v_black_hole::Controller black_hole_;
    auto_drive::Controller auto_drive_;
    v_player::StreamController player_stream_;
    uint64_t spawned_model_=0;
    GameSnapshot state_{};
    std::int32_t player_ = -1;
    Clock::time_point time_{};
    std::array<Request, 32> queue_{};
    std::size_t size_ = 0;
    std::uint64_t ticks_ = 0, done_ = 0, failed_ = 0, vdone_ = 0, vfailed_ = 0, diag_count_ = 0;
    const char* diag_status_ = nullptr;
    const char* action_status_ = "No Legacy action";
    const char* vehicle_status_ = "No Legacy vehicle action";

    static GameSnapshot unavailable(const char* reason) noexcept {
        GameSnapshot s{};
        s.status = reason;
        s.action_status = "Gameplay unavailable on Legacy";
        s.vehicle_status = "Vehicle backend unavailable on Legacy";
        return s;
    }
    void fail(bool vehicle, const char* reason) noexcept {
        if (vehicle) { ++vfailed_; vehicle_status_ = reason; }
        else { ++failed_; action_status_ = reason; }
    }
    void discard(const char* why) noexcept {
        black_hole_.forget_props();
        mods_={};if(!restore_.empty()){cancel_restore();fail(true,"Tuning restoration cancelled");}
        if(spawn_.busy()){spawn_.clear();fail(true, "Spawn cancelled");}

        for (std::size_t i = 0; i < size_; ++i) fail(queue_[i].vehicle, why);
        size_ = 0;
    }
    bool fresh() const noexcept { return state_.player_valid && Clock::now() - time_ <= std::chrono::milliseconds(500); }

  public:
    Backend() noexcept : state_(unavailable("UI/SDK preview: gameplay backend not implemented")) {}

    GameIdentity identity() const noexcept override {
        std::lock_guard l(mutex_);
        return {GameTarget::GtaVLegacy, attached_ ? BackendKind::Native : BackendKind::Preview};
    }


    void publish(const char* status, std::uint64_t usable_natives) noexcept {
        std::lock_guard lock(mutex_);
        if (stopped_) return;
        diag_status_ = status ? status : "Legacy diagnostic status unavailable";
        diag_count_ = usable_natives;
        if (!attached_) {
            state_ = unavailable(diag_status_);
            state_.native_count = usable_natives;
        } else if (!state_.player_valid) {
            state_.status = diag_status_;
            state_.native_count = usable_natives;
        }
    }



    void start(bool attached, Mode mode, const char* reason = nullptr) noexcept {
        std::lock_guard l(mutex_);
        if (stopped_) return;
        discard("Provider configuration reset");
        black_hole_.reset();auto_drive_.suspend();player_stream_.abandon();
        attached_ = attached;
        mode_ = attached ? mode : Mode::Off;
        state_ = unavailable(reason ? reason
                             : !attached ? "UI/SDK preview: gameplay backend not attached"
                             : mode == Mode::Off ? "Legacy gameplay disabled by configuration"
                                                 : "Waiting for validated Legacy script context");
        player_ = -1;
        time_ = {};
    }
    void waiting(const char* reason) noexcept {
        std::lock_guard l(mutex_);
        if (stopped_ || mode_ == Mode::Off) return;
        discard("Provider waiting");
        black_hole_.reset();auto_drive_.suspend();player_stream_.abandon();
        state_ = unavailable(reason);
        player_ = -1;
        time_ = {};
    }
    void stop(const char* reason = "Legacy backend stopped by host") noexcept {
        std::lock_guard lock(mutex_);
        if (stopped_) return;
        stopped_ = true;
        attached_ = false;
        mode_ = Mode::Off;
        discard("Stopped before execution");
        black_hole_.reset();auto_drive_.suspend();player_stream_.abandon();
        state_ = unavailable(reason);
        state_.action_status = "Legacy backend stopped";
        state_.vehicle_status = "Legacy backend stopped";
        player_ = -1;
        time_ = {};
    }

    GameSnapshot snapshot() const noexcept override {
        std::lock_guard lock(mutex_);
        auto s = state_;
        if (s.player_valid && !fresh()) {
            s = unavailable("Legacy script sample stale");
        }
        player_stream_.publish(s);
        if (time_ != Clock::time_point{})
            s.sample_age_ms = std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now() - time_).count();
        if (attached_ || ticks_) {
            if(s.vehicle_valid&&mods_.vehicle==s.vehicle_low&&mods_.model==s.vehicle_model)s.mods=mods_;s.mod_restore_remaining=static_cast<unsigned>(restore_.size()-restore_at_);s.spawn_busy=spawn_.busy();s.spawned_model=spawned_model_;s.ticks = ticks_; s.action_completed = done_; s.action_failed = failed_;
            s.vehicle_completed = vdone_; s.vehicle_failed = vfailed_;
            s.action_status = action_status_; s.vehicle_status = vehicle_status_;
            const auto d=auto_drive_.status(fresh());s.vehicle_cruise_available=d.caps.cruise;s.vehicle_cruise_active=d.active;s.vehicle_cruise_stop_available=d.active;
        }
        return s;
    }

    StatsSnapshot stats_snapshot() const noexcept override {
        std::lock_guard lock(mutex_);
        StatsSnapshot s{};
        s.status = stopped_ ? "Legacy backend stopped" : "Stats backend unavailable on Legacy";
        return s;
    }

    auto_drive::Status auto_drive_status() const noexcept override {
        std::lock_guard l(mutex_);return auto_drive_.status(attached_&&fresh());
    }
    bool request_auto_drive(auto_drive::Request r) noexcept override {
        std::lock_guard l(mutex_);return auto_drive_.request(r,drive_sample(state_),attached_&&fresh());
    }
    black_hole::Status black_hole_status() const noexcept override {
        std::lock_guard l(mutex_); return black_hole_.status(attached_ && fresh());
    }
    bool request_black_hole(black_hole::Request r) noexcept override {
        std::lock_guard l(mutex_); return black_hole_.request(r,state_,attached_ && fresh());
    }
    bool request_mission_hash() noexcept override { return false; }
    bool request_stat(StatRequest) noexcept override { return false; }
    bool request_player_action(PlayerAction a) noexcept override {
        std::lock_guard l(mutex_);
        if(v_player::StreamController::handles(a.kind))return attached_&&fresh()&&(a.kind==ActionKind::CancelPlayerStream||(size_==0&&!spawn_.busy()&&restore_.empty()))&&player_stream_.request(a,state_,player_);
        if (!attached_ || !fresh() || player_stream_.busy() || !valid(a, state_) || size_ == queue_.size()) return false;
        queue_[size_++] = {false, a, {}, state_.ped_low, 0, state_.model, 0, player_, Clock::now()};
        return true;
    }
    bool request_animation_action(AnimationAction a) noexcept override {const auto r=v_player::scenario_request(a);return r&&request_player_action(*r);}
    bool cancel_mod_restore() noexcept override {std::lock_guard l(mutex_);if(restore_.empty())return false;cancel_restore();fail(true,"Tuning restoration cancelled; prior changes remain");return true;}
    bool request_mod_restore(const ModReadback& m) noexcept override {
        std::lock_guard l(mutex_);
        if(!attached_||!fresh()||!state_.vehicle_valid||!state_.vehicle_controls||size_||spawn_.busy()||player_stream_.busy()||!restore_.empty())return false;
        try {auto plan=v_vehicle::restoration_plan(m,state_.vehicle_model);if(plan.empty())return false;restore_=std::move(plan);}catch(...){return false;}
        restore_at_=0;restore_car_=state_.vehicle_low;restore_model_=state_.vehicle_model;mods_={};vehicle_status_="Tuning restoration queued";return true;
    }
    bool request_vehicle_action(VehicleAction a) noexcept override {
        if(a.kind==VehicleKind::Cruise)return request_auto_drive({a.on,auto_drive::Mode::Cruise,auto_drive::Style::Calm,a.value*3.6f,{}});
        std::lock_guard l(mutex_);
        if(!restore_.empty()||player_stream_.busy())return false;
        if(v_vehicle::spawn_action(a.kind)){
            if(!fresh()||spawn_.busy()||!v_vehicle::spawn_valid(a,state_))return false;
            spawn_={static_cast<uint32_t>(a.model),state_.ped_low,state_.model,player_,false,a.ground,Clock::now()+std::chrono::seconds(5)+std::chrono::milliseconds(350*(a.spawn_count-1)),a.kind};
            spawn_.placement=a.placement;spawn_.magnitude=a.value;spawn_.count=a.spawn_count;spawn_.position=a.position;
            vehicle_status_="Loading local entity model";return true;
        }

        if (!attached_ || !fresh() || !valid(a, state_) || size_ == queue_.size()) return false;
        queue_[size_++] = {true, {}, a, state_.ped_low, state_.vehicle_low, state_.model, state_.vehicle_model, player_, Clock::now()};
        return true;
    }



    void tick(NativePort& n) noexcept {
        Mode mode;
        {
            std::lock_guard l(mutex_);
            mode = mode_;
            if (!attached_) return;
        }
        if (mode == Mode::Off) return;
        auto next = sample(n, mode);
        Request req;
        bool run = false;
        {
            std::lock_guard l(mutex_);
            if (mode_ != mode || stopped_) return;
            ++ticks_;
            if (!next.state.player_valid) discard("Player unavailable");
            else if (state_.ped_low != next.state.ped_low || state_.model != next.state.model || player_ != next.player)
                discard("Player identity changed");
            if (size_) {
                req = queue_[0];
                for (std::size_t i = 1; i < size_; ++i) queue_[i - 1] = queue_[i];
                --size_;
                run = Clock::now() - req.time <= std::chrono::milliseconds(500) && req.ped == next.state.ped_low &&
                      req.model == next.state.model && req.player == next.player &&
                      (!req.vehicle || (req.car == next.state.vehicle_low && req.vehicle_model == next.state.vehicle_model));
                if (!run) fail(req.vehicle, "Expired or changed target");
            }
            if(mods_.vehicle!=next.state.vehicle_low||mods_.model!=next.state.vehicle_model)mods_={};
            if(next.state.weapon_inventory_available&&state_.ped_low==next.state.ped_low&&state_.model==next.state.model)next.state.inspected_weapon=state_.inspected_weapon; if(next.state.weapon_customization_available&&state_.ped_low==next.state.ped_low&&state_.model==next.state.model)next.state.inspected_component=state_.inspected_component; if(next.state.clothing_write&&state_.ped_low==next.state.ped_low&&state_.model==next.state.model){next.state.clothing=state_.clothing;if(next.state.outfit_available)next.state.captured_outfit=state_.captured_outfit;}
            state_ = next.state;
            player_ = next.player;
            time_ = Clock::now();
        }
        {std::lock_guard l(mutex_);if(!stopped_&&mode_==mode&&player_stream_.busy()){
            const int result=player_stream_.tick(n,next.state,next.player,true);
            if(result<0)fail(false,"Player streaming request failed or cancelled");
            else if(result>0){++done_;action_status_=result==1?"Success: player streaming readback matched":"Player streaming dispatched; effect not read back";}
            if(result!=0)return;
        }}
        {std::lock_guard l(mutex_);if(!stopped_&&mode_==mode&&spawn_.busy()){
            const auto model=spawn_.model;const auto kind=spawn_.kind;
            const auto result=v_vehicle::advance(spawn_,next.state,next.player,
                [&](uint64_t h,std::initializer_list<uint64_t> args){return bool(n.invoke(h,args));},
                [&](uint64_t h,std::initializer_list<uint64_t> args){return integer(n,h,args);},float_cell,int_cell,[&](uint32_t id,uint32_t model,VehicleKind kind){if(kind==VehicleKind::SpawnObject)black_hole_.register_prop(id,model,next.state.ped_low);else if(kind==VehicleKind::Spawn&&spawn_.placement==SpawnPlacement::Nearby)black_hole_.protect_vehicle(id);});
            if(result==v_vehicle::SpawnResult::Success){++vdone_;if(kind==VehicleKind::Spawn)spawned_model_=model;vehicle_status_=feedback::vehicle_success(kind);}
            else if(result==v_vehicle::SpawnResult::Failed)fail(true,"Local spawn refused, cancelled or timed out");
        }}
        {std::lock_guard l(mutex_);if(!stopped_&&mode_==mode){
            const auto bh=black_hole_.status(true);
            const bool ready=next.state.player_valid&&next.state.writes_enabled&&n.black_hole_ready();
            const bool allowed=ready;
            black_hole_.tick(n,next.state,allowed);
            auto ds=drive_sample(next.state);
            const auto driving=auto_drive_.status();
            ds.ready=ds.ready&&mode==Mode::Vehicle;
            v_auto_drive::Port<NativePort> port{n};auto_drive_.tick(port,ds,n.auto_drive_caps());
        }}
        {std::lock_guard l(mutex_);if(!restore_.empty()){
            if(stopped_||mode_!=mode||!next.state.vehicle_valid||next.state.vehicle_low!=restore_car_||next.state.vehicle_model!=restore_model_){cancel_restore();fail(true,"Tuning restoration cancelled: target changed");}
            else if(!execute(n,restore_[restore_at_],next)){cancel_restore();fail(true,"Tuning restoration stopped at first unmatched setting; prior changes remain");}
            else if(++restore_at_==restore_.size()){cancel_restore();++vdone_;vehicle_status_="Success: captured tuning restoration readback matched";}
        }}
        if (!run) return;
        std::lock_guard l(mutex_);
        if (stopped_ || mode_ != mode) {
            fail(req.vehicle, "Stopped before dispatch");
            return;
        }
        const bool ok = req.vehicle ? execute(n, req.v, next,&mods_) : execute(n, req.p, next,&state_);
        if (ok) {
            if (req.vehicle) { ++vdone_; vehicle_status_ = feedback::vehicle_success(req.v.kind); }
            else { ++done_; action_status_ = (req.p.kind==ActionKind::PauseClock||req.p.kind==ActionKind::TimeScale||v_player::unconfirmed(req.p.kind))?"Action dispatched; effect not read back":feedback::player_success(req.p.kind); }
        } else {
            fail(req.vehicle, "Action refused or readback not matched");
        }
    }
};
}

#pragma once
#include "core/game_checks.hpp"
#include <cstdint>
#include <optional>
#include <array>
#include <cmath>

namespace aurora::rdr2 {


struct Vitals {
    int health = 0, max_health = 0;

    std::optional<float> stamina, dead_eye;
    std::array<int,3> cores{{-1,-1,-1}};
    std::array<int,3> ranks{{-1,-1,-1}},base_ranks{{-1,-1,-1}},max_ranks{{-1,-1,-1}};
};
struct MountState {
    std::uint64_t id = 0;
    Vitals vitals{};
};
struct PlayerState {
    std::uint64_t id = 0;
    Vitals vitals{};
    float x = 0, y = 0, z = 0, heading = 0;
    std::optional<MountState> mount;
    std::optional<bool> visible, ragdoll, invincible;
    std::optional<std::uint32_t> model;
    bool on_foot=false;
    std::uint32_t weapon=0; int ammo=-1,max_ammo=-1;
    int outfit_count=-1; std::uint32_t outfit_hash=0;
};
struct WorldClock { int hour = 0, minute = 0; };
struct Sample {
    Session session = Session::Unknown;
    std::optional<PlayerState> player;
    std::optional<WorldClock> clock;
    std::optional<int> frame, timer_ms, cash_cents;
};
struct Capabilities {
    bool restore_health = false, restore_stamina = false, restore_dead_eye = false;
    bool restore_mount_health = false, restore_mount_stamina = false, set_clock = false;
    bool health_percent = false, heading = false, visibility = false, ragdoll = false, clean = false;
    bool pause_clock = false, time_scale = false, god = false, cores = false, cash_write=false, rank_write=false;
    bool teleport=false, ammo_write=false, mount_cores=false, outfit_presets=false, character_scale=false;
};
struct NativeCounts { std::uint64_t defined = 0, resolved = 0; };
enum class Operation { RestoreHealth, RestoreStamina, RestoreDeadEye, RestoreMountHealth, RestoreMountStamina, SetClock, HealthPercent, Heading, Visibility, Ragdoll, Clean, PauseClock, TimeScale, God, RestoreHealthCore, RestoreStaminaCore, RestoreDeadEyeCore, SetStoryCash, SetAttributeRank, Teleport, SetCurrentAmmo, RestoreMountHealthCore, RestoreMountStaminaCore, OutfitPreset, CharacterScale };
struct Request {
    Operation operation{};
    WorldClock clock{};
    float value = 0;
    bool on = false;
    int amount=0,slot=0;
    std::array<float,3> position{};
    std::uint32_t weapon=0, model=0;
};
inline bool valid_position(const std::array<float,3>& p) noexcept {
    for(unsigned i=0;i<p.size();++i) if(!std::isfinite(p[i])||std::abs(p[i])>(i==2?3000.f:20000.f)) return false;
    return true;
}
enum class Result { None, Queued, Rejected, Cancelled, Failed, Returned, Confirmed };
class GameplayAdapter {
public:
    virtual ~GameplayAdapter() = default;
    virtual Capabilities capabilities() const noexcept = 0;
    virtual NativeCounts native_counts() const noexcept { return {}; }
    virtual Sample sample() noexcept = 0;
    virtual Result execute(Request request, std::uint64_t player_id, std::uint64_t mount_id) noexcept = 0;
};
}

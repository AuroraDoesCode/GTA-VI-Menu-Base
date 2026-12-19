#pragma once
#include "read_only.hpp"
#include <algorithm>
#include "core/game_api.hpp"
#include "core/feature_feedback.hpp"
namespace aurora::native {
inline constexpr std::array player_anchors{
    Anchor{"GET_ENTITY_MAX_HEALTH", 0x92E8F3C3EA28A89FULL, 0x03C0A3E0},
    Anchor{"SET_ENTITY_HEALTH", 0x742054EA53D89812ULL, 0x03C13BE0},
    Anchor{"SET_ENTITY_INVINCIBLE", 0x3BD903475A3C78C9ULL, 0x03C14370},
    Anchor{"SET_ENTITY_VISIBLE", 0x37B27ED0E86B4B03ULL, 0x03C14F80},
    Anchor{"IS_ENTITY_VISIBLE", 0x805BFB3500369134ULL, 0x03C0E7D0},
    Anchor{"GET_PLAYER_WANTED_LEVEL", 0xF6740262543ACD06ULL, 0x03E885A0},
    Anchor{"CLEAR_PLAYER_WANTED_LEVEL", 0x6D738559B1B46693ULL, 0x03E83400},
    Anchor{"SET_ENTITY_COORDS", 0xF9F5FD94F97BC258ULL, 0x03C13760}};


inline constexpr std::array extra_player_anchors{
    Anchor{"SET_PED_CAN_BE_KNOCKED_OFF_VEHICLE", 0xE4B883B7859ACA96ULL, 0x04BF8DA0},
    Anchor{"SET_ENTITY_HEADING", 0xBA3B9AE430D463F9ULL, 0x03C13B80},
    Anchor{"SET_PED_INFINITE_AMMO_CLIP", 0x494358BE0455E1F9ULL, 0x04A90C30},
    Anchor{"_REFILL_AMMO_IN_CURRENT_PED_WEAPON", 0x543FAA0BF5D54848ULL, 0x04A8CA20},


    Anchor{"_GIVE_WEAPON_COLLECTION_TO_PED", 0x338DA2FB7665FB50ULL, 0x04A87EA0},
    Anchor{"SET_CLOCK_TIME", 0x04D21127C5AD3A60ULL, 0x3CD69A0},
    Anchor{"PAUSE_CLOCK", 0x6D40C881B2E5A6F3ULL, 0x3CD53C0},
    Anchor{"SET_WEATHER_TYPE", 0x01F6A4A5A6E8B0E5ULL, 0x3E920D0},
    Anchor{"CLEAR_WEATHER_TYPE_PERSIST", 0xECE1B51627A201A3ULL, 0x3E83470},
    Anchor{"SET_RAIN", 0xD97CF029E6C203FAULL, 0x3E913F0},
    Anchor{"SET_TIME_SCALE", 0xAF7AB7A9697D509FULL, 0x3E91720},
    Anchor{"VI_GET_PED_VITAL_MAX", 0x9B2B5774602469A3ULL, 0x4BCD1B0},
    Anchor{"VI_SET_PED_VITAL", 0xC3357AF4A6E5DEC9ULL, 0x4BD79E0},
    Anchor{"FREEZE_ENTITY_POSITION", 0x294E68AB82610485ULL, 0x3C08A00},
    Anchor{"GET_CLOCK_HOURS", 0x3D4E6E6637D30DF7ULL, 0x3CD0E10},
    Anchor{"GET_CLOCK_MINUTES", 0x47DC2440B1E9DDCEULL, 0x3CD0E60},
    Anchor{"CLEAR_PED_BLOOD_DAMAGE", 0x5A5BA7E8701DD98AULL, 0x04BC7CA0},
    Anchor{"CLEAR_PED_WETNESS", 0x255BC181638DF889ULL, 0x04BC8650},


    Anchor{"GET_PED_ACCURACY", 0x1343F329C80B52A9ULL, 0x04BCB8E0},
    Anchor{"SET_PED_ACCURACY", 0xE2B62149851047A3ULL, 0x04BD78E0}};
inline constexpr const char* weather_keys[] = {"sunny", "am_clear", "highpressure", "am_mixed", "fog", "am_fog", "am_heavyrain", "am_thunder_storm", "am_thunder_lightning_au", "am_tropical_storm", "hurricane"};
inline constexpr const char* weather_labels[] = {"Sunny", "Clear", "High pressure", "Mixed", "Fog", "Heavy fog", "Heavy rain", "Thunderstorm", "Lightning", "Tropical storm", "Hurricane"};
constexpr std::uint32_t joaat(const char* s) noexcept {
    std::uint32_t h = 0;
    for (; *s; ++s) {
        auto c = static_cast<unsigned char>(*s);
        if (c >= 'A' && c <= 'Z')
            c += 32;
        h += c;
        h += h << 10;
        h ^= h >> 6;
    }
    h += h << 3;
    h ^= h >> 11;
    h += h << 15;
    return h;
}
constexpr int extra_index(ActionKind k) noexcept {
    switch (k) {
    case ActionKind::Seatbelt:
        return 0;
    case ActionKind::Heading:
        return 1;
    case ActionKind::InfiniteAmmo:
        return 2;
    case ActionKind::RefillAmmo:
        return 3;
    case ActionKind::SetClock: return 5;
    case ActionKind::PauseClock: return 6;
    case ActionKind::SetWeather:
    case ActionKind::HoldWeather: return 7;
    case ActionKind::ResetWeather: return 8;
    case ActionKind::SetRain: return 9;
    case ActionKind::TimeScale:
    case ActionKind::HoldSpeed: return 10;
    case ActionKind::RestoreVitals: return 11;
    case ActionKind::FreezePlayer: return 13;
    case ActionKind::CleanPlayer: return 16;
    case ActionKind::PerfectAccuracy: return 19;
    default:
        return -1;
    }
}
constexpr bool extra_available(std::uint32_t mask, ActionKind k) noexcept {
    int i = extra_index(k);
    if (k == ActionKind::HoldWeather) return (mask & (3u << 7)) == (3u << 7);
    if (k == ActionKind::CleanPlayer) return (mask & (3u << 16)) == (3u << 16);
    if (k == ActionKind::RestoreVitals) return (mask & (3u << 11)) == (3u << 11);
    if (k == ActionKind::PerfectAccuracy) return (mask & (3u << 18)) == (3u << 18);
    return i < 0 || (mask & (1u << i)) != 0;
}
inline constexpr Anchor ragdoll_anchor{"SET_PED_CAN_RAGDOLL", 0xA95AB1D54ED7C88FULL, 0x04BD83B0};

inline constexpr std::array wanted_anchors{Anchor{"GET_MAX_WANTED_LEVEL", 0x1D4867B52FB3052EULL, 0x03E86760},
                                           Anchor{"SET_MAX_WANTED_LEVEL", 0x11DC91E6D75B42D3ULL, 0x03E90B70}};


inline constexpr std::array heat_anchors{
    Anchor{"GET_WANTED_SCORE", 0xB7E09B7422A029FEULL, 0x03E88620},
    Anchor{"CANCEL_ALL_POLICE_REPORTS", 0x898F4E904B06F050ULL, 0x04BF26C0}};
inline Result<int> read_wanted_score(Invoker& inv, Guid ped) noexcept {
    auto r = inv.invoke<int>(heat_anchors[0].hash, ped);
    if (r && r.value < 0)
        return {Error::backend_fault, 0};
    return r;
}
struct WantedClearResult {
    bool cleared = false, reports_cancelled = false, score_known = false;
    int score = -1;
};
inline WantedClearResult clear_wanted_and_reports(Invoker& inv, Guid ped,
                                                   const GameSnapshot& s) noexcept {
    WantedClearResult out;
    if (!valid_ped(ped) || !s.player_valid || !s.extras_valid || s.health <= 0)
        return out;
    out.cleared = bool(inv.invoke<void>(player_anchors[6].hash, ped));
    if (!out.cleared)
        return out;
    if (s.police_reports_available)
        out.reports_cancelled = bool(inv.invoke<void>(heat_anchors[1].hash));
    if (s.wanted_score_available) {
        auto score = read_wanted_score(inv, ped);
        out.score_known = bool(score);
        if (score)
            out.score = score.value;
    }
    return out;
}
inline Result<int> read_wanted_cap(Invoker& inv) noexcept {
    auto r = inv.invoke<int>(wanted_anchors[0].hash);
    if (r && (r.value < 0 || r.value > 6))
        return {Error::backend_fault, 0};
    return r;
}


struct WantedCap {
    int saved = -1;
    bool active() const noexcept {
        return saved >= 0;
    }
    bool set(Invoker& inv, bool on) noexcept {
        auto cur = read_wanted_cap(inv);
        if (!cur)
            return false;
        if (on) {
            if (active())
                return cur.value == 0;
            if (cur.value == 0)
                return false;
            saved = cur.value;
            if (!inv.invoke<void>(wanted_anchors[1].hash, 0))
                return false;
            auto after = read_wanted_cap(inv);
            return after && after.value == 0;
        }
        if (!active())
            return true;
        if (cur.value != 0) {
            saved = -1;
            return true;
        }
        const int original = saved;
        if (!inv.invoke<void>(wanted_anchors[1].hash, original))
            return false;
        auto after = read_wanted_cap(inv);
        if (!after || after.value != original)
            return false;
        saved = -1;
        return true;
    }
    bool observe(int current) noexcept {
        if (active() && current != 0) {
            saved = -1;
            return false;
        }
        return true;
    }
};
inline bool read_extras(Invoker& inv, Guid ped, GameSnapshot& s) noexcept {
    auto max = inv.invoke<int>(player_anchors[0].hash, ped, false);
    auto vis = inv.invoke<bool>(player_anchors[4].hash, ped);
    auto wanted = inv.invoke<int>(player_anchors[5].hash, ped);
    if (!max || !vis || !wanted || max.value <= 0 || max.value > 1000000 || wanted.value < 0 ||
        wanted.value > 6)
        return false;
    s.max_health = max.value;
    s.visible = vis.value;
    s.wanted = wanted.value;
    s.extras_valid = true;
    return true;
}
inline bool valid_action(PlayerAction a) noexcept {
    switch (a.kind) {
    case ActionKind::Heal:
    case ActionKind::God:
    case ActionKind::Visible:
    case ActionKind::ClearWanted:
    case ActionKind::NeverWanted:
        return true;
    case ActionKind::Ragdoll:
    case ActionKind::Seatbelt:
    case ActionKind::InfiniteAmmo:
    case ActionKind::RefillAmmo:
    case ActionKind::PerfectAccuracy:
        return true;
    case ActionKind::Heading:
        return std::isfinite(a.x) && a.x >= 0 && a.x <= 360;
    case ActionKind::TeleportWaypoint:
    case ActionKind::PauseClock:
    case ActionKind::ResetWeather:
    case ActionKind::RestoreVitals:
    case ActionKind::FreezePlayer:
    case ActionKind::CleanPlayer:
    case ActionKind::AutoHeal:
    case ActionKind::UndoTeleport: return true;
    case ActionKind::SetClock:
        return a.x >= 0 && a.x <= 23 && std::floor(a.x) == a.x && a.y >= 0 && a.y <= 59 && std::floor(a.y) == a.y;
    case ActionKind::HoldWeather:
        if (!a.on) return true;
        [[fallthrough]];
    case ActionKind::SetWeather:
        return a.x >= 0 && a.x < std::size(weather_keys) && std::floor(a.x) == a.x;
    case ActionKind::SetRain: return a.x >= 0 && a.x <= 1;
    case ActionKind::HoldSpeed:
        if (!a.on) return true;
        [[fallthrough]];
    case ActionKind::TimeScale: return a.x >= .1f && a.x <= 1;
    case ActionKind::HealthPercent:
        return std::isfinite(a.x) && a.x >= 1 && a.x <= 100;
    case ActionKind::TeleportGround:
    case ActionKind::Teleport:
        return valid_coords({a.x, a.y, a.z, 0}) && std::abs(a.x) <= 20000 && std::abs(a.y) <= 20000 &&
               std::abs(a.z) <= 3000;
    default:
        return false;
    }
}


struct AccuracyOverride {
    Guid owner{};
    int original = -1;
    bool active = false;

    void forget() noexcept {
        owner = {};
        original = -1;
        active = false;
    }
    bool set(Invoker& inv, Guid ped, bool on) noexcept {
        if (!valid_ped(ped)) return false;
        constexpr auto get_hash = extra_player_anchors[18].hash;
        constexpr auto set_hash = extra_player_anchors[19].hash;
        if (on) {
            if (active && owner.low == ped.low && owner.high == ped.high) {
                auto current = inv.invoke<int>(get_hash, ped);
                if (!current || current.value < 0 || current.value > 100) return false;
                if (current.value == 100) return true;


                if (!inv.invoke<void>(set_hash, ped, 100)) return false;
                auto verify = inv.invoke<int>(get_hash, ped);
                if (!verify || verify.value != 100) {
                    (void)inv.invoke<void>(set_hash, ped, current.value);
                    return false;
                }
                original = current.value;
                return true;
            }
            auto current = inv.invoke<int>(get_hash, ped);
            if (!current || current.value < 0 || current.value > 100) return false;
            if (!inv.invoke<void>(set_hash, ped, 100)) return false;
            auto verify = inv.invoke<int>(get_hash, ped);
            if (!verify || verify.value != 100) {
                (void)inv.invoke<void>(set_hash, ped, current.value);
                return false;
            }
            owner = ped;
            original = current.value;
            active = true;
            return true;
        }
        if (!active) return true;
        if (owner.low != ped.low || owner.high != ped.high) {
            forget();
            return true;
        }
        auto current = inv.invoke<int>(get_hash, ped);
        if (!current || current.value < 0 || current.value > 100) return false;
        if (current.value != 100) {
            forget();
            return true;
        }
        if (!inv.invoke<void>(set_hash, ped, original)) return false;
        auto verify = inv.invoke<int>(get_hash, ped);
        if (!verify || verify.value != original) return false;
        forget();
        return true;
    }
};

inline bool execute_action(Invoker& inv, Guid ped, PlayerAction a, const GameSnapshot& s,
                           AccuracyOverride* accuracy = nullptr) noexcept {
    if (!valid_ped(ped) || !valid_action(a) || !s.player_valid || !s.extras_valid || s.health <= 0)
        return false;
    if (!extra_available(s.player_extra_mask, a.kind))
        return false;
    const int i = extra_index(a.kind);
    const auto h = i >= 0 ? extra_player_anchors[static_cast<std::size_t>(i)].hash : 0;
    switch (a.kind) {
    case ActionKind::SetClock:
        return bool(inv.invoke<void>(h, static_cast<int>(a.x), static_cast<int>(a.y), 0, false));
    case ActionKind::PauseClock: return bool(inv.invoke<void>(h, a.on, false));
    case ActionKind::SetWeather:
        return bool(inv.invoke<void>(h, joaat(weather_keys[static_cast<int>(a.x)]), true, false, true, 0.f, false, false));
    case ActionKind::ResetWeather: return bool(inv.invoke<void>(h));
    case ActionKind::SetRain:
    case ActionKind::TimeScale: return bool(inv.invoke<void>(h, a.x));
    case ActionKind::CleanPlayer:
        return bool(inv.invoke<void>(h, ped)) && bool(inv.invoke<void>(extra_player_anchors[17].hash, ped));
    case ActionKind::AutoHeal: return false;
    case ActionKind::FreezePlayer: return !s.in_vehicle && bool(inv.invoke<void>(h, ped, a.on));
    case ActionKind::RestoreVitals: {

        std::array<float, 6> maxima{};
        for (int j = 0; j < 6; ++j) {
            auto r = inv.invoke<float>(h, ped, j);
            if (!r || !std::isfinite(r.value) || r.value > 100000.f) return false;
            maxima[j] = r.value;
        }
        if (!inv.invoke<void>(player_anchors[1].hash, ped, s.max_health, Guid{}, false, false)) return false;
        for (int j = 0; j < 6; ++j)
            if (maxima[j] > 0 && !inv.invoke<void>(extra_player_anchors[12].hash, ped, maxima[j], j)) return false;
        return true;
    }
    case ActionKind::InfiniteAmmo:
        return bool(inv.invoke<void>(h, ped, a.on));
    case ActionKind::Seatbelt:
        return bool(inv.invoke<void>(h, ped, a.on ? 1 : 0));
    case ActionKind::Heading:
        return !s.in_vehicle && bool(inv.invoke<void>(h, ped, a.x));
    case ActionKind::RefillAmmo:
        return bool(inv.invoke<void>(h, ped));
    case ActionKind::PerfectAccuracy:
        return accuracy && accuracy->set(inv, ped, a.on);
    case ActionKind::Heal:
        return bool(inv.invoke<void>(player_anchors[1].hash, ped, s.max_health, Guid{}, false, false));
    case ActionKind::HealthPercent:
        return bool(inv.invoke<void>(player_anchors[1].hash, ped,
                                     std::max(1, static_cast<int>(s.max_health * a.x / 100.f)), Guid{}, false,
                                     false));
    case ActionKind::Ragdoll:
        return s.ragdoll_available && bool(inv.invoke<void>(ragdoll_anchor.hash, ped, a.on));
    case ActionKind::God:
        return bool(inv.invoke<void>(player_anchors[2].hash, ped, a.on));
    case ActionKind::Visible:
        return bool(inv.invoke<void>(player_anchors[3].hash, ped, a.on));
    case ActionKind::ClearWanted:
        return bool(inv.invoke<void>(player_anchors[6].hash, ped));
    case ActionKind::NeverWanted:
        return false;
    case ActionKind::TeleportGround:
    case ActionKind::Teleport:
        return false;
    default:
        return false;
    }
}

inline feedback::Verification verify_player_apply(Invoker& inv,Guid ped,PlayerAction a,const GameSnapshot& s) noexcept {
    using V=feedback::Verification;
    switch(a.kind){
    case ActionKind::Heal:case ActionKind::HealthPercent:{
        auto hp=inv.invoke<int>(anchors[5].hash,ped);if(!hp)return V::Unavailable;
        int expected=a.kind==ActionKind::Heal?s.max_health:std::max(1,static_cast<int>(s.max_health*a.x/100.f));
        return hp.value==expected?V::Match:V::Mismatch;
    }
    case ActionKind::Visible:{auto v=inv.invoke<bool>(player_anchors[4].hash,ped);return !v?V::Unavailable:v.value==a.on?V::Match:V::Mismatch;}
    case ActionKind::Heading:{auto v=inv.invoke<float>(anchors[6].hash,ped);return !v||!std::isfinite(v.value)?V::Unavailable:std::abs(std::remainder(v.value-a.x,360.f))<2.f?V::Match:V::Mismatch;}
    case ActionKind::SetClock:{auto h=inv.invoke<int>(extra_player_anchors[14].hash);auto m=inv.invoke<int>(extra_player_anchors[15].hash);return !h||!m?V::Unavailable:h.value==static_cast<int>(a.x)&&m.value==static_cast<int>(a.y)?V::Match:V::Mismatch;}
    default:return V::Unavailable;
    }
}

}

#pragma once
#include "read_only.hpp"
#include <algorithm>
#include "../game_api.hpp"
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
// Optional independently validated reference-derived natives. Missing anchors do not disable existing
// actions.
inline constexpr std::array extra_player_anchors{
    Anchor{"SET_PED_CAN_BE_KNOCKED_OFF_VEHICLE", 0xE4B883B7859ACA96ULL, 0x04BF8DA0},
    Anchor{"SET_ENTITY_HEADING", 0xBA3B9AE430D463F9ULL, 0x03C13B80},
    Anchor{"SET_PED_INFINITE_AMMO_CLIP", 0x494358BE0455E1F9ULL, 0x04A90C30},
    Anchor{"_REFILL_AMMO_IN_CURRENT_PED_WEAPON", 0x543FAA0BF5D54848ULL, 0x04A8CA20},
    Anchor{"_GIVE_WEAPON_COLLECTION_TO_PED", 0x338DA2FB7665FB50ULL, 0x04A87EA0}};
inline constexpr std::array<std::uint32_t, 4> weapon_sets{0xFCAFBFAA, 0x8FC3EC57, 0x487FAADF, 0xDCEF21B9};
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
    case ActionKind::GiveWeaponSet:
    case ActionKind::GiveAllWeapons:
        return 4;
    default:
        return -1;
    }
}
constexpr bool extra_available(std::uint32_t mask, ActionKind k) noexcept {
    int i = extra_index(k);
    return i < 0 || (mask & (1u << i)) != 0;
}
inline constexpr Anchor ragdoll_anchor{"SET_PED_CAN_RAGDOLL", 0xA95AB1D54ED7C88FULL, 0x04BD83B0};
// Additional optional anchors: Scarlett TSV and ViceHook agree on signatures.
inline constexpr std::array wanted_anchors{Anchor{"GET_MAX_WANTED_LEVEL", 0x1D4867B52FB3052EULL, 0x03E86760},
                                           Anchor{"SET_MAX_WANTED_LEVEL", 0x11DC91E6D75B42D3ULL, 0x03E90B70}};
inline Result<int> read_wanted_cap(Invoker& inv) noexcept {
    auto r = inv.invoke<int>(wanted_anchors[0].hash);
    if (r && (r.value < 0 || r.value > 6))
        return {Error::backend_fault, 0};
    return r;
}
// Global cap ownership is retained across character swaps; don't restore over
// a different cap installed by a mission or another mod.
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
                return false; // already suppressed by another owner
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
    case ActionKind::GiveAllWeapons:
        return true;
    case ActionKind::Heading:
        return std::isfinite(a.x) && a.x >= 0 && a.x <= 360;
    case ActionKind::GiveWeaponSet:
        return std::isfinite(a.x) && a.x >= 0 && a.x < 4 && std::floor(a.x) == a.x;
    case ActionKind::HealthPercent:
        return std::isfinite(a.x) && a.x >= 1 && a.x <= 100;
    case ActionKind::Teleport:
        return valid_coords({a.x, a.y, a.z, 0}) && std::abs(a.x) <= 20000 && std::abs(a.y) <= 20000 &&
               std::abs(a.z) <= 3000;
    default:
        return false;
    }
}
inline bool execute_action(Invoker& inv, Guid ped, PlayerAction a, const GameSnapshot& s) noexcept {
    if (!valid_ped(ped) || !valid_action(a) || !s.player_valid || !s.extras_valid || s.health <= 0)
        return false;
    if (!extra_available(s.player_extra_mask, a.kind))
        return false;
    const int i = extra_index(a.kind);
    const auto h = i >= 0 ? extra_player_anchors[static_cast<std::size_t>(i)].hash : 0;
    switch (a.kind) {
    case ActionKind::InfiniteAmmo:
        return bool(inv.invoke<void>(h, ped, a.on));
    case ActionKind::Seatbelt:
        return bool(inv.invoke<void>(h, ped, a.on ? 1 : 0));
    case ActionKind::Heading:
        return !s.in_vehicle && bool(inv.invoke<void>(h, ped, a.x));
    case ActionKind::RefillAmmo:
        return bool(inv.invoke<void>(h, ped));
    case ActionKind::GiveWeaponSet:
        return bool(inv.invoke<void>(h, ped, weapon_sets[static_cast<std::size_t>(a.x)], joaat("loadout")));
    case ActionKind::GiveAllWeapons:
        for (auto key : weapon_sets)
            if (!inv.invoke<void>(h, ped, key, joaat("loadout")))
                return false;
        return true;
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
        return false; // handled by the script-owned WantedCap policy
    case ActionKind::Teleport:
        return !s.in_vehicle && bool(inv.invoke<void>(player_anchors[7].hash, ped, Vec3{a.x, a.y, a.z, 0},
                                                      true, false, false, false, -1.0f));
    default:
        return false;
    }
}
} // namespace aurora::native

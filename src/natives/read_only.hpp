#pragma once
#include "invoker.hpp"
#include <array>
#include <cmath>
namespace aurora::native {
// Scarlett 1.0.2.1: hash and RVA independently matched against the supplied
// GTA6Master handler TSV. RVA is a validation check, never a lookup fallback.
struct Anchor {
    const char* name;
    Hash hash;
    std::uint32_t rva;
};
inline constexpr std::array anchors{Anchor{"PLAYER_PED_ID", 0x6471F11FF69D8A77ULL, 0x04504480},
                                    Anchor{"GET_FRAME_COUNT", 0x030EFF3E882056A7ULL, 0x03E85700},
                                    Anchor{"GET_ID_OF_THIS_THREAD", 0x9410969FAAADA3CBULL, 0x04468FF0},
                                    Anchor{"GET_GAME_TIMER", 0x582C0998B0981713ULL, 0x03E85810},
                                    Anchor{"GET_ENTITY_COORDS", 0x6C660BB25792A0F9ULL, 0x03C09D00},
                                    Anchor{"GET_ENTITY_HEALTH", 0x158C3F087DC97878ULL, 0x03C09F50},
                                    Anchor{"GET_ENTITY_HEADING", 0x91D0AAF83DCF226AULL, 0x03C09ED0},
                                    Anchor{"GET_ENTITY_MODEL", 0x6DEF2C9A2589560CULL, 0x03C0A460},
                                    Anchor{"IS_PED_IN_ANY_VEHICLE", 0xE2DA35F466854298ULL, 0x04BF5E90},
                                    Anchor{"PLAYER_ID", 0x26A8372BB81C7A4FULL, 0x04501320}};
inline constexpr std::uint32_t expected_build = 1794606036;
struct PlayerReadout {
    Guid ped{};
    Vec3 coords{};
    int health{};
    float heading{};
    std::uint32_t model{};
    bool in_vehicle{};
};
inline bool valid_ped(Guid p) noexcept {
    return p.low || p.high;
}
inline bool valid_coords(Vec3 v) noexcept {
    return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z) && std::abs(v.x) < 1e7f &&
           std::abs(v.y) < 1e7f && std::abs(v.z) < 1e7f;
}
// A deliberately bounded read-only allowlist. Player ID is catalogued but its
// uncertain result ABI is not invoked in this first revision.
inline bool read_player(Invoker& inv, Guid ped, PlayerReadout& out) noexcept {
    if (!valid_ped(ped))
        return false;
    const auto pos = inv.invoke<Vec3>(anchors[4].hash, ped, true);
    if (!pos || !valid_coords(pos.value))
        return false;
    const auto hp = inv.invoke<int>(anchors[5].hash, ped);
    if (!hp || hp.value < 0 || hp.value > 1000000)
        return false;
    const auto angle = inv.invoke<float>(anchors[6].hash, ped);
    if (!angle || !std::isfinite(angle.value) || std::abs(angle.value) > 36000)
        return false;
    const auto model = inv.invoke<std::uint32_t>(anchors[7].hash, ped);
    if (!model)
        return false;
    const auto vehicle = inv.invoke<bool>(anchors[8].hash, ped, false, false, false);
    if (!vehicle)
        return false;
    out = {ped, pos.value, hp.value, angle.value, model.value, vehicle.value};
    return true;
}
} // namespace aurora::native

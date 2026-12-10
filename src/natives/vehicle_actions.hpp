#pragma once
#include "player_actions.hpp"
#include <charconv>
#include <string_view>
namespace aurora::native {
enum VIndex : std::size_t {
    VCurrent,
    VExists,
    VSpeed,
    VEngineHealth,
    VBodyHealth,
    VRepair,
    VWash,
    VEngine,
    VLights,
    VForward,
    VGround,
    VStrong,
    VTyres,
    VDamage,
    VPower,
    VTopSpeed,
    VGravity,
    VHandbrake,
    VCloseDoors,
    VForwardVector,
    VIsVehicle,
    VLoaded,
    VRequest,
    VRelease,
    VCreate,
    VSeat,
    VUnfreeze
};
inline constexpr std::array vehicle_anchors{
    Anchor{"GET_VEHICLE_PED_IS_USING", 0xE5D157829F6B52FEULL, 0x04BF5050},
    Anchor{"DOES_ENTITY_EXIST", 0xD1F0E9882BD42914ULL, 0x03C07510},
    Anchor{"GET_ENTITY_SPEED", 0x5ACC207E04945AEFULL, 0x03C0A900},
    Anchor{"GET_VEHICLE_ENGINE_HEALTH", 0xBC4DDF7E6F240053ULL, 0x04A865D0},
    Anchor{"GET_VEHICLE_BODY_HEALTH", 0x81CC3E91BDEEC47AULL, 0x04A86150},
    Anchor{"SET_VEHICLE_FIXED", 0x562E51A9867EED7DULL, 0x04A93300},
    Anchor{"SET_VEHICLE_DIRT_LEVEL", 0x116EA2F58A73CB9FULL, 0x04A92AA0},
    Anchor{"SET_VEHICLE_ENGINE_ON", 0x3465D18749B305EBULL, 0x04A93160},
    Anchor{"SET_VEHICLE_LIGHTS", 0x6AD351829D60F5F1ULL, 0x04A93C10},
    Anchor{"SET_VEHICLE_FORWARD_SPEED", 0x60ED09180606D50BULL, 0x04A933C0},
    Anchor{"SET_VEHICLE_ON_GROUND_PROPERLY", 0xFE1F80AD8D9CCCDAULL, 0x04A94020},
    Anchor{"SET_VEHICLE_STRONG", 0x36077FC254CEAAEAULL, 0x04A949C0},
    Anchor{"SET_VEHICLE_TYRES_CAN_BURST", 0xCAEF901A142F5B16ULL, 0x04A94D40},
    Anchor{"SET_VEHICLE_CAN_BE_VISIBLY_DAMAGED", 0x17EEABE3B407ECE5ULL, 0x04A92270},
    Anchor{"SET_VEHICLE_CHEAT_POWER_INCREASE", 0xAD41E5E73182066BULL, 0x04A92630},
    Anchor{"MODIFY_VEHICLE_TOP_SPEED", 0x8B353295CA526C73ULL, 0x04A8BE20},
    Anchor{"SET_VEHICLE_GRAVITY", 0x588ADBCC60B33179ULL, 0x04A934E0},
    Anchor{"SET_VEHICLE_HANDBRAKE", 0x3B1668EF6E41AE51ULL, 0x04A93540},
    Anchor{"SET_VEHICLE_DOORS_SHUT", 0xA4EE0DA55B00329BULL, 0x04A93040},
    Anchor{"GET_ENTITY_FORWARD_VECTOR", 0xA44F6468DBED263FULL, 0x03C09E60},
    Anchor{"IS_MODEL_A_VEHICLE", 0xD21824F5CAB09D98ULL, 0x04460540},
    Anchor{"HAS_MODEL_LOADED", 0x622A2E49ED7C4747ULL, 0x044695E0},
    Anchor{"REQUEST_MODEL", 0x9DB903CF05D701C5ULL, 0x04461060},
    Anchor{"SET_MODEL_AS_NO_LONGER_NEEDED", 0xD742B065B5269106ULL, 0x04460770},
    Anchor{"VI_CREATE_VEHICLE_ASYNC", 0xE964952958DEF7B3ULL, 0x04A80260},
    Anchor{"SET_PED_INTO_VEHICLE", 0x61E3F9C208A4F29DULL, 0x04BF8EA0},
    Anchor{"FREEZE_ENTITY_POSITION", 0x294E68AB82610485ULL, 0x03C08A00}};
inline constexpr std::array vehicle_extra_anchors{
    Anchor{"SET_VEHICLE_DOOR_OPEN", 0x5B98DBEDAAF31C6DULL, 0x04A92E20},
    Anchor{"SET_VEHICLE_DOOR_SHUT", 0xE02F15F695C3DB46ULL, 0x04A92E90},
    Anchor{"SET_VEHICLE_ENGINE_HEALTH", 0x74B9AB107423A466ULL, 0x04A93100},
    Anchor{"SET_VEHICLE_HAS_BEEN_OWNED_BY_PLAYER", 0x12C6863A44A5C057ULL, 0x04A935A0},
    Anchor{"SET_VEHICLE_IS_STOLEN", 0x200DA36593CD037EULL, 0x04A93AF0},
    Anchor{"SET_VEHICLE_DOORS_LOCKED", 0xF8A2AA2669087595ULL, 0x04A92FE0}};
inline constexpr std::size_t vehicle_modifier_count = VForwardVector;
inline constexpr Hash vh(VIndex i) noexcept {
    return vehicle_anchors[i].hash;
}
inline bool same(Guid a, Guid b) noexcept {
    return a.low == b.low && a.high == b.high;
}
inline std::uint64_t parse_model(std::string_view s) noexcept {
    if (s.size() > 2 && s[0] == '0' && (s[1] == 'x' || s[1] == 'X'))
        s.remove_prefix(2);
    if (s.empty() || s.size() > 16)
        return 0;
    std::uint64_t v{};
    auto result = std::from_chars(s.data(), s.data() + s.size(), v, 16);
    return result.ec == std::errc{} && result.ptr == s.data() + s.size() ? v : 0;
}
inline bool valid_vehicle_action(VehicleAction a) noexcept {
    if (!std::isfinite(a.value))
        return false;
    switch (a.kind) {
    case VehicleKind::Repair:
    case VehicleKind::Wash:
    case VehicleKind::Engine:
    case VehicleKind::Ground:
    case VehicleKind::Protection:
    case VehicleKind::Gravity:
    case VehicleKind::Handbrake:
    case VehicleKind::CloseDoors:
        return true;
    case VehicleKind::AutoRepair:
    case VehicleKind::MaxPerformance:
    case VehicleKind::RestoreEngine:
    case VehicleKind::MarkOwned:
    case VehicleKind::DoorLock:
    case VehicleKind::AutoProtection:
        return true;
    case VehicleKind::Dirt:
        return a.value >= 0 && a.value <= 1;
    case VehicleKind::Door:
        return a.value >= 0 && a.value <= 5 && std::floor(a.value) == a.value;
    case VehicleKind::Lights:
        return a.value >= 0 && a.value <= 3 && std::floor(a.value) == a.value;
    case VehicleKind::Speed:
        return a.value >= 0 && a.value <= 80;
    case VehicleKind::Power:
        return a.value >= 1 && a.value <= 5;
    case VehicleKind::TopSpeed:
        return a.value >= 0 && a.value <= 100;
    case VehicleKind::Spawn:
        return a.model != 0;
    }
    return false;
}
inline bool read_vehicle(Invoker& inv, Guid ped, GameSnapshot& s) noexcept {
    if (!s.in_vehicle)
        return true;
    auto v = inv.invoke<Guid>(vh(VCurrent), ped, false);
    if (!v)
        return false;
    if (!valid_ped(v.value))
        return true;
    auto exists = inv.invoke<bool>(vh(VExists), v.value);
    if (!exists)
        return false;
    if (!exists.value)
        return true;
    auto model = inv.invoke<std::uint64_t>(anchors[7].hash, v.value);
    auto speed = inv.invoke<float>(vh(VSpeed), v.value);
    auto engine = inv.invoke<float>(vh(VEngineHealth), v.value);
    auto body = inv.invoke<float>(vh(VBodyHealth), v.value);
    if (!model || !speed || !engine || !body || !model.value || !std::isfinite(speed.value) ||
        !std::isfinite(engine.value) || !std::isfinite(body.value))
        return false;
    s.vehicle_valid = true;
    s.vehicle_low = v.value.low;
    s.vehicle_high = v.value.high;
    s.vehicle_model = model.value;
    s.vehicle_speed = speed.value;
    s.engine_health = engine.value;
    s.body_health = body.value;
    return true;
}
inline bool modify_vehicle(Invoker& inv, Guid v, VehicleAction a) noexcept {
    if (!valid_ped(v) || !valid_vehicle_action(a))
        return false;
    switch (a.kind) {
    case VehicleKind::Repair:
        return bool(inv.invoke<void>(vh(VRepair), v));
    case VehicleKind::Wash:
        return bool(inv.invoke<void>(vh(VWash), v, 0.0f));
    case VehicleKind::Dirt:
        return bool(inv.invoke<void>(vh(VWash), v, a.value));
    case VehicleKind::RestoreEngine:
        return bool(inv.invoke<void>(vehicle_extra_anchors[2].hash, v, 1000.f));
    case VehicleKind::MarkOwned:
        // These flags do not register a vehicle in a garage or prove sale eligibility.
        return bool(inv.invoke<void>(vehicle_extra_anchors[3].hash, v, true)) &&
               bool(inv.invoke<void>(vehicle_extra_anchors[4].hash, v, false));
    case VehicleKind::DoorLock:
        return bool(inv.invoke<void>(vehicle_extra_anchors[5].hash, v, a.on ? 2 : 1));
    case VehicleKind::Door:
        return a.on ? bool(inv.invoke<void>(vehicle_extra_anchors[0].hash, v, static_cast<int>(a.value),
                                            false, false))
                    : bool(inv.invoke<void>(vehicle_extra_anchors[1].hash, v, static_cast<int>(a.value),
                                            false));
    case VehicleKind::Engine:
        return bool(inv.invoke<void>(vh(VEngine), v, a.on, true, false));
    case VehicleKind::Lights:
        return bool(inv.invoke<void>(vh(VLights), v, static_cast<int>(a.value)));
    case VehicleKind::Speed:
        return bool(inv.invoke<void>(vh(VForward), v, a.value, false));
    case VehicleKind::Ground: {
        auto r = inv.invoke<bool>(vh(VGround), v, true, 0, false);
        return r && r.value;
    }
    case VehicleKind::Protection:
        return bool(inv.invoke<void>(player_anchors[2].hash, v, a.on)) &&
               bool(inv.invoke<void>(vh(VStrong), v, a.on)) && bool(inv.invoke<void>(vh(VTyres), v, !a.on)) &&
               bool(inv.invoke<void>(vh(VDamage), v, !a.on));
    case VehicleKind::MaxPerformance:
        return modify_vehicle(inv, v, {VehicleKind::Repair}) &&
               modify_vehicle(inv, v, {VehicleKind::Power, false, 5.f}) &&
               modify_vehicle(inv, v, {VehicleKind::TopSpeed, false, 40.f}) &&
               modify_vehicle(inv, v, {VehicleKind::Protection, true});
    case VehicleKind::Power:
        return bool(inv.invoke<void>(vh(VPower), v, a.value));
    case VehicleKind::TopSpeed:
        return bool(inv.invoke<void>(vh(VTopSpeed), v, a.value));
    case VehicleKind::Gravity:
        return bool(inv.invoke<void>(vh(VGravity), v, a.on));
    case VehicleKind::Handbrake:
        return bool(inv.invoke<void>(vh(VHandbrake), v, a.on));
    case VehicleKind::CloseDoors:
        return bool(inv.invoke<void>(vh(VCloseDoors), v, true));
    default:
        return false;
    }
}
// Called once at terminal async creation, before ground placement or seating.
// A valid spawn remains usable if an optional ownership handler is unavailable.
enum class SpawnClaim { Invalid, Skipped, Sent, Failed };
inline SpawnClaim claim_spawn(Invoker& inv, Guid v, std::uint64_t model, bool allow) noexcept {
    if (!valid_ped(v) || !model)
        return SpawnClaim::Invalid;
    auto exists = inv.invoke<bool>(vh(VExists), v);
    if (!exists || !exists.value)
        return SpawnClaim::Invalid;
    auto actual = inv.invoke<std::uint64_t>(anchors[7].hash, v);
    if (!actual || actual.value != model)
        return SpawnClaim::Invalid;
    if (!allow)
        return SpawnClaim::Skipped;
    return modify_vehicle(inv, v, {VehicleKind::MarkOwned}) ? SpawnClaim::Sent : SpawnClaim::Failed;
}
// After creation, validate the full entity identity and model again on each
// attempt. Unfreeze once; do not repeatedly change position or force velocity.
enum class GroundResult { Placed, Retry, Invalid, Fault };
inline GroundResult settle_spawn(Invoker& inv, Guid v, std::uint64_t model, bool first) noexcept {
    if (!valid_ped(v) || !model)
        return GroundResult::Invalid;
    auto exists = inv.invoke<bool>(vh(VExists), v);
    if (!exists)
        return GroundResult::Fault;
    if (!exists.value)
        return GroundResult::Invalid;
    auto actual = inv.invoke<std::uint64_t>(anchors[7].hash, v);
    if (!actual)
        return GroundResult::Fault;
    if (actual.value != model)
        return GroundResult::Invalid;
    if (first && !inv.invoke<void>(vh(VUnfreeze), v, false))
        return GroundResult::Fault;
    auto r = inv.invoke<bool>(vh(VGround), v, true, 0, false);
    if (!r)
        return GroundResult::Fault;
    return r.value ? GroundResult::Placed : GroundResult::Retry;
}
// Scarlett vehicle creation task descriptor, 96 bytes + cancellation/type cells.
inline std::array<std::uint64_t, 14> vehicle_cells(std::uint64_t model, Vec3 pos, float heading,
                                                   std::uint32_t token) noexcept {
    std::array<std::uint64_t, 14> c{};
    c[0] = model;
    c[3] = 0xFFFFFFFF00000000ULL;
    std::memcpy(c.data() + 4, &pos, 12);
    std::memcpy(c.data() + 6, &heading, 4);
    c[7] = 0x10100;
    c[10] = 0xBF80000000000000ULL;
    c[13] = token;
    return c;
}
inline Result<std::uint64_t> create_vehicle(Invoker& inv, std::uint64_t model, Vec3 pos, float heading,
                                            std::uint32_t token) noexcept {
    if (!model || !token || !valid_coords(pos) || !std::isfinite(heading))
        return {};
    auto c = vehicle_cells(model, pos, heading, token);
    return inv.invoke<std::uint64_t>(vh(VCreate), c[0], c[1], c[2], c[3], c[4], c[5], c[6], c[7], c[8], c[9],
                                     c[10], c[11], c[12], c[13]);
}
// Only terminal status 5 permits releasing the managed task. The raw task
// address must first be resolved from the strong handle on the owning script.
inline bool terminal_vehicle_task(const std::uint64_t (&words)[8]) noexcept {
    return ((words[2] >> 16) & 0xff) == 5;
}
inline bool spawn_position(Vec3 origin, Vec3 forward, Vec3& out) noexcept {
    float length = std::sqrt(forward.x * forward.x + forward.y * forward.y);
    if (!valid_coords(origin) || !valid_coords(forward) || !std::isfinite(length) || length < 0.25f ||
        length > 2.0f)
        return false;
    out = {origin.x + 8.f * forward.x / length, origin.y + 8.f * forward.y / length, origin.z + 0.5f, 0};
    return valid_coords(out);
}
} // namespace aurora::native

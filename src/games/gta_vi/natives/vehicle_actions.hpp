#pragma once
#include "player_actions.hpp"
#include "games/gta_vi/catalogues/vehicle_models.hpp"
#include "games/gta_vi/features/vehicle/neon.hpp"
#include <charconv>
#include <optional>
#include <string_view>
#include <vector>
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
enum VehicleFeatureIndex : std::size_t { VImmobilizerA, VImmobilizerB, VFuelSet, VFuelMinimum, VRemovePart };
inline constexpr std::array vehicle_feature_anchors{
    Anchor{"_0xE0EF4FFB6A7C23C7", 0xE0EF4FFB6A7C23C7ULL, 0x04A93EA0},
    Anchor{"_0xEF7185CF3B34C7C6", 0xEF7185CF3B34C7C6ULL, 0x04A93F00},
    Anchor{"SET_PETROL_LEVEL_FRACTION", 0x27AF2B2CB362AC7BULL, 0x04A90D90},
    Anchor{"SET_MIN_PETROL_LEVEL_FRACTION", 0x6B5AE56CDDA2D72AULL, 0x04A905B0},
    Anchor{"_0xBAF45734DD937C4E", 0xBAF45734DD937C4EULL, 0x04A8CF40}};
inline constexpr std::uint32_t tracker_items[] = {0x8BC8BE8Du, 0x3A402C7Eu, 0xBCD8A25Fu, 0x6CFDDD3Eu, 0x2147F71Cu};
inline constexpr std::uint32_t tracker_slot = 0x8C570222u;
enum VehicleTrackerNativeIndex : std::size_t { VTrackerPossible, VTrackerApplyPreset, VTrackerItems };
inline constexpr std::array vehicle_tracker_anchors{
    Anchor{"_GET_POSSIBLE_PRESETS_FOR_VEHICLE", 0xC16C62D9131B10A7ULL, 0x04A85620},
    Anchor{"_APPLY_VEHICLE_PRESET_BY_HASH", 0x6641A3E95C5A9BCFULL, 0x04A7E950},
    Anchor{"_GET_MOD_ITEMS_ON_VEHICLE", 0xA94B764BC661FD57ULL, 0x04A844F0}};
enum VehiclePhysicsNativeIndex : std::size_t { VApplyForce, VIsInAir, VIsInWater, VGetUpright, VGetDriver };
inline constexpr std::array vehicle_physics_anchors{
    Anchor{"APPLY_FORCE_TO_ENTITY_CENTER_OF_MASS", 0xACCB24C8CE258313ULL, 0x03C057C0},
    Anchor{"IS_ENTITY_IN_AIR", 0xB68DFF497791C813ULL, 0x03C0DED0},
    Anchor{"IS_ENTITY_IN_WATER", 0x53BB98DC221A3EDAULL, 0x03C0E0A0},
    Anchor{"GET_ENTITY_UPRIGHT_VALUE", 0xAE9F3C41A9C67419ULL, 0x03C0AA40},
    Anchor{"GET_PED_IN_VEHICLE_SEAT", 0x8F49AC9944BF22DDULL, 0x04A85110}};

enum VehicleOptionalActionIndex : std::size_t {
    VGetRotation,
    VSetRotation,
    VFixTyre,
    VWander,
    VClearPedTasks,
    VCruiseSpeed,
    VDriverAbility,
    VDriverAggressiveness, VDriveToCoord, VDriveRoadNode, VWaypointActive, VWaypointCoords, VSuppressNeons, VFitVehiclePart, VVehiclePaintRgb, VReadFuel
};
inline constexpr std::array vehicle_optional_action_anchors{
    Anchor{"GET_ENTITY_ROTATION", 0x3CD34B701F635079ULL, 0x03C0A7B0},
    Anchor{"SET_ENTITY_ROTATION", 0x0121BBE16337CEB2ULL, 0x03C14D00},
    Anchor{"SET_VEHICLE_TYRE_FIXED", 0xE96DF8FD94B93678ULL, 0x04A94CE0},
    Anchor{"TASK_VEHICLE_DRIVE_WANDER", 0x62CC82FFB7FEBD6AULL, 0x044C9430},
    Anchor{"CLEAR_PED_TASKS", 0xE9500D321E10C3EDULL, 0x044BD630},
    Anchor{"SET_DRIVE_TASK_CRUISE_SPEED", 0x82CE26F7A3647B42ULL, 0x044C2D50},
    Anchor{"SET_DRIVER_ABILITY", 0xFBD03A3C4E6A0057ULL, 0x04BD6770},
    Anchor{"SET_DRIVER_AGGRESSIVENESS", 0x35EFB1C358CE09F7ULL, 0x04BD6800},


    Anchor{"TASK_VEHICLE_DRIVE_TO_COORD",0x9A6288581D5D55D0ULL,0},
    Anchor{"GET_CLOSEST_VEHICLE_NODE_WITH_HEADING",0x34DBCCABDC3002B3ULL,0},
    Anchor{"IS_WAYPOINT_ACTIVE",0x3954A11BDFD4E440ULL,0},
    Anchor{"_GET_WAYPOINT_COORDS",0x3C0878C4D64CF2F8ULL,0},
    Anchor{"SUPPRESS_NEONS_ON_VEHICLE",0x2D3301DFFC5A2B99ULL,0},
    Anchor{"_APPLY_VEHICLE_MOD_BY_HASH", 0xF8D9720AB9633C40ULL, 0},
    Anchor{"_GET_PURCHASABLE_PAINT_RGB", 0xCC9674C536710C5CULL, 0},
    Anchor{"_GET_VEHICLE_PETROL_CAPACITY_AND_LEVEL",0x9D3825FF88C2ACF0ULL,0}};
inline bool fit_vehicle_part(Invoker& inv,Guid vehicle,std::uint32_t item) noexcept {

    return item&&bool(inv.invoke<void>(vehicle_optional_action_anchors[VFitVehiclePart].hash,vehicle,item,false));
}
inline std::optional<std::uint32_t> purchasable_paint_rgb(Invoker& inv,std::uint32_t item) noexcept {
    if(!item)return std::nullopt;
    alignas(16) std::int32_t r=-1,g=-1,b=-1;
    const auto ok=inv.invoke<bool>(vehicle_optional_action_anchors[VVehiclePaintRgb].hash,item,ptr(&r),ptr(&g),ptr(&b));
    if(!ok||!ok.value||r<0||g<0||b<0||r>255||g>255||b>255)return std::nullopt;
    return (std::uint32_t(r)<<16)|(std::uint32_t(g)<<8)|std::uint32_t(b);
}

inline constexpr std::uint32_t vehicle_flip_ready_mask = (1u << VGetRotation) | (1u << VSetRotation);
inline constexpr std::uint32_t vehicle_cruise_start_ready_mask = (1u << VWander) | (1u << VClearPedTasks) |
    (1u << VCruiseSpeed) | (1u << VDriverAbility) | (1u << VDriverAggressiveness);
inline constexpr std::uint32_t vehicle_cruise_stop_ready_mask = 1u << VClearPedTasks;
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
    case VehicleKind::MarkOwnedRemoveTracker:
    case VehicleKind::TuningSlots:
    case VehicleKind::TuningUpgrade:
    case VehicleKind::TuningRestoreAll:
    case VehicleKind::DoorLock:
    case VehicleKind::AutoProtection:
    case VehicleKind::UnlockNoKey:
    case VehicleKind::Refuel:
    case VehicleKind::InfiniteFuel:
    case VehicleKind::RemoveTracker:
    case VehicleKind::NoKeyOnSpawn:
    case VehicleKind::NoTrackerOnSpawn:
        return true;
    case VehicleKind::TuningParts:
    case VehicleKind::TuningRestore:
        return a.model>0 && a.model<=0xffffffffULL;
    case VehicleKind::TuningPaint:
        return vehicle_tuning::slot_of(a.model)&&vehicle_tuning::item_of(a.model)<=0xffffff;
    case VehicleKind::TuningFit:
        return vehicle_tuning::slot_of(a.model)&&vehicle_tuning::item_of(a.model);
    case VehicleKind::Grip:
        return a.value >= 1.f && a.value <= 5.f;
    case VehicleKind::Jump:
        return a.value >= 1.f && a.value <= 10.f;
    case VehicleKind::InspectPresets:
    case VehicleKind::PresetNext:
    case VehicleKind::PresetPrevious:
    case VehicleKind::FlipUpright:
    case VehicleKind::FixTyres:
    case VehicleKind::OpenAllDoors:
        return true;
    case VehicleKind::SpeedBoost:
        return true;
    case VehicleKind::Cruise:
        return a.value >= 8.3f && a.value <= 55.6f;
    case VehicleKind::NeonApply:
        return vi_neon::valid(a.model);
    case VehicleKind::NeonChannels:
        return (a.model & ~std::uint64_t{0x0f}) == 0;
    case VehicleKind::NeonColour:
        return a.model <= 0x00ffffffu;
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
    case VehicleKind::PresetSelect:
        return a.model>0&&a.model<=0xffffffffULL;
    case VehicleKind::Spawn:
        return a.model != 0&&a.placement==SpawnPlacement::Nearby&&a.spawn_count==1;
    case VehicleKind::SpawnPed:
        return a.model != 0 && a.placement==SpawnPlacement::Nearby && a.spawn_count==1 && !a.on;
    }
    return false;
}
inline bool road_vehicle_model(std::uint64_t key) noexcept {
    const auto* model = find_vehicle_model(key);
    if (!model) return false;
    switch (model->category) {
    case VehicleClass::Boats:
    case VehicleClass::Helicopters:
    case VehicleClass::Planes:
    case VehicleClass::Trailers:
    case VehicleClass::Trains:
        return false;
    default:
        break;
    }
    constexpr std::string_view excluded[] = {"buzzard", "cargobob", "crake", "lazer", "maverick", "polmav", "valkyrie", "coastguard"};
    for (auto token : excluded) {
        const std::string_view name(model->name ? model->name : "");
        for (std::size_t i = 0; i + token.size() <= name.size(); ++i) {
            bool match = true;
            for (std::size_t j = 0; j < token.size(); ++j) {
                const auto c = static_cast<unsigned char>(name[i + j]);
                const char lower = c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : static_cast<char>(c);
                if (lower != token[j]) { match = false; break; }
            }
            if (match) return false;
        }
    }
    return true;
}
inline bool bodyless_vehicle_preset(std::uint32_t preset) noexcept {
    return preset == 0x526BC3A0u || preset == 0x6459677Bu || preset == 0x691E2C3Bu;
}
inline bool select_vehicle_preset(const std::vector<std::uint32_t>& presets,std::uint32_t wanted) noexcept {
    return wanted!=0&&!bodyless_vehicle_preset(wanted)&&std::find(presets.begin(),presets.end(),wanted)!=presets.end();
}
inline bool cycle_vehicle_preset(const std::vector<std::uint32_t>& presets, std::uint32_t current,
                                 bool next, std::uint32_t& selected) noexcept {
    std::size_t count = 0, current_index = 0;
    bool found_current = false;
    for (auto preset : presets) {
        if (!preset || bodyless_vehicle_preset(preset)) continue;
        if (preset == current) { current_index = count; found_current = true; }
        ++count;
    }
    if (!count) return false;
    std::size_t target = 0;
    if (!found_current) target = next ? 0 : count - 1;
    else if (next) target = (current_index + 1) % count;
    else target = (current_index + count - 1) % count;
    std::size_t index = 0;
    for (auto preset : presets) {
        if (!preset || bodyless_vehicle_preset(preset)) continue;
        if (index++ == target) { selected = preset; return true; }
    }
    return false;
}
inline float vehicle_jump_impulse(float height) noexcept {
    if (!std::isfinite(height) || height < 1.f || height > 10.f) return 0.f;
    return std::sqrt(2.f * 9.81f * height);
}
inline bool flip_vehicle_upright(Invoker& inv, Guid vehicle) noexcept {
    if (!valid_ped(vehicle)) return false;
    const auto rotation = inv.invoke<Vec3>(vehicle_optional_action_anchors[VGetRotation].hash, vehicle, 2);
    if (!rotation || !std::isfinite(rotation.value.x) || !std::isfinite(rotation.value.y) ||
        !std::isfinite(rotation.value.z) || std::abs(rotation.value.z) > 36000.f)
        return false;
    return bool(inv.invoke<void>(vehicle_optional_action_anchors[VSetRotation].hash, vehicle,
                                 Vec3{0.f, 0.f, rotation.value.z, 0.f}, 2, true));
}
inline bool fix_vehicle_tyres(Invoker& inv, Guid vehicle) noexcept {
    if (!valid_ped(vehicle)) return false;
    bool ok = true;
    for (int tyre = 0; tyre < 8; ++tyre)
        ok = bool(inv.invoke<void>(vehicle_optional_action_anchors[VFixTyre].hash, vehicle, tyre)) && ok;
    return ok;
}
inline bool set_vehicle_cruise(Invoker& inv, Guid ped, Guid vehicle, float speed, bool enabled) noexcept {
    if (!valid_ped(ped) || !valid_ped(vehicle) || !std::isfinite(speed) || speed < 8.3f || speed > 55.6f)
        return false;
    const auto driver = inv.invoke<Guid>(vehicle_physics_anchors[VGetDriver].hash, vehicle, -1);
    if (!driver || !same(driver.value, ped)) return false;
    if (!enabled)
        return bool(inv.invoke<void>(vehicle_optional_action_anchors[VClearPedTasks].hash, ped, false, false));
    if (!inv.invoke<void>(vehicle_optional_action_anchors[VDriverAbility].hash, ped, 1.f) ||
        !inv.invoke<void>(vehicle_optional_action_anchors[VDriverAggressiveness].hash, ped, 0.f))
        return false;
    if (!inv.invoke<void>(vehicle_optional_action_anchors[VWander].hash, ped, vehicle, speed,
                          std::uint32_t{786603}, false))
        return false;
    if (!inv.invoke<void>(vehicle_optional_action_anchors[VCruiseSpeed].hash, ped, speed)) {
        inv.invoke<void>(vehicle_optional_action_anchors[VClearPedTasks].hash, ped, false, false);
        return false;
    }
    return true;
}
inline float vehicle_grip_delta(float multiplier, float speed, float dt) noexcept {
    if (!std::isfinite(multiplier) || !std::isfinite(speed) || !std::isfinite(dt) ||
        multiplier <= 1.f || multiplier > 5.f || speed <= 0.f || dt <= 0.f || dt > .1f)
        return 0.f;
    const float k = std::min(1.f, speed / 20.f);
    if (k * 20.f < 1.f) return 0.f;
    return (multiplier - 1.f) * 9.81f * k * k * dt;
}
inline bool apply_vehicle_jump(Invoker& inv, Guid ped, Guid vehicle, std::uint64_t model, float height) noexcept {
    if (!valid_ped(ped) || !valid_ped(vehicle) || !road_vehicle_model(model) || vehicle_jump_impulse(height) <= 0.f)
        return false;
    auto driver = inv.invoke<Guid>(vehicle_physics_anchors[VGetDriver].hash, vehicle, -1);
    auto air = inv.invoke<bool>(vehicle_physics_anchors[VIsInAir].hash, vehicle);
    auto water = inv.invoke<bool>(vehicle_physics_anchors[VIsInWater].hash, vehicle);
    if (!driver || !same(driver.value, ped) || !air || air.value || !water || water.value)
        return false;
    return bool(inv.invoke<void>(vehicle_physics_anchors[VApplyForce].hash, vehicle, 1,
                                 Vec3{0.f, 0.f, vehicle_jump_impulse(height), 0.f}, false, false, true, false));
}



inline std::optional<float> read_fuel_fraction(Invoker& inv, Guid vehicle) noexcept {
    if(!valid_ped(vehicle))return {};
    alignas(16) float capacity[4]={-1.f,-1.f,-1.f,-1.f};
    alignas(16) float level[4]={-1.f,-1.f,-1.f,-1.f};
    const auto ok=inv.invoke<void>(vehicle_optional_action_anchors[VReadFuel].hash,vehicle,ptr(capacity),ptr(level));
    if(!ok||!std::isfinite(capacity[0])||!std::isfinite(level[0])||capacity[0]<=0.f||level[0]<0.f)return {};
    const float ratio=level[0]/capacity[0];
    if(!std::isfinite(ratio)||ratio>1.01f)return {};
    return std::min(1.f,ratio);
}

inline GameSnapshot read_speedometer(Invoker& inv, Guid ped) noexcept {
    GameSnapshot s{};
    if (!valid_ped(ped)) return s;
    const auto in = inv.invoke<bool>(anchors[8].hash, ped, false, false, false);
    if (!in) return s;
    s.player_valid = true;
    s.ped_low=ped.low;s.ped_high=ped.high;
    s.in_vehicle = in.value;
    if (!in.value) return s;
    const auto v = inv.invoke<Guid>(vh(VCurrent), ped, false);
    if (!v || !valid_ped(v.value)) return s;
    const auto exists = inv.invoke<bool>(vh(VExists), v.value);
    if (!exists || !exists.value) return s;
    const auto speed = inv.invoke<float>(vh(VSpeed), v.value);
    if (!speed || !std::isfinite(speed.value) || speed.value < 0.f) return s;
    s.vehicle_valid = true;
    s.vehicle_low = v.value.low;
    s.vehicle_high = v.value.high;
    s.vehicle_speed = speed.value;
    return s;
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
    case VehicleKind::UnlockNoKey:
        return bool(inv.invoke<void>(vehicle_extra_anchors[5].hash, v, 1)) &&
               bool(inv.invoke<void>(vehicle_feature_anchors[VImmobilizerA].hash, v, false)) &&
               bool(inv.invoke<void>(vehicle_feature_anchors[VImmobilizerB].hash, v, false));
    case VehicleKind::Refuel:
        return bool(inv.invoke<void>(vehicle_feature_anchors[VFuelSet].hash, v, 1.0f));
    case VehicleKind::RemoveTracker: {
        bool ok = true;
        for (auto item : tracker_items)
            ok = bool(inv.invoke<void>(vehicle_feature_anchors[VRemovePart].hash, v, item)) && ok;
        ok = bool(inv.invoke<void>(vehicle_feature_anchors[VRemovePart].hash, v, tracker_slot)) && ok;
        return ok;
    }
    case VehicleKind::InfiniteFuel:
    case VehicleKind::NoKeyOnSpawn:
    case VehicleKind::NoTrackerOnSpawn:
        return false;
    case VehicleKind::Wash:
        return bool(inv.invoke<void>(vh(VWash), v, 0.0f));
    case VehicleKind::Dirt:
        return bool(inv.invoke<void>(vh(VWash), v, a.value));
    case VehicleKind::RestoreEngine:
        return bool(inv.invoke<void>(vehicle_extra_anchors[2].hash, v, 1000.f));
    case VehicleKind::MarkOwned:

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
    case VehicleKind::SpeedBoost: {
        const auto speed = inv.invoke<float>(vh(VSpeed), v);
        if (!speed || !std::isfinite(speed.value) || speed.value < 0.f || speed.value > 200.f) return false;
        return bool(inv.invoke<void>(vh(VForward), v, speed.value + 15.f, false));
    }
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
    case VehicleKind::OpenAllDoors: {
        bool ok = true;
        for (int door = 0; door < 6; ++door)
            ok = bool(inv.invoke<void>(vehicle_extra_anchors[0].hash, v, door, false, false)) && ok;
        return ok;
    }
    case VehicleKind::FlipUpright:
        return flip_vehicle_upright(inv, v);
    case VehicleKind::FixTyres:
        return fix_vehicle_tyres(inv, v);
    default:
        return false;
    }
}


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
inline feedback::Verification verify_vehicle_apply(Invoker& inv,Guid v,VehicleAction a) noexcept {
    using V=feedback::Verification;
    if(a.kind!=VehicleKind::Repair&&a.kind!=VehicleKind::RestoreEngine)return V::Unavailable;
    auto engine=inv.invoke<float>(vh(VEngineHealth),v);if(!engine||!std::isfinite(engine.value))return V::Unavailable;
    if(a.kind==VehicleKind::RestoreEngine)return engine.value>=999.f?V::Match:V::Mismatch;
    auto body=inv.invoke<float>(vh(VBodyHealth),v);if(!body||!std::isfinite(body.value))return V::Unavailable;
    return engine.value>=999.f&&body.value>=999.f?V::Match:V::Mismatch;
}

}

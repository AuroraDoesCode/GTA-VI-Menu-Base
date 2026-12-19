#pragma once
#include "core/game_api.hpp"
#include <string_view>
namespace aurora::feedback {


enum class Verification { Unavailable, Match, Mismatch };
inline constexpr bool success(std::string_view message) noexcept {return message.starts_with("Success: ");}
inline constexpr const char* player_success(ActionKind kind) noexcept {
    switch(kind){
    case ActionKind::Heal:return "Success: health restored (readback matched)";
    case ActionKind::HealthPercent:return "Success: health adjusted (readback matched)";
    case ActionKind::God:return "Success: invincibility setting matched";
    case ActionKind::Visible:return "Success: visibility setting matched";
    case ActionKind::ClearWanted:return "Success: wanted level cleared (readback matched)";
    case ActionKind::SetWantedLevel:return "Success: wanted level matched";
    case ActionKind::Heading:return "Success: character heading matched";
    case ActionKind::SetClock:return "Success: clock setting matched";
    case ActionKind::SetArmour:return "Success: armour setting matched";
    case ActionKind::SetClothingComponent:return "Success: clothing component matched";
    case ActionKind::ApplyOutfit:return "Success: outfit components matched";
    case ActionKind::CaptureOutfit:return "Success: outfit captured";
    case ActionKind::GrantWeapon:return "Success: weapon ownership matched";
    case ActionKind::RemoveWeapon:return "Success: weapon removal readback matched";
    case ActionKind::RefillSelectedWeapon:return "Success: ammunition readback matched";
    case ActionKind::SetWeaponComponent:return "Success: weapon component readback matched";
    case ActionKind::SetWeaponTint:return "Success: weapon tint readback matched";
    case ActionKind::SetStoryCash:return "Success: story cash readback matched";
    case ActionKind::ApplyLoadout:return "Success: loadout readback matched";
    default:return "Success: player action readback matched";
    }
}
inline constexpr const char* vehicle_success(VehicleKind kind) noexcept {
    switch(kind){
    case VehicleKind::Repair:return "Success: vehicle health restored (readback matched)";
    case VehicleKind::RestoreEngine:return "Success: engine health restored (readback matched)";
    case VehicleKind::Wash:return "Success: vehicle dirt level matched";
    case VehicleKind::Dirt:return "Success: vehicle dirt level matched";
    case VehicleKind::InspectMods:return "Success: vehicle modifications read";
    case VehicleKind::Spawn:return "Success: vehicle created (model verified)";
    case VehicleKind::SpawnPed:return "Success: ped created (model verified)";
    case VehicleKind::SpawnObject:return "Success: object created (model verified)";
    case VehicleKind::NeonChannels:return "Success: neon channel setting matched (visual effect unverified)";
    default:return "Success: vehicle modification readback matched";
    }
}


inline constexpr const char* vi_dispatched(ActionKind kind) noexcept {
    switch(kind){
    case ActionKind::God:return "God mode request applied (user-tested; no per-call readback)";
    case ActionKind::RestoreVitals:return "Vitals request applied; all attributes not verified";
    default:return "Action dispatched; effect not read back";
    }
}
inline constexpr const char* field_applied="Success: field settings active";
inline constexpr const char* field_consumed="Success: singularity removal verified";

inline constexpr std::string_view user_tested[]={
    "R21: then-existing GTA V Legacy, Enhanced and GTA VI features reported tested",
    "VI: God mode and native invocation reported working; no per-call God readback",
    "VI: live clothing reported working; current MetaPed equip includes readback",
    "R79: singularity capture and hold reported working; incomplete discovery",
    "VI: speedometer visible; past flicker and sampling issues reported",
    "VI: dynamic underglow visible in tests by user; inconsistent lighting reported",
};
}

#pragma once
#include "games/gta_v_common/features/player/outfits.hpp"
#include "games/gta_v_common/features/vehicle/saved_vehicles.hpp"
#include "games/gta_v_common/features/teleport/saved_locations.hpp"
#include "games/gta_v_common/features/world/world_presets.hpp"
#include "games/gta_v_common/features/player/outfit_editor.hpp"
#include "games/gta_v_common/features/vehicle/model_catalog.hpp"
#include "games/gta_v_common/features/vehicle/style_catalog.hpp"
#include "games/gta_v_common/features/world/weather_catalog.hpp"
#include "games/gta_v_common/features/player/campaign_profile.hpp"
#include "games/gta_v_common/features/player/wanted_profile.hpp"
#include "games/gta_v_common/features/weapons/loadout_profile.hpp"
#include "games/gta_v_common/features/vehicle/campaign_profile.hpp"
#include "games/gta_v_common/features/vehicle/spawn_presets.hpp"
#include "games/gta_v_common/features/vehicle/vehicle_editor.hpp"
namespace aurora::gta_v_common::features {
struct PresetLibrary {player::SavedOutfits outfits;vehicle::SavedVehicles vehicles;teleport::SavedLocations locations;world::WorldPresets worlds;player::CampaignProfiles campaign_players;player::WantedProfiles wanted;weapons::LoadoutProfiles loadouts;vehicle::VehicleCampaignProfiles campaign_vehicles;vehicle::SpawnPresets spawn_presets;};
}

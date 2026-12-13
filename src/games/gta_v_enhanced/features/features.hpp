#pragma once
#include "games/gta_v_enhanced/features/player/outfits.hpp"
#include "games/gta_v_enhanced/features/vehicle/saved_vehicles.hpp"
#include "games/gta_v_enhanced/features/teleport/saved_locations.hpp"
#include "games/gta_v_enhanced/features/world/world_presets.hpp"
#include "games/gta_v_enhanced/features/player/outfit_editor.hpp"
#include "games/gta_v_enhanced/features/vehicle/model_catalog.hpp"
#include "games/gta_v_enhanced/features/vehicle/style_catalog.hpp"
#include "games/gta_v_enhanced/features/world/weather_catalog.hpp"
#include "games/gta_v_enhanced/features/player/campaign_profile.hpp"
#include "games/gta_v_enhanced/features/player/wanted_profile.hpp"
#include "games/gta_v_enhanced/features/weapons/loadout_profile.hpp"
#include "games/gta_v_enhanced/features/vehicle/campaign_profile.hpp"
#include "games/gta_v_enhanced/features/vehicle/spawn_presets.hpp"
#include "games/gta_v_enhanced/features/vehicle/vehicle_editor.hpp"
namespace aurora::enhanced::features {
struct PresetLibrary {player::SavedOutfits outfits;vehicle::SavedVehicles vehicles;teleport::SavedLocations locations;world::WorldPresets worlds;player::CampaignProfiles campaign_players;player::WantedProfiles wanted;weapons::LoadoutProfiles loadouts;vehicle::VehicleCampaignProfiles campaign_vehicles;vehicle::SpawnPresets spawn_presets;};
}

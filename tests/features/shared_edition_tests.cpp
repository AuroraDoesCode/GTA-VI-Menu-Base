#include "games/gta_v_legacy/features/player/outfits.hpp"
#include "games/gta_v_enhanced/features/vehicle/model_catalog.hpp"
#include "games/gta_v_common/features/features.hpp"
#include "games/gta_v_legacy/features/features.hpp"
#include "games/gta_v_enhanced/features/features.hpp"
#include <type_traits>
#include <sstream>
#include <iostream>
namespace common = aurora::gta_v_common::features;
namespace legacy = aurora::legacy::features;
namespace enhanced = aurora::enhanced::features;
static_assert(std::is_same_v<common::PresetLibrary, legacy::PresetLibrary>);
static_assert(std::is_same_v<common::PresetLibrary, enhanced::PresetLibrary>);
static_assert(std::is_same_v<legacy::player::Outfit, enhanced::player::Outfit>);
static_assert(std::is_same_v<legacy::vehicle::VehiclePreset, enhanced::vehicle::VehiclePreset>);
static_assert(std::is_same_v<legacy::teleport::Location, enhanced::teleport::Location>);
static_assert(std::is_same_v<legacy::world::WorldPreset, enhanced::world::WorldPreset>);
int main() {
    enhanced::PresetLibrary a;
    legacy::PresetLibrary b;
    enhanced::player::Outfit outfit{};
    outfit.model = 123;
    if (!a.outfits.put("Local", "Sample", outfit)) return 1;
    if (b.outfits.size() != 0) return 2;
    std::stringstream stream;
    if (!a.outfits.save(stream) || !b.outfits.load(stream)) return 3;
    if (b.outfits.list() != a.outfits.list()) return 4;
    if (!b.outfits.erase("Local", "Sample") || a.outfits.size() != 1) return 5;
    if (&legacy::vehicle::model_names != &enhanced::vehicle::model_names) return 6;
    std::cout << "Shared types, independent libraries, stream compatibility and single catalogue passed\n";
}

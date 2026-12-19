#pragma once
#include "model_catalog.hpp"
#include "games/gta_v_legacy/catalogues/vehicle_reference.hpp"
#include "games/gta_v_enhanced/catalogues/vehicle_reference.hpp"
namespace aurora::enhanced::features::vehicle {
struct ModelMetadata { std::string_view model, display, manufacturer; int vehicle_class, update; };
inline constexpr std::string_view model_classes[] = {"Compacts", "Sedans", "SUVs", "Coupes", "Muscle", "Sports Classics", "Sports", "Super", "Motorcycles", "Off-Road", "Industrial", "Utility", "Vans", "Cycles", "Boats", "Helicopters", "Planes", "Service", "Emergency", "Military", "Commercial", "Trains", "Open Wheel"};
inline constexpr std::string_view model_updates[] = {"Unknown update", "Arena War", "Diamond Casino", "Diamond Casino Heist", "Summer Update", "Cayo Perico", "Los Santos Tuners", "The Contract", "Criminal Enterprises", "Drug Wars", "San Andreas Mercenaries", "Chop Shop / Scrapyard", "Bottom Dollar Bounties"};
inline constexpr ModelMetadata model_metadata[] = {
#include "model_metadata.inc"
};
static_assert(std::size(model_metadata)==model_names.size());
constexpr bool metadata_aligned() {
    for(std::size_t i=0;i<model_names.size();++i) {
        const auto& m=model_metadata[i];
        if(m.model!=model_names[i] || m.vehicle_class<0 || m.vehicle_class>=static_cast<int>(std::size(model_classes)) || m.update<0 || m.update>=static_cast<int>(std::size(model_updates))) return false;
    }
    return true;
}
static_assert(metadata_aligned());
enum class ModelReference { All, Legacy, Enhanced };
constexpr bool in_reference(std::string_view model, ModelReference reference) noexcept {
    using namespace aurora::gta_v_vehicle_reference;
    switch(reference) {
    case ModelReference::Legacy: return std::binary_search(legacy_models.begin(), legacy_models.end(), model);
    case ModelReference::Enhanced: return std::binary_search(enhanced_models.begin(), enhanced_models.end(), model);
    case ModelReference::All: return true;
    }
    return false;
}
constexpr std::size_t reference_catalogue_count(ModelReference reference) noexcept {
    std::size_t count=0;
    for(const auto& m:model_metadata) if(in_reference(m.model,reference)) ++count;
    return count;
}
inline bool metadata_matches(const ModelMetadata& m, std::string_view query, int cls=-1, int update=-1, ModelReference reference=ModelReference::All) {
    if((cls>=0 && cls!=m.vehicle_class) || (update>=0 && update!=m.update) || !in_reference(m.model,reference)) return false;
    const auto needle=fold(std::string(query));
    const auto text=fold(std::string(m.model)+" "+std::string(m.display)+" "+std::string(m.manufacturer));
    return text.find(needle)!=std::string::npos;
}
}

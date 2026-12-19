#include "games/gta_v_enhanced/features/vehicle/model_metadata.hpp"
#include <cassert>
#include <iostream>
using namespace aurora::enhanced::features::vehicle;
using namespace aurora::gta_v_vehicle_reference;
int main(){
    static_assert(metadata_aligned());
    static_assert(legacy_models.size()==849 && enhanced_models.size()==935);
    assert(std::is_sorted(legacy_models.begin(),legacy_models.end()));
    assert(std::is_sorted(enhanced_models.begin(),enhanced_models.end()));
    assert(std::adjacent_find(legacy_models.begin(),legacy_models.end())==legacy_models.end());
    assert(std::adjacent_find(enhanced_models.begin(),enhanced_models.end())==enhanced_models.end());
    for(const auto& m:model_metadata){
        assert(metadata_matches(m,m.model));
        assert(metadata_matches(m,"",m.vehicle_class,m.update));
        assert(!metadata_matches(m,"",(m.vehicle_class+1)%23));
        assert(metadata_matches(m,"",-1,-1,ModelReference::Legacy)==in_reference(m.model,ModelReference::Legacy));
        assert(metadata_matches(m,"",-1,-1,ModelReference::Enhanced));
    }
    assert(reference_catalogue_count(ModelReference::Legacy)==845);
    assert(reference_catalogue_count(ModelReference::Enhanced)==935);
    assert(reference_catalogue_count(ModelReference::All)==935);
    for(auto m:{"eurosx32_hsw","lynx2","mancheze","niobe_hsw"}) {
        assert(in_reference(m,ModelReference::Legacy));assert(!known_model(m));
    }
    assert(in_reference("asbo",ModelReference::Legacy));
    assert(in_reference("coquette4",ModelReference::Legacy));
    assert(in_reference("arbitergt",ModelReference::Enhanced));
    assert(!in_reference("arbitergt",ModelReference::Legacy));
    const auto& adder=model_metadata[0];assert(metadata_matches(adder,"TRUFFADE",7));assert(!metadata_matches(adder,"unrelated"));
    std::cout<<"935 metadata rows; 845 Legacy and 935 Enhanced reference matches\n";
}

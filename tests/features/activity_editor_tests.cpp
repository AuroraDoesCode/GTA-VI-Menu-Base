#include "games/gta_v_enhanced/features/common/editor_session.hpp"
#include "games/gta_v_enhanced/features/player/activity_catalog.hpp"
#include "games/gta_v_enhanced/features/player/outfits.hpp"
#include "games/gta_v_enhanced/features/vehicle/saved_vehicles.hpp"
#include <iostream>
using namespace aurora::enhanced::features;
int main(){
    int clips=0,scenarios=0,walks=0;
    for(const auto& a:player::activities){if(a.name.empty()||a.identifier.empty())return 1;switch(a.kind){case player::ActivityKind::Clip:++clips;if(a.clip.empty())return 2;break;case player::ActivityKind::Scenario:++scenarios;break;case player::ActivityKind::Walk:++walks;break;}}
    if(clips!=124||scenarios!=89||walks!=32||!player::matches_activity(player::activities.front(),"INJURED"))return 3;
    EditorSession<player::Outfit,player::OutfitCodec> outfit;
    if(outfit.save("invalid"))return 4;outfit.draft.model=123;outfit.mark();outfit.draft.components[0].drawable=10;if(!outfit.save("test")||!outfit.revert()||outfit.draft.components[0].drawable!=0||!outfit.select("test")||outfit.draft.components[0].drawable!=10)return 5;
    EditorSession<player::Outfit,player::OutfitCodec> imported;if(!imported.import_text(outfit.export_text())||!imported.select("test")||imported.draft!=outfit.draft)return 6;
    if(imported.import_text("bad")||imported.presets.size()!=1)return 7;
    EditorSession<vehicle::VehiclePreset,vehicle::VehicleCodec> car;car.draft.model=456;car.draft.neon={255,0,128};if(!car.save("neon"))return 8;
    EditorSession<vehicle::VehiclePreset,vehicle::VehicleCodec> car2;if(!car2.import_text(car.export_text())||!car2.select("neon")||car2.draft!=car.draft)return 9;
    std::cout<<"245 activity records and preset round trips passed\n";
}

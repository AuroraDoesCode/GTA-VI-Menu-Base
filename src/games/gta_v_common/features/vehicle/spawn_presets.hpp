#pragma once
#include "games/gta_v_common/features/vehicle/model_catalog.hpp"
namespace aurora::gta_v_common::features::vehicle {
// Local selection and saved preferences for a vehicle spawner UI; no game execution.
struct SpawnPreset {
    std::string model_name="adder";
    enum class Placement { Nearby, AtBookmark };
    Placement placement=Placement::Nearby;
    std::string bookmark;
    bool enter_vehicle=false, replace_previous=false;
    bool operator==(const SpawnPreset&) const=default;
};
struct SpawnPresetCodec {
    static constexpr const char* kind="vehicle-spawn-presets";
    static bool valid(const SpawnPreset& v){
        if(v.model_name.size()>64||!known_model(v.model_name))return false;
        switch(v.placement){
            case SpawnPreset::Placement::Nearby:return v.bookmark.empty();
            case SpawnPreset::Placement::AtBookmark:return valid_label(v.bookmark);
        }
        return false;
    }
    static void write(std::ostream& out,const SpawnPreset& v){
        out<<std::quoted(v.model_name)<<' '<<static_cast<int>(v.placement)<<' '<<std::quoted(v.bookmark)<<' '<<int(v.enter_vehicle)<<' '<<int(v.replace_previous);
    }
    static bool read(std::istream& in,SpawnPreset& v){
        SpawnPreset next;int placement,enter,replace;
        if(!(in>>std::quoted(next.model_name)>>placement>>std::quoted(next.bookmark)>>enter>>replace)||placement<0||placement>1||enter<0||enter>1||replace<0||replace>1)return false;
        next.placement=static_cast<SpawnPreset::Placement>(placement);next.enter_vehicle=enter!=0;next.replace_previous=replace!=0;
        if(!valid(next))return false;
        v=std::move(next);return true;
    }
};
using SpawnPresets=Catalog<SpawnPreset,SpawnPresetCodec>;
inline bool select_spawn_model(SpawnPreset& preset,std::string_view model){
    if(model.size()>64||!known_model(model))return false;
    auto next=preset;next.model_name=fold(std::string(model));
    if(!SpawnPresetCodec::valid(next))return false;
    preset=std::move(next);return true;
}
}

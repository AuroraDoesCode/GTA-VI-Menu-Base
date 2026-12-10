#include "games/gta_v_common/features/features.hpp"
#include <iostream>
#include <stdexcept>
using namespace aurora::gta_v_common::features;
int checks=0;
void check(bool value){++checks;if(!value)throw std::runtime_error("check "+std::to_string(checks));}
int main(){
    using namespace player;
    Outfit a;a.model=10;
    check(edit_component(a,2,30,-4,2,{5,3}));check(a.components[2]==Clothing{5,0,2});
    auto before=a;check(!edit_component(a,12,0,0,0,{4,4}));check(a==before);
    check(!edit_component(a,1,1,1,4,{4,4}));check(a==before);
    check(!edit_component(a,1,1,1,1,{-1,4}));check(a==before);
    check(!edit_component(a,1,1,1,1,{65536,4}));check(a==before);
    check(edit_prop(a,0,5,12,{3,2}));check(a.props[0]==Prop{3,2});
    check(edit_prop(a,0,-20,99,{3,2}));check(a.props[0]==Prop{-1,0});
    before=a;check(!edit_prop(a,8,0,0,{4,4}));check(a==before);
    check(!edit_prop(a,1,0,0,{-2,4}));check(a==before);
    check(!edit_prop(a,1,0,0,{1,-1}));check(a==before);
    Outfit b=a;b.components[2]={1,1,1};b.components[11]={2,2,2};b.include_hair=false;
    auto merged=merge_outfit(a,b);check(merged.has_value());check(merged->components[2]==a.components[2]);check(merged->components[11]==b.components[11]);
    b.include_hair=true;check(merge_outfit(a,b)==b);b.model=11;check(!merge_outfit(a,b));
    check(component_labels[2]=="Hair");check(prop_labels[6]=="Watches");
    using namespace vehicle;
    check(model_names.size()==935);check(std::is_sorted(model_names.begin(),model_names.end()));
    check(std::adjacent_find(model_names.begin(),model_names.end())==model_names.end());
    for(auto name:model_names)check(known_model(name));
    check(known_model("ADDER"));check(!known_model("made_up_model"));check(!known_model(""));
    check(search_models("").size()==model_names.size());auto found=search_models("ZENTORNO");check(found.size()==1&&found[0]=="zentorno");check(search_models("does_not_exist").empty());
    VehiclePreset v;v.model=1;check(select_styles(v,5,12,3));check(v.plate_style==5&&v.wheel_type==12&&v.tint==3);
    auto saved=v;check(!select_styles(v,13,0,0));check(v==saved);check(!select_styles(v,0,-1,0));check(v==saved);check(!select_styles(v,0,0,7));check(v==saved);
    check(find_style(plate_styles,5)->label=="Yankton");check(find_style(window_tints,0)->label=="None");
    using namespace world;
    WorldPreset w;check(weather_choices.size()==17);
    for(auto item:weather_choices){auto match=find_weather(item.label);check(match&&match->code==item.code);check(select_weather(w,item.code));check(w.weather==item.label);}
    check(select_weather(w,"extra sunny"));check(w.weather=="Extra Sunny");check(select_weather(w,"rAiN"));check(w.weather=="Rain");
    auto snapshot=w;check(!select_weather(w,"unknown"));check(w==snapshot);w.hour=24;check(!select_weather(w,"clear"));check(w.weather=="Rain");
    std::cout<<checks<<" local editor checks passed\n";
}

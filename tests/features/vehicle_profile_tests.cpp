#include "games/gta_v_common/features/features.hpp"
#include <iostream>
#include <stdexcept>
using namespace aurora::gta_v_common::features;
using namespace aurora::gta_v_common::features::vehicle;
int checks=0;
void check(bool ok){++checks;if(!ok)throw std::runtime_error("check "+std::to_string(checks));}
template<class C,class V> void exercise(C& catalog,const V& a,const V& invalid,const std::string& badrow){
    check(catalog.put("Campaign","A",a));check(!catalog.put("Campaign","Bad",invalid));
    check(catalog.size()==1);check(catalog.find("campaign","a")->value==a);
    std::stringstream data;check(catalog.save(data));C copy;check(copy.load(data));check(copy.list()==catalog.list());
    std::stringstream malformed(data.str()+badrow+"\n");check(!copy.load(malformed));check(copy.list()==catalog.list());
    check(copy.rename("Campaign","A","Garage","B"));check(copy.erase("Garage","B"));check(copy.size()==0);
}
int main(){
    PresetLibrary lib;VehicleCampaignProfile a,b;
    check(!a.god_mode&&!a.auto_repair&&!a.horn_boost);check(a.engine_health_percent==100);
    a.god_mode=true;a.auto_repair=true;a.seatbelt=true;a.dirt_percent=30;b.engine_health_percent=101;
    exercise(lib.campaign_vehicles,a,b,"\"Campaign\" \"Bad\" 2 0 0 0 0 0 0 0 0 0 100 100");
    for(int n=-1;n<=101;++n){a.dirt_percent=n;check(VehicleCampaignCodec::valid(a)==(n>=0&&n<=100));}
    SpawnPreset sp,invalid;invalid.model_name="not_a_real_model_xyz";
    check(select_spawn_model(sp,"ADDER"));check(sp.model_name=="adder");check(!select_spawn_model(sp,invalid.model_name));check(sp.model_name=="adder");
    sp.placement=SpawnPreset::Placement::AtBookmark;check(!SpawnPresetCodec::valid(sp));sp.bookmark="Garage";sp.enter_vehicle=true;
    exercise(lib.spawn_presets,sp,invalid,"\"Campaign\" \"Bad\" \"adder\" 2 \"\" 0 0");
    for(auto name:model_names){SpawnPreset s;check(select_spawn_model(s,name));check(SpawnPresetCodec::valid(s));}
    SpawnPreset upper;upper.model_name="ADDER";std::stringstream encoded;SpawnPresetCodec::write(encoded,upper);SpawnPreset decoded;check(SpawnPresetCodec::read(encoded,decoded));check(decoded==upper);
    sp.placement=static_cast<SpawnPreset::Placement>(9);check(!SpawnPresetCodec::valid(sp));
    VehiclePreset v;v.model=1;check(set_plate(v,"AURORA"));auto before=v;check(!set_plate(v,"TOO-LONG-PLATE"));check(v==before);
    check(set_mod(v,0,2,3));check(v.mods[0]==2);before=v;check(!set_mod(v,0,3,3));check(!set_mod(v,50,0,1));check(!set_mod(v,0,-2,3));check(v==before);
    check(set_mod(v,0,-1,0));check(v.mods[0]==-1);check(set_custom_paint(v,{1,2,3},{4,5,6}));before=v;
    check(!set_custom_paint(v,{256,0,0},{0,0,0}));check(v==before);check(set_neon(v,{10,20,30},{true,false,true,false}));
    before=v;check(!set_neon(v,{-1,0,0},{}));check(v==before);check(set_extra(v,15,true));check(v.extras[15]);check(!set_extra(v,16,true));
    std::cout<<checks<<" vehicle profile checks passed\n";
}

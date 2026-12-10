#include "games/gta_v_common/features/features.hpp"
#include <iostream>
#include <limits>
#include <stdexcept>
using namespace aurora::gta_v_common::features;
int count=0;
void check(bool pass){++count;if(!pass)throw std::runtime_error("check "+std::to_string(count)+" failed");}
template<class C,class V>void exercise(V a,V b,V invalid){
    C c;check(c.size()==0);check(c.put("My collection","First",a));check(c.find("MY COLLECTION","first")->value==a);
    check(c.put("My collection","Second",b));check(c.put("Other","First",b));check(c.size()==3);
    check(c.list("first").size()==2);check(c.list("","my COLLECTION").size()==2);check(c.list("absent").empty());
    check(!c.put("","bad",a));check(!c.put("good","bad\nname",a));check(!c.put("good","bad",invalid));
    check(!c.rename("My collection","First","My collection","Second"));check(c.rename("My collection","First","New","Renamed"));check(!c.find("My collection","First"));
    check(c.find("New","Renamed")->value==a);check(c.rename("New","Renamed","new","RENAMED"));
    std::stringstream s;check(c.save(s));C copy;check(copy.load(s));check(copy.list()==c.list());
    auto snapshot=copy.list();std::stringstream bad("invalid\n");check(!copy.load(bad));check(copy.list()==snapshot);
    std::stringstream valid;check(c.save(valid));auto raw=valid.str();std::stringstream broken(raw+"garbage\n");check(!copy.load(broken));check(copy.list()==snapshot);
    std::stringstream oversized(raw+std::string(20000,'x')+"\n");check(!copy.load(oversized));check(copy.list()==snapshot);
    auto record=raw.substr(raw.find('\n')+1);record=record.substr(0,record.find('\n')+1);std::stringstream duplicate(raw+record);check(!copy.load(duplicate));check(copy.list()==snapshot);
    check(copy.erase("Other","First"));check(!copy.erase("Other","First"));check(copy.size()==2);
    check(copy.put("new","renamed",b));check(copy.find("new","renamed")->value==b);check(copy.size()==2);
}
int main(){
    player::Outfit a;a.model=1;a.components[3]={11,2,1};a.props[0]={5,1};auto b=a;b.model=2;b.include_hair=false;auto invalid=a;invalid.components[0].palette=4;
    exercise<player::SavedOutfits>(a,b,invalid);
    vehicle::VehiclePreset v;v.model=1;v.plate="TEST 123";v.neon={12,34,56};v.mods[1]=4;v.extras[3]=true;auto v2=v;v2.model=2;v2.drift_tyres=true;auto vi=v;vi.smoke.r=256;
    exercise<vehicle::SavedVehicles>(v,v2,vi);
    teleport::Location l{1.23456789012345,-2,3,90,1,2},l2{4,5,6},li{};li.x=std::numeric_limits<double>::infinity();exercise<teleport::SavedLocations>(l,l2,li);
    world::WorldPreset w,w2{20,1,2,"Rain",true},wi{24,0,0,"Clear",false};exercise<world::WorldPresets>(w,w2,wi);
    for(const auto* token:{"-1","4294967296","123abc","0","+1"}){
        std::istringstream model(token);std::uint32_t parsed=0;check(!read_model(model,parsed));
    }
    std::istringstream max_model("4294967295");std::uint32_t parsed=0;check(read_model(max_model,parsed)&&parsed==4294967295u);
    std::cout<<count<<" preset checks passed\n";
}

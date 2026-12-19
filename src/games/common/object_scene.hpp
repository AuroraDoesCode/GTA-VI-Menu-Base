#pragma once
#include "games/common/gta_v_vehicle_features.hpp"
#include <vector>
#include <istream>
#include <ostream>
#include <iomanip>
#include <locale>
#include <sstream>
namespace aurora::object_scene {
struct Object {uint32_t model=0;std::array<float,3> offset{};};
inline constexpr size_t max_objects=64;
inline bool valid(const Object& o) noexcept {
    if(!o.model)return false;for(float x:o.offset)if(!std::isfinite(x)||std::abs(x)>60.f)return false;return true;
}
struct Scene {
    std::vector<Object> objects;
    bool add(Object o){if(!valid(o)||objects.size()>=max_objects)return false;objects.push_back(o);return true;}
    bool replace(size_t i,Object o){if(i>=objects.size()||!valid(o))return false;objects[i]=o;return true;}
    bool erase(size_t i){if(i>=objects.size())return false;objects.erase(objects.begin()+i);return true;}
    bool save(std::ostream& out) const {
        if(objects.size()>max_objects)return false;for(auto& o:objects)if(!valid(o))return false;
        std::ostringstream data;data.imbue(std::locale::classic());data<<"AURORA_SCENE 1 "<<objects.size()<<'\n'<<std::setprecision(9);
        for(auto& o:objects)data<<o.model<<' '<<o.offset[0]<<' '<<o.offset[1]<<' '<<o.offset[2]<<'\n';return bool(out<<data.str());
    }
    bool load(std::istream& in){
        Scene tmp;std::string header;unsigned version=0;size_t n=0;
        if(!(in>>header>>version>>n)||header!="AURORA_SCENE"||version!=1||n>max_objects)return false;
        for(size_t i=0;i<n;++i){Object o;if(!(in>>o.model>>o.offset[0]>>o.offset[1]>>o.offset[2])||!tmp.add(o))return false;}
        in>>std::ws;if(!in.eof())return false;objects=std::move(tmp.objects);return true;
    }
};
inline VehicleAction placement(Object o,const std::array<float,3>& anchor) noexcept {
    VehicleAction a{VehicleKind::SpawnObject};if(!valid(o))return a;a.model=o.model;a.placement=SpawnPlacement::SceneObject;
    for(size_t i=0;i<3;++i)a.position[i]=anchor[i]+o.offset[i];return a;
}
}

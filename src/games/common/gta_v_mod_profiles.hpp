#pragma once
#include "games/common/gta_v_vehicle_features.hpp"
#include "games/gta_v_enhanced/features/common/catalog.hpp"
#include <filesystem>
#include <fstream>
namespace aurora::v_vehicle {
inline constexpr const char* mod_names[]={"Spoiler","Front bumper","Rear bumper","Side skirts","Exhaust","Frame","Grille","Hood","Left fender","Right fender","Roof","Engine","Brakes","Transmission","Horn","Suspension","Armour","Toggle 17","Turbo","Toggle 19","Tyre smoke","Toggle 21","Xenon","Front wheels","Rear wheels","Plate holder","Vanity plates","Trim design","Ornaments","Dashboard","Dials","Door speakers","Seats","Steering wheel","Shifter","Plaques","Speakers","Trunk","Hydraulics","Engine block","Air filter","Struts","Arch cover","Aerials","Trim","Tank","Windows","Mod 47","Livery slot","Lightbar"};
struct ModCodec {
    static constexpr const char* kind="live_tuning";
    static bool valid(const ModReadback& m){
        if(!m.valid||!m.model||m.model>0xffffffffULL||m.wheels< -1||m.wheels>12||m.tint< -1||m.tint>6||m.livery< -2||m.livery>1024||m.turbo< -1||m.turbo>1)return false;
        for(int i=0;i<50;++i){const int n=m.counts[i],v=m.selections[i];if(n< -1||n>1025||v< -2||v>1024)return false;if(!slot_valid(i)&& (n!=-1||v!=-2))return false;if(v>=-1&&(n<=0||v>=n))return false;}
        auto range=[](int v,int hi){return v>=-1&&v<=hi;};
        if(!range(m.plate,12)||!range(m.primary,255)||!range(m.secondary,255)||!range(m.pearl,255)||!range(m.wheel_colour,255)||!range(m.tyre_smoke,1)||!range(m.xenon,1))return false;
        if((m.primary<0)!=(m.secondary<0)||(m.pearl<0)!=(m.wheel_colour<0))return false;
        for(int v:m.wheel_variation)if(!range(v,1))return false;
        for(int v:m.extras)if(!range(v,1))return false;
        return m.plate>=0||m.primary>=0||m.pearl>=0||m.wheels>=0||m.tint>=0||m.livery>=0||m.turbo>=0||std::any_of(m.selections.begin(),m.selections.end(),[](int v){return v>=-1;});
    }
    static void write(std::ostream& o,const ModReadback& m){o<<m.model<<' '<<m.wheels<<' '<<m.tint<<' '<<m.livery<<' '<<m.turbo;for(int i=0;i<50;++i)o<<' '<<m.counts[i]<<' '<<m.selections[i];o<<" v2 "<<m.plate<<' '<<m.primary<<' '<<m.secondary<<' '<<m.pearl<<' '<<m.wheel_colour<<' '<<m.tyre_smoke<<' '<<m.xenon;for(int v:m.wheel_variation)o<<' '<<v;for(int v:m.extras)o<<' '<<v;}
    static bool read(std::istream& in,ModReadback& m){m={};m.valid=true;if(!(in>>m.model>>m.wheels>>m.tint>>m.livery>>m.turbo))return false;for(int i=0;i<50;++i)if(!(in>>m.counts[i]>>m.selections[i]))return false;in>>std::ws;if(in.eof())return valid(m);std::string version;if(!(in>>version)||version!="v2"||!(in>>m.plate>>m.primary>>m.secondary>>m.pearl>>m.wheel_colour>>m.tyre_smoke>>m.xenon))return false;for(auto& v:m.wheel_variation)if(!(in>>v))return false;for(auto& v:m.extras)if(!(in>>v))return false;return valid(m);}
};
using ModCatalog=enhanced::features::Catalog<ModReadback,ModCodec>;
inline bool load_profiles(const std::filesystem::path& path,ModCatalog& c){std::error_code ec;if(!std::filesystem::exists(path,ec))return !ec;auto bytes=std::filesystem::file_size(path,ec);if(ec||bytes>4*1024*1024)return false;std::ifstream in(path);return in&&c.load(in);}
inline bool save_profiles(const std::filesystem::path& path,const ModCatalog& c){auto tmp=path;tmp+=".tmp";std::ofstream out(tmp,std::ios::trunc);if(!out)return false;bool ok=c.save(out);out.close();std::error_code ec;if(!ok||!out){std::filesystem::remove(tmp,ec);return false;}std::filesystem::rename(tmp,path,ec);if(ec){std::filesystem::remove(tmp,ec);return false;}return true;}
inline std::vector<VehicleAction> restoration_plan(const ModReadback& m,uint64_t model){
    std::vector<VehicleAction> out;if(!ModCodec::valid(m)||model!=m.model)return out;
    auto add=[&](VehicleKind kind,int value,int slot=0){VehicleAction a{kind};a.slot=slot;a.selection=value;a.on=value!=0;out.push_back(a);};
    if(m.wheels>=0)add(VehicleKind::WheelType,m.wheels);
    for(int i=0;i<50;++i)if(m.selections[i]>=-1){add(VehicleKind::ModSlot,m.selections[i],i);out.back().on=(i==23||i==24)&&m.wheel_variation[i-23]==1;}
    if(m.tint>=0)add(VehicleKind::WindowTint,m.tint);
    if(m.livery>=0)add(VehicleKind::Livery,m.livery);
    if(m.turbo>=0)add(VehicleKind::Turbo,m.turbo);
    if(m.tyre_smoke>=0)add(VehicleKind::ToggleVehicleMod,m.tyre_smoke,20);
    if(m.xenon>=0)add(VehicleKind::ToggleVehicleMod,m.xenon,22);
    if(m.plate>=0)add(VehicleKind::PlateStyle,m.plate);
    if(m.primary>=0)add(VehicleKind::PaintColours,m.secondary,m.primary);
    if(m.pearl>=0)add(VehicleKind::ExtraColours,m.wheel_colour,m.pearl);
    for(int i=0;i<=20;++i)if(m.extras[i]>=0)add(VehicleKind::VehicleExtra,m.extras[i],i);
    return out;
}
}

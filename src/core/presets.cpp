#include "presets.hpp"
#include <algorithm>
#include <cmath>
#include <fstream>
#include <iomanip>
#include <locale>
#include <sstream>
#include <system_error>
#include <iterator>
#include <limits>
#include <set>

namespace iv {
namespace {
bool allowedName(const std::string& name) {
    return !name.empty() && name.size()<=95 &&
        std::none_of(name.begin(),name.end(),[](unsigned char ch){return ch<32||ch==127;});
}
template<typename T>
bool uniqueName(const std::vector<T>& items,const std::string& name) {
    return std::none_of(items.begin(),items.end(),[&](const T& p){return p.name==name;});
}
bool finite(float n) {return std::isfinite(n);}
}
bool validPresetName(const std::string& n) {return allowedName(n);}
bool validVehiclePreset(const VehiclePreset& p) {
    return allowedName(p.name)&&p.model&&p.primary<=133&&p.secondary<=133&&p.extra1<=133&&p.extra2<=133&&
        finite(p.dirt)&&p.dirt>=0&&p.dirt<=15.f&&finite(p.engine)&&finite(p.tank)&&p.livery>=-1;
}
bool validOutfitPreset(const OutfitPreset& p) {
    return allowedName(p.name)&&p.model;
}
bool validLoadoutPreset(const LoadoutPreset& p) {
    if(!allowedName(p.name)||p.episode>2||p.equipped>44||p.weapons.size()>13) return false;
    std::set<unsigned> ids;
    for(auto w:p.weapons) if(!w.id||w.id>44||!ids.insert(w.id).second) return false;
    return true;
}
std::string serializePresets(const PresetStore& store) {
    std::ostringstream o;
    o.imbue(std::locale::classic());
    o<<"IVTRAINER_PRESETS 1\n"<<std::setprecision(std::numeric_limits<float>::max_digits10);
    for(const auto& p:store.vehicles) {
        o<<"V "<<std::quoted(p.name)<<' '<<p.model<<' '<<p.primary<<' '<<p.secondary<<' '<<p.extra1<<' '<<p.extra2<<' '
         <<p.body<<' '<<p.dirt<<' '<<p.engine<<' '<<p.tank<<' '<<p.livery<<'\n';
    }
    for(const auto& p:store.outfits) {
        o<<"O "<<std::quoted(p.name)<<' '<<p.model;
        for(const auto& part:p.parts) o<<' '<<part.valid<<' '<<part.drawable<<' '<<part.texture;
        o<<'\n';
    }
    for(const auto& p:store.loadouts) {
        o<<"W "<<std::quoted(p.name)<<' '<<p.episode<<' '<<p.equipped<<' '<<p.weapons.size();
        for(auto w:p.weapons) o<<' '<<w.id<<' '<<w.ammo;
        o<<'\n';
    }
    return o.str();
}
bool parsePresets(const std::string& data,PresetStore& target,std::string& error) {
    std::istringstream in(data);
    in.imbue(std::locale::classic());
    std::string line;
    if(!std::getline(in,line)|| (line!="IVTRAINER_PRESETS 1"&&line!="IVTRAINER_PRESETS 1\r")) {
        error="Unsupported preset file format."; return false;
    }
    PresetStore candidate;
    unsigned lineNumber=1;
    auto invalid=[&]() {error="Invalid preset on line "+std::to_string(lineNumber)+"; existing data retained.";return false;};
    while(std::getline(in,line)) {
        ++lineNumber;
        std::istringstream row(line);row.imbue(std::locale::classic());
        char type{};
        if(!(row>>type)) continue;
        if(type=='V') {
            VehiclePreset p;
            if(!(row>>std::quoted(p.name)>>p.model>>p.primary>>p.secondary>>p.extra1>>p.extra2>>p.body>>p.dirt>>p.engine>>p.tank>>p.livery)
               || !validVehiclePreset(p)||!uniqueName(candidate.vehicles,p.name)) return invalid();
            candidate.vehicles.push_back(p);
        } else if(type=='O') {
            OutfitPreset p;
            if(!(row>>std::quoted(p.name)>>p.model)) return invalid();
            for(auto& v:p.parts) if(!(row>>v.valid>>v.drawable>>v.texture)) return invalid();
            if(!validOutfitPreset(p)||!uniqueName(candidate.outfits,p.name)) return invalid();
            candidate.outfits.push_back(p);
        } else if(type=='W') {
            LoadoutPreset p;
            unsigned count{};
            if(!(row>>std::quoted(p.name)>>p.episode>>p.equipped>>count)||count>13) return invalid();
            for(unsigned i=0;i<count;++i) {LoadoutPreset::Weapon w;if(!(row>>w.id>>w.ammo)) return invalid();p.weapons.push_back(w);}
            if(!validLoadoutPreset(p)||!uniqueName(candidate.loadouts,p.name)) return invalid();
            candidate.loadouts.push_back(p);
        } else return invalid();
        row>>std::ws;if(!row.eof()) return invalid();
    }
    target=std::move(candidate);error.clear();return true;
}
bool readPresets(const std::filesystem::path& path,PresetStore& target,std::string& error) {
    std::error_code ec;
    if(!std::filesystem::exists(path,ec)&&!ec) {target={};error.clear();return true;}
    std::ifstream in(path,std::ios::binary);
    if(!in) {error="Unable to read preset file.";return false;}
    std::string data((std::istreambuf_iterator<char>(in)),{});
    if(in.bad()) {error="Unable to finish reading preset file.";return false;}
    return parsePresets(data,target,error);
}
bool writePresets(const std::filesystem::path& path,const PresetStore& store,std::string& error) {
    auto temporary=path;temporary += ".tmp";
    const auto data=serializePresets(store);
    PresetStore verified;
    if(!parsePresets(data,verified,error)) return false;
    {
        std::ofstream out(temporary,std::ios::binary|std::ios::trunc);
        if(!out) {error="Unable to open temporary preset file.";return false;}
        out<<data;out.flush();if(!out) {error="Unable to write temporary preset file.";return false;}
        out.close();if(!out) {error="Unable to close temporary preset file.";return false;}
    }
    std::error_code ec;
    std::filesystem::rename(temporary,path,ec);
    if(ec) {error="Unable to replace preset file; previous file retained: "+ec.message();return false;}
    error.clear();return true;
}
}

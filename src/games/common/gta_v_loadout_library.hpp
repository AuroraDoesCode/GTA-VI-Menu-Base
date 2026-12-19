#pragma once
#include "core/player_appearance.hpp"
#include "games/common/gta_v_weapon_catalog.hpp"
#include "games/gta_v_enhanced/features/common/catalog.hpp"
#include <filesystem>
#include <fstream>
namespace aurora::v_player {
struct LoadoutCodec {
    static constexpr const char* kind="weapon-loadouts";
    static bool valid(const appearance::Loadout& l){
        if(!l.count||l.count>l.weapons.size())return false;
        for(unsigned i=0;i<l.count;++i){const auto& w=l.weapons[i];if(!w.hash||w.ammo<0||w.ammo>100000||w.tint< -1||w.tint>255||w.count>w.components.size())return false;for(unsigned j=0;j<i;++j)if(l.weapons[j].hash==w.hash)return false;for(unsigned j=0;j<w.count;++j){if(!w.components[j])return false;for(unsigned k=0;k<j;++k)if(w.components[k]==w.components[j])return false;}}
        return true;
    }
    static void write(std::ostream& out,const appearance::Loadout& l){out<<l.count;for(unsigned i=0;i<l.count;++i){const auto& w=l.weapons[i];out<<' '<<w.hash<<' '<<w.ammo<<' '<<w.tint<<' '<<w.count;for(unsigned j=0;j<w.count;++j)out<<' '<<w.components[j];}}
    static bool read(std::istream& in,appearance::Loadout& l){if(!(in>>l.count)||!l.count||l.count>l.weapons.size())return false;for(unsigned i=0;i<l.count;++i){auto& w=l.weapons[i];if(!enhanced::features::read_model(in,w.hash)||!(in>>w.ammo>>w.tint>>w.count)||w.count>w.components.size())return false;for(unsigned j=0;j<w.count;++j)if(!enhanced::features::read_model(in,w.components[j]))return false;}return valid(l);}
};
using LoadoutLibrary=enhanced::features::Catalog<appearance::Loadout,LoadoutCodec>;
inline bool load_loadouts(const std::filesystem::path& path,LoadoutLibrary& c){std::error_code ec;bool exists=std::filesystem::exists(path,ec);if(ec)return false;if(!exists){c={};return true;}auto bytes=std::filesystem::file_size(path,ec);if(ec||bytes>4*1024*1024)return false;std::ifstream in(path);return in&&c.load(in);}
inline bool save_loadouts(const std::filesystem::path& path,const LoadoutLibrary& c){auto tmp=path;tmp+=".tmp";std::ofstream out(tmp,std::ios::trunc);if(!out)return false;bool ok=c.save(out);out.close();std::error_code ec;if(!ok||!out){std::filesystem::remove(tmp,ec);return false;}std::filesystem::rename(tmp,path,ec);if(ec){std::filesystem::remove(tmp,ec);return false;}return true;}
}

#pragma once
#include "core/player_appearance.hpp"
#include "games/common/gta_v_tattoo_catalog.hpp"
#include "games/gta_v_enhanced/features/common/catalog.hpp"
#include <filesystem>
#include <fstream>
namespace aurora::v_player {

inline bool valid_tattoo_set(const appearance::TattooSet& set) {
    if(!set.count||set.count>set.indices.size())return false;
    for(unsigned i=0;i<set.count;++i){auto index=set.indices[i];if(index>=tattoos.size()||tattoo_overlay(tattoos[index],set.model).empty())return false;for(unsigned j=0;j<i;++j){const auto& a=tattoos[set.indices[j]];const auto& b=tattoos[index];if(a.collection==b.collection&&tattoo_overlay(a,set.model)==tattoo_overlay(b,set.model))return false;}}
    return true;
}
struct TattooSetCodec {
    static constexpr const char* kind="tattoo-sets";
    static bool valid(const appearance::TattooSet& s){return valid_tattoo_set(s);}
    static void write(std::ostream& out,const appearance::TattooSet& s){out<<s.model<<' '<<s.count;for(unsigned i=0;i<s.count;++i){const auto& t=tattoos[s.indices[i]];out<<' '<<std::quoted(t.collection)<<' '<<std::quoted(tattoo_overlay(t,s.model));}}
    static bool read(std::istream& in,appearance::TattooSet& s){if(!enhanced::features::read_model(in,s.model)||!(in>>s.count)||!s.count||s.count>s.indices.size())return false;for(unsigned i=0;i<s.count;++i){std::string c,o;if(!(in>>std::quoted(c)>>std::quoted(o))||o.empty())return false;bool found=false;for(unsigned j=0;j<tattoos.size();++j)if(tattoos[j].collection==c&&tattoo_overlay(tattoos[j],s.model)==o){s.indices[i]=j;found=true;break;}if(!found)return false;}return valid(s);}
};
using TattooLibrary=enhanced::features::Catalog<appearance::TattooSet,TattooSetCodec>;
inline bool load_tattoos(const std::filesystem::path& path,TattooLibrary& c){std::error_code ec;bool exists=std::filesystem::exists(path,ec);if(ec)return false;if(!exists){c={};return true;}auto bytes=std::filesystem::file_size(path,ec);if(ec||bytes>4*1024*1024)return false;std::ifstream in(path);return in&&c.load(in);}
inline bool save_tattoos(const std::filesystem::path& path,const TattooLibrary& c){auto tmp=path;tmp+=".tmp";std::ofstream out(tmp,std::ios::trunc);if(!out)return false;bool ok=c.save(out);out.close();std::error_code ec;if(!ok||!out){std::filesystem::remove(tmp,ec);return false;}std::filesystem::rename(tmp,path,ec);if(ec){std::filesystem::remove(tmp,ec);return false;}return true;}
}

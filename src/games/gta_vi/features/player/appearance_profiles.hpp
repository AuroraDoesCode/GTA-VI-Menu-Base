#pragma once
#include "games/gta_v_enhanced/features/common/catalog.hpp"
#include <cmath>
#include <filesystem>
#include <fstream>
#include <limits>
#include <set>

namespace aurora::vi::appearance {


struct Item { std::uint32_t item=0, variation=0; bool operator==(const Item&) const=default; };
struct Morph { std::uint32_t expression=0; float value=0; bool operator==(const Morph&) const=default; };
struct Profile {
    std::uint64_t model=0, donor=0;
    std::uint32_t seed=0, outfit=0, primary_hair=0, secondary_hair=0;
    unsigned metaped_type=255, height_cm=0;
    float fat=0, muscle=0, scale=1;
    std::vector<Item> items;
    std::vector<Morph> morphs;
    bool operator==(const Profile&) const=default;
};
inline constexpr std::size_t max_parts=128, max_morphs=128;
inline bool in_range(float v,float lo,float hi) { return std::isfinite(v)&&v>=lo&&v<=hi; }
inline bool valid(const Profile& p) {
    if(p.metaped_type>255 || (p.height_cm && (p.height_cm<120 || p.height_cm>240)) ||
       !in_range(p.fat,-1,1) || !in_range(p.muscle,-.5f,1) || !in_range(p.scale,.45f,2) ||
       p.items.size()>max_parts || p.morphs.size()>max_morphs) return false;
    std::set<std::pair<std::uint32_t,std::uint32_t>> parts;
    for(const auto& i:p.items) if(!i.item || !parts.emplace(i.item,i.variation).second) return false;
    std::set<std::uint32_t> axes;
    for(const auto& m:p.morphs) if(!m.expression || !in_range(m.value,-2,2.5f) || !axes.insert(m.expression).second) return false;
    return true;
}
template<class T> inline bool number(std::istream& in,T& value) {
    std::string token;
    if(!(in>>token) || token.empty() || token.size()>20) return false;
    auto r=std::from_chars(token.data(),token.data()+token.size(),value);
    return r.ec==std::errc{} && r.ptr==token.data()+token.size();
}
struct Codec {
    static constexpr const char* kind="VI_METAPED";
    static bool valid(const Profile& p) {return appearance::valid(p);}
    static void write(std::ostream& out,const Profile& p) {
        out<<std::setprecision(std::numeric_limits<float>::max_digits10)
           <<p.model<<' '<<p.donor<<' '<<p.seed<<' '<<p.outfit<<' '<<p.primary_hair<<' '<<p.secondary_hair<<' '
           <<p.metaped_type<<' '<<p.height_cm<<' '<<p.fat<<' '<<p.muscle<<' '<<p.scale<<' '<<p.items.size();
        for(const auto& i:p.items) out<<' '<<i.item<<' '<<i.variation;
        out<<' '<<p.morphs.size();
        for(const auto& m:p.morphs) out<<' '<<m.expression<<' '<<m.value;
    }
    static bool read(std::istream& in,Profile& dest) {
        Profile p; unsigned n=0;
        if(!number(in,p.model)||!number(in,p.donor)||!number(in,p.seed)||!number(in,p.outfit)||
           !number(in,p.primary_hair)||!number(in,p.secondary_hair)||!number(in,p.metaped_type)||!number(in,p.height_cm)||
           !(in>>p.fat>>p.muscle>>p.scale)||!number(in,n)||n>max_parts) return false;
        for(unsigned j=0;j<n;++j) {Item i;if(!number(in,i.item)||!number(in,i.variation))return false;p.items.push_back(i);}
        if(!number(in,n)||n>max_morphs)return false;
        for(unsigned j=0;j<n;++j){Morph m;if(!number(in,m.expression)||!(in>>m.value))return false;p.morphs.push_back(m);}
        if(!valid(p))return false;
        dest=std::move(p);return true;
    }
};
using Library=enhanced::features::Catalog<Profile,Codec>;
inline bool load(const std::filesystem::path& path,Library& out) {
    std::error_code ec; const bool exists=std::filesystem::exists(path,ec);
    if(ec)return false;
    if(!exists){out={};return true;}
    const auto size=std::filesystem::file_size(path,ec);if(ec||size>4*1024*1024)return false;
    std::ifstream in(path);return in&&out.load(in);
}
inline bool save(const std::filesystem::path& path,const Library& library) {
    std::ostringstream buffer;if(!library.save(buffer))return false;
    const auto data=buffer.str();if(data.size()>4*1024*1024)return false;
    auto tmp=path;tmp+=".tmp";
    std::ofstream out(tmp,std::ios::trunc);if(!out)return false;
    out<<data;out.close();std::error_code ec;
    if(!out){std::filesystem::remove(tmp,ec);return false;}
    std::filesystem::rename(tmp,path,ec);
    if(ec){std::filesystem::remove(tmp,ec);return false;}return true;
}
}

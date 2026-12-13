#pragma once
#include "core/vehicle_catalog.hpp"
#include <array>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <limits>
#include <locale>
#include <sstream>
#include <string>
#include <string_view>
#include <utility>
namespace aurora::vi::garage {
// Local design records only. No connection to a game action or native call.
struct Build {
    std::string name;
    std::uint64_t model = 0;
    std::array<float,3> primary{.14f,.07f,.22f}, secondary{.05f,.05f,.05f};
    std::array<float,3> neon{.65f,.2f,.9f};
    std::string plate, notes;
    bool operator==(const Build&) const = default;
};
inline bool text_valid(std::string_view s, std::size_t max) {
    return s.size() <= max && std::none_of(s.begin(),s.end(),[](unsigned char c){return c<32 || c==127;});
}
inline bool valid(const Build& b) {
    if (!find_vehicle_model(b.model) || !text_valid(b.name,96) || b.name.find_first_not_of(' ')==std::string::npos || !text_valid(b.plate,8) || !text_valid(b.notes,160)) return false;
    for (const auto& color : {b.primary,b.secondary,b.neon})
        for (float c : color) if (!std::isfinite(c) || c<0.f || c>1.f) return false;
    return true;
}
inline std::string fold(std::string s) {
    for (char& c:s) if(c>='A'&&c<='Z') c=char(c-'A'+'a');
    return s;
}
struct Collection {
    static constexpr std::size_t limit = 128;
    std::vector<Build> builds;
    bool put(Build b, int index=-1) {
        if (!valid(b) || index < -1 || (index>=0 && static_cast<std::size_t>(index)>=builds.size())) return false;
        auto key=fold(b.name);
        for (std::size_t i=0;i<builds.size();++i)
            if (static_cast<int>(i)!=index && fold(builds[i].name)==key) return false;
        if (index>=0) builds[static_cast<std::size_t>(index)]=std::move(b);
        else { if (builds.size()>=limit) return false; builds.push_back(std::move(b)); }
        return true;
    }
    bool erase(std::size_t i) {
        if(i>=builds.size()) return false;
        builds.erase(builds.begin()+static_cast<std::ptrdiff_t>(i)); return true;
    }
};
inline bool write(std::ostream& out,const Collection& c) {
    if(c.builds.size()>Collection::limit) return false;
    Collection checked;
    std::ostringstream buf; buf.imbue(std::locale::classic());
    buf << "AURORA_VI_GARAGE 1\n" << std::setprecision(std::numeric_limits<float>::max_digits10);
    for (const auto& b:c.builds) {
        if (!checked.put(b)) return false;
        buf << std::quoted(b.name) << ' ' << b.model;
        for (const auto& rgb : {b.primary,b.secondary,b.neon}) for(float v:rgb) buf << ' ' << v;
        buf << ' ' << std::quoted(b.plate) << ' ' << std::quoted(b.notes) << '\n';
    }
    out << buf.str(); return bool(out);
}
inline bool read(std::istream& in,Collection& c) {
    std::string line;
    if (!std::getline(in,line) || line!="AURORA_VI_GARAGE 1") return false;
    Collection next;
    while(std::getline(in,line)) {
        if(line.empty() || line.size()>1024 || next.builds.size()>=Collection::limit) return false;
        std::istringstream row(line); row.imbue(std::locale::classic()); Build b;
        if(!(row>>std::quoted(b.name)>>b.model)) return false;
        for(auto* rgb:{&b.primary,&b.secondary,&b.neon}) for(float& v:*rgb) if(!(row>>v)) return false;
        if(!(row>>std::quoted(b.plate)>>std::quoted(b.notes))) return false;
        row>>std::ws;
        if(!row.eof() || !next.put(std::move(b))) return false;
    }
    if(in.bad() || !in.eof()) return false;
    c=std::move(next); return true;
}
inline bool load(const std::filesystem::path& path,Collection& c) {
    std::error_code ec;
    if(!std::filesystem::exists(path,ec)) return !ec;
    auto size=std::filesystem::file_size(path,ec);
    if(ec || size>256*1024) return false;
    std::ifstream in(path); return in && read(in,c);
}
inline bool save(const std::filesystem::path& path,const Collection& c) {
    auto temp=path; temp += ".tmp";
    std::ofstream out(temp,std::ios::trunc);
    if(!out) return false;
    const bool written=write(out,c); out.close();
    std::error_code ec;
    if(!written || !out) {std::filesystem::remove(temp,ec); return false;}
    std::filesystem::rename(temp,path,ec);
    if(ec) {std::filesystem::remove(temp,ec); return false;}
    return true;
}
}

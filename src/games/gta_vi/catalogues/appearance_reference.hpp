#pragma once
#include "games/gta_vi/features/player/appearance_profiles.hpp"
#include "games/gta_vi/catalogues/catalogue_search.hpp"
#include <algorithm>
#include <cstdint>
#include <iterator>
#include <string_view>
#include <vector>

namespace aurora::vi::appearance_reference {
enum class Kind { Model, Outfit, Clothing, Tattoo, Morph };
struct Row {
    Kind kind;
    std::uint64_t key;
    std::uint32_t category, variation;
    std::string_view name, group, detail, gender;
    float min, max;
};
inline constexpr Row rows[] = {
#include "appearance_reference_data.inc"
};
inline std::vector<std::size_t> search(Kind kind, std::string_view query, std::string_view gender = {}) {
    std::vector<std::size_t> result;
    for (std::size_t i=0; i<std::size(rows); ++i) {
        const auto& r=rows[i];
        if (r.kind!=kind || (!gender.empty() && !r.gender.empty() && r.gender!="U" && r.gender!=gender)) continue;
        const auto key=catalogue_search::hex_key(r.key,r.kind==Kind::Model);
        const auto category=catalogue_search::hex_key(r.category,false);
        const auto variation=catalogue_search::hex_key(r.variation,false);
        if (catalogue_search::matches(query,{r.name,r.group,r.detail,r.gender,key.data(),
                r.category?category.data():"",r.variation?variation.data():""})) result.push_back(i);
    }
    return result;
}
inline const Row* model(std::uint64_t key) noexcept {
    for (const auto& r:rows) if(r.kind==Kind::Model && r.key==key) return &r;
    return nullptr;
}


inline bool live_clothing(const Row& r) noexcept {
    if(r.kind!=Kind::Clothing||!r.key||r.key>UINT32_MAX||r.variation)return false;
    constexpr std::string_view groups[]={"shoes","hats","tshirts","pants","shades","jackets","tanktops","shorts","shirts","masks","bags","dress","watches","sweatshirts","skirts","gloves"};
    for(auto g:groups)if(r.group==g)return true;
    return false;
}
inline const Row* live_clothing(std::uint32_t key) noexcept {
    for(const auto& r:rows)if(r.key==key&&live_clothing(r))return &r;
    return nullptr;
}

inline bool add_to_draft(appearance::Profile& draft, const Row& r) {
    auto next=draft;
    if (r.kind==Kind::Model) next.model=r.key;
    else {
        if (!r.key || r.key>UINT32_MAX) return false;
        const auto key=static_cast<std::uint32_t>(r.key);
        switch(r.kind) {
        case Kind::Outfit: next.outfit=key; break;
        case Kind::Clothing: case Kind::Tattoo:
            if(next.items.size()>=appearance::max_parts) return false;
            next.items.push_back({key,r.variation}); break;
        case Kind::Morph:
            if(next.morphs.size()>=appearance::max_morphs) return false;
            next.morphs.push_back({key,std::clamp(0.f,r.min,r.max)}); break;
        default: return false;
        }
    }
    if (!appearance::valid(next)) return false;
    draft=std::move(next);
    return true;
}
}

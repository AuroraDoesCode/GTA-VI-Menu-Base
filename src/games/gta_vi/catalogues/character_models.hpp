#pragma once
#include <array>
#include <bit>
#include <charconv>
#include <cstdint>
#include <string_view>
#include "reference_browser.hpp"

namespace aurora::vi::character {


constexpr std::uint64_t model_key(std::string_view name) noexcept {
    constexpr std::uint64_t c1=0x87c37b91114253d5ULL,c2=0x4cf5ad432745937fULL;
    auto mix=[](std::uint64_t x) constexpr {
        x ^= x >> 33; x *= 0xff51afd7ed558ccdULL;
        x ^= x >> 33; x *= 0xc4ceb9fe1a85ec53ULL;
        return x ^ (x >> 33);
    };
    auto chunk=[&](std::size_t start,std::size_t n) constexpr {
        std::uint64_t word=0;
        for(std::size_t i=0;i<n;++i) word |= std::uint64_t(static_cast<unsigned char>(ui::lower(name[start+i]))) << (8*i);
        return word;
    };
    std::uint64_t h1=0,h2=0;
    std::size_t i=0;
    for(;name.size()-i>=16;i+=16) {
        h1 ^= std::rotl(chunk(i,8)*c1,31)*c2;
        h1 = (std::rotl(h1,27)+h2)*5+0x52dce729;
        h2 ^= std::rotl(chunk(i+8,8)*c2,33)*c1;
        h2 = (std::rotl(h2,31)+h1)*5+0x38495ab5;
    }
    const auto tail=name.size()-i;
    if(tail>8) h2 ^= std::rotl(chunk(i+8,tail-8)*c2,33)*c1;
    if(tail) h1 ^= std::rotl(chunk(i,tail<8?tail:8)*c1,31)*c2;
    h1 ^= name.size(); h2 ^= name.size(); h1+=h2; h2+=h1;
    return mix(h1)+mix(h2);
}
static_assert(model_key("player_story000_00")==0x6B13B6B43F959856ULL);
static_assert(model_key("a_f_m_aa_corporate_formal_mixed_high_00")==0x05FE32FB3876D61DULL);
struct Metadata {
    std::string_view name;
    std::uint32_t record_hash;
    std::string_view fragment, capsule, age, size, facial_group, component_set;
    float reference_scale;
};
inline constexpr Metadata metadata_rows[] = {
#include "character_dump_metadata.inc"
};
inline const Metadata* metadata(std::string_view name) noexcept {
    const auto it=std::lower_bound(std::begin(metadata_rows),std::end(metadata_rows),name,
        [](const Metadata& row,std::string_view key){return row.name<key;});
    return it!=std::end(metadata_rows)&&it->name==name?it:nullptr;
}
inline const auto& keys() noexcept {
    static const auto result=[] {
        std::array<std::uint64_t,std::size(reference::characters)> values{};
        for(std::size_t i=0;i<values.size();++i) values[i]=model_key(reference::characters[i].name);
        return values;
    }();
    return result;
}
inline const reference::ReferenceLabel* find(std::uint64_t key) noexcept {
    if(!key)return nullptr;
    const auto& values=keys();
    const auto it=std::find(values.begin(),values.end(),key);
    if(it==values.end() || std::find(it+1,values.end(),key)!=values.end())return nullptr;
    return &reference::characters[static_cast<std::size_t>(it-values.begin())];
}
inline std::uint64_t parse_key(std::string_view value) noexcept {
    if(!value.starts_with("0x")&&!value.starts_with("0X"))return 0;
    value.remove_prefix(2);
    if(value.size()!=16)return 0;
    std::uint64_t key=0;
    const auto r=std::from_chars(value.data(),value.data()+value.size(),key,16);
    return r.ec==std::errc{}&&r.ptr==value.data()+value.size()?key:0;
}
inline std::vector<std::size_t> filter(std::string_view query,std::string_view category) {
    if(const auto key=parse_key(query)) {
        const auto* row=find(key);
        if(row&&(category.empty()||row->category==category))return {static_cast<std::size_t>(row-reference::characters)};
        return {};
    }
    return reference::filter(reference::characters,query,category);
}
}

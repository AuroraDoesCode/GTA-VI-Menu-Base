#pragma once
#include "games/gta_vi/catalogues/character_models.hpp"
#include "games/gta_vi/catalogues/appearance_reference.hpp"
#include <map>

namespace aurora::vi::ped_catalogue {
struct Row {
    std::uint64_t key;
    const appearance_reference::Row* named = nullptr;
    const reference::ReferenceLabel* legacy = nullptr;
    std::string_view name() const noexcept { return named ? named->name : legacy->name; }
    std::string_view category() const noexcept { return named ? named->group : legacy->category; }


    std::string_view model_name() const noexcept {
        if (named && !named->detail.empty()) return named->detail;
        return legacy ? legacy->name : std::string_view{};
    }
    bool name_key_mismatch() const noexcept {
        return named && !named->detail.empty() && character::model_key(named->detail)!=key;
    }
};
inline const std::vector<Row>& rows() {
    static const auto data=[] {
        std::map<std::uint64_t,Row> merged;
        for (const auto& r : appearance_reference::rows) {
            if (r.kind==appearance_reference::Kind::Model && r.key)
                merged.try_emplace(r.key,Row{r.key,&r,nullptr});
        }
        for (const auto& r : reference::characters) {
            const auto key=character::model_key(r.name);
            if (!key) continue;
            auto [it,inserted]=merged.try_emplace(key,Row{key,nullptr,&r});
            if (!inserted) it->second.legacy=&r;
        }
        std::vector<Row> result;
        result.reserve(merged.size());
        for (const auto& [key,row]:merged) result.push_back(row);
        std::sort(result.begin(),result.end(),[](const Row& a,const Row& b){
            return a.name()==b.name()?a.key<b.key:a.name()<b.name();
        });
        return result;
    }();
    return data;
}
inline const Row* find(std::uint64_t key) {
    for (const auto& r:rows()) if (r.key==key) return &r;
    return nullptr;
}
inline std::vector<std::string_view> categories() {
    std::vector<std::string_view> result;
    const auto add=[&](std::string_view category){
        if(!category.empty()&&std::find(result.begin(),result.end(),category)==result.end())result.push_back(category);
    };
    for(const auto& r:rows()){add(r.category());if(r.legacy)add(r.legacy->category); }
    std::sort(result.begin(),result.end());
    return result;
}
inline std::vector<std::size_t> search(std::string_view query,std::string_view category={}) {
    std::vector<std::size_t> result;
    const auto& data=rows();
    for(std::size_t i=0;i<data.size();++i){
        const auto& r=data[i];
        if(!category.empty() && category!=r.category() && (!r.legacy || category!=r.legacy->category))continue;
        const auto key=catalogue_search::hex_key(r.key);
        if(catalogue_search::matches(query,{r.name(),r.category(),r.model_name(),key.data(),
            r.legacy?r.legacy->name:std::string_view{},r.legacy?r.legacy->category:std::string_view{},
            r.legacy?r.legacy->detail:std::string_view{}}))result.push_back(i);
    }
    return result;
}
}

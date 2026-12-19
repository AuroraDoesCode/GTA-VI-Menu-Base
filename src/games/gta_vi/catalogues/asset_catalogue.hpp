#pragma once
#include "games/gta_vi/catalogues/catalogue_search.hpp"
#include <algorithm>
#include <istream>
#include <set>
#include <string>
#include <vector>

namespace aurora::vi::asset_catalogue {

struct Row {
    std::string text;
    std::size_t category_end=0,name_begin=0,name_end=0;
    bool dictionary=false;
    std::string_view category() const noexcept { return std::string_view(text).substr(0,category_end); }
    std::string_view name() const noexcept {return std::string_view(text).substr(name_begin,name_end-name_begin);}
};
struct Catalogue {
    std::vector<Row> rows;
    std::vector<std::string> categories;
    bool load(std::istream& input,bool dictionary) {
        Catalogue next;
        std::set<std::string> groups;
        std::string line;
        while(std::getline(input,line)) {
            if(!line.empty()&&line.back()=='\r')line.pop_back();
            if(line.empty())continue;
            Row row;
            row.text=std::move(line);row.dictionary=dictionary;
            if(dictionary){
                row.category_end=row.text.find('@');
                if(row.category_end==std::string::npos)row.category_end=row.text.size();
                row.name_end=row.text.size();
            }else{
                row.category_end=row.text.find(" | ");
                if(row.category_end==std::string::npos||row.category_end==0)return false;
                row.name_begin=row.category_end+3;
                row.name_end=row.text.find(" | ",row.name_begin);
                if(row.name_end==std::string::npos)row.name_end=row.text.size();
                if(row.name_begin==row.name_end)return false;
            }
            groups.emplace(row.category());
            next.rows.push_back(std::move(row));
        }
        if(!input.eof()||input.bad()||next.rows.empty())return false;
        next.categories.assign(groups.begin(),groups.end());
        *this=std::move(next);
        return true;
    }
    std::vector<std::size_t> search(std::string_view query,std::string_view category={}) const {
        std::vector<std::size_t> result;
        for(std::size_t i=0;i<rows.size();++i){
            const auto& r=rows[i];
            if((category.empty()||r.category()==category)&&catalogue_search::matches(query,{r.text}))result.push_back(i);
        }
        return result;
    }
};
}

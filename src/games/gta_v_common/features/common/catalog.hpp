#pragma once
#include <algorithm>
#include <cctype>
#include <charconv>
#include <cstdint>
#include <iomanip>
#include <istream>
#include <locale>
#include <map>
#include <ostream>
#include <sstream>
#include <string>
#include <utility>
#include <vector>
namespace aurora::gta_v_common::features {
inline bool valid_label(const std::string& s) {
    return !s.empty() && s.size() <= 96 && std::any_of(s.begin(),s.end(),[](unsigned char c){return !std::isspace(c);}) &&
        std::none_of(s.begin(),s.end(),[](unsigned char c){return c < 32 || c == 127;});
}
inline std::string fold(std::string s) {
    for (char& c:s) if(c>='A'&&c<='Z') c=static_cast<char>(c-'A'+'a');
    return s;
}
inline bool read_model(std::istream& in,std::uint32_t& model) {
    std::string token;if(!(in>>token)||token.empty()||token.size()>10)return false;
    auto result=std::from_chars(token.data(),token.data()+token.size(),model);
    return result.ec==std::errc{}&&result.ptr==token.data()+token.size()&&model!=0;
}
template<class T> struct Entry {std::string category,name;T value;bool operator==(const Entry&) const=default;};
// Data-only catalog. Codec validates, reads and writes values; no automatic execution.
template<class T,class Codec> class Catalog {
    using Key=std::pair<std::string,std::string>;
    std::map<Key,Entry<T>> entries_;
    static Key key(const std::string& category,const std::string& name){return {fold(category),fold(name)};}
public:
    static constexpr std::size_t max_entries=1024;
    bool put(std::string category,std::string name,T value) {
        if(!valid_label(category)||!valid_label(name)||!Codec::valid(value))return false;
        auto k=key(category,name);
        if(entries_.size()>=max_entries&&!entries_.contains(k))return false;
        entries_.insert_or_assign(std::move(k),Entry<T>{std::move(category),std::move(name),std::move(value)});return true;
    }
    const Entry<T>* find(const std::string& category,const std::string& name)const{
        auto it=entries_.find(key(category,name));return it==entries_.end()?nullptr:&it->second;
    }
    bool erase(const std::string& category,const std::string& name){return entries_.erase(key(category,name))!=0;}
    bool rename(const std::string& category,const std::string& name,std::string new_category,std::string new_name){
        const auto* e=find(category,name);if(!e||!valid_label(new_category)||!valid_label(new_name))return false;
        auto old=key(category,name),next=key(new_category,new_name);
        if(old!=next&&entries_.contains(next))return false;
        auto v=e->value;
        if(old==next)return put(std::move(new_category),std::move(new_name),std::move(v));
        auto node=entries_.extract(old);node.key()=std::move(next);
        node.mapped().category=std::move(new_category);node.mapped().name=std::move(new_name);
        entries_.insert(std::move(node));return true;
    }
    std::vector<Entry<T>> list(const std::string& query="",const std::string& category="")const {
        std::vector<Entry<T>> result;auto q=fold(query),c=fold(category);
        for(const auto& [k,e]:entries_)if((c.empty()||k.first==c)&&(q.empty()||k.first.find(q)!=std::string::npos||k.second.find(q)!=std::string::npos))result.push_back(e);
        return result;
    }
    std::size_t size()const noexcept{return entries_.size();}
    bool save(std::ostream& out)const{
        std::ostringstream buffer;buffer.imbue(std::locale::classic());
        buffer<<"AURORA_PRESET "<<Codec::kind<<" 1\n";
        for(const auto& [k,e]:entries_){buffer<<std::quoted(e.category)<<' '<<std::quoted(e.name)<<' ';Codec::write(buffer,e.value);buffer<<'\n';}
        out<<buffer.str();return bool(out);
    }
    bool load(std::istream& in){
        // Bound each line before parsing, and commit only after the entire document validates.
        auto line=[&](std::string& s){s.clear();char ch;while(in.get(ch)){if(ch=='\n')return true;if(s.size()>=16384)return false;s+=ch;}return false;};
        std::string s;if(!line(s)||s!=std::string("AURORA_PRESET ")+Codec::kind+" 1")return false;
        Catalog replacement;
        while(in.peek()!=std::char_traits<char>::eof()){
            if(!line(s))return false;
            std::istringstream row(s);row.imbue(std::locale::classic());std::string c,n;T value{};
            if(!(row>>std::quoted(c)>>std::quoted(n))||!Codec::read(row,value))return false;
            row>>std::ws;if(!row.eof()||replacement.find(c,n)||!replacement.put(std::move(c),std::move(n),std::move(value)))return false;
        }
        if(in.bad()||!in.eof())return false;
        entries_.swap(replacement.entries_);return true;
    }
};
}

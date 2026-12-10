#pragma once
#include <filesystem>
#include <fstream>
#include <map>
#include <string>
#include <stdexcept>
#include <algorithm>

namespace aurora::script_storage {
namespace fs = std::filesystem;
inline bool identifier(const std::string& s) {
    return !s.empty() && s.size() <= 64 && std::all_of(s.begin(), s.end(), [](unsigned char c) {
        return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_';
    });
}
inline fs::path module_path(const fs::path& root, const std::string& name) {
    if (name.size() > 200 || !name.starts_with("modules.")) throw std::runtime_error("expected modules.name");
    fs::path relative;
    std::size_t start = 0;
    for (;;) {
        auto end = name.find('.', start);
        auto part = name.substr(start, end == std::string::npos ? end : end - start);
        if (!identifier(part)) throw std::runtime_error("invalid module name");
        relative /= part;
        if (end == std::string::npos) break;
        start = end + 1;
    }
    relative += ".lua";
    auto base = fs::canonical(root);
    auto path = fs::canonical(base / relative);
    if (path != base / relative || !fs::is_regular_file(path)) throw std::runtime_error("module outside scripts or linked");
    return path;
}
inline std::string read_bounded(const fs::path& path, std::size_t max) {
    if (fs::file_size(path) > max) throw std::runtime_error("file too large");
    std::ifstream in(path, std::ios::binary);
    if (!in) throw std::runtime_error("cannot open file");
    std::string result(max + 1, '\0');
    in.read(result.data(), static_cast<std::streamsize>(result.size()));
    auto count = static_cast<std::size_t>(in.gcount());
    if (count > max || in.bad()) throw std::runtime_error("file read failed or too large");
    result.resize(count);
    return result;
}
inline std::string hex(const std::string& value) {
    constexpr char digits[] = "0123456789abcdef";
    std::string out; out.reserve(value.size()*2);
    for (unsigned char c : value) { out += digits[c>>4]; out += digits[c&15]; }
    return out;
}
inline std::string unhex(const std::string& value) {
    if (value.size()%2) throw std::runtime_error("invalid encoded value");
    auto digit=[](char c)->int { if(c>='0'&&c<='9')return c-'0'; if(c>='a'&&c<='f')return c-'a'+10; throw std::runtime_error("invalid encoded value"); };
    std::string out; for(std::size_t i=0;i<value.size();i+=2) out += static_cast<char>(digit(value[i])*16+digit(value[i+1]));
    return out;
}
using Values = std::map<std::string,std::string>;
inline fs::path config_path(const fs::path& root, const std::string& name) {
    auto base = fs::canonical(root).parent_path();
    auto data = base / "script_data";
    fs::create_directories(data);
    if (fs::canonical(data) != data) throw std::runtime_error("linked data directory");
    auto path = data / (hex(name) + ".cfg");
    auto status = fs::symlink_status(path);
    if (fs::exists(status) && (!fs::is_regular_file(status) || fs::hard_link_count(path) != 1)) throw std::runtime_error("unsafe config file");
    return path;
}
inline Values load(const fs::path& path) {
    if (!fs::exists(path)) return {};
    auto text = read_bounded(path, 300000);
    Values values;
    std::size_t start=0;
    while(start<text.size()) {
        auto end=text.find('\n',start); if(end==std::string::npos) throw std::runtime_error("invalid config record");
        auto line=text.substr(start,end-start); start=end+1;
        auto sep=line.find(' '); if(sep==std::string::npos) throw std::runtime_error("invalid config record");
        auto key=line.substr(0,sep); auto value=unhex(line.substr(sep+1));
        if(!identifier(key)||value.empty()||value.size()>1025||values.size()>=128) throw std::runtime_error("invalid config value");
        values[key]=value;
    }
    return values;
}
inline void save(const fs::path& path, const Values& values) {
    std::ofstream out(path,std::ios::binary|std::ios::trunc);
    if(!out) throw std::runtime_error("cannot open config");
    for(const auto& [key,value]:values) out << key << ' ' << hex(value) << '\n';
    out.close(); if(!out) throw std::runtime_error("cannot save config");
}
} // namespace aurora::script_storage

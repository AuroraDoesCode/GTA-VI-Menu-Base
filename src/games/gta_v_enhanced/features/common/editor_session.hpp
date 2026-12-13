#pragma once
#include "games/gta_v_enhanced/features/common/catalog.hpp"
#include <optional>
namespace aurora::enhanced::features {
template<class T, class Codec> struct EditorSession {
    T draft{};
    std::optional<T> checkpoint;
    Catalog<T,Codec> presets;
    void mark() { checkpoint=draft; }
    bool revert() { if(!checkpoint)return false; draft=*checkpoint; return true; }
    bool save(std::string name) { return presets.put("Local",std::move(name),draft); }
    bool select(const std::string& name,const std::string& category="Local") { auto* e=presets.find(category,name); if(!e)return false; mark();draft=e->value;return true; }
    std::string export_text() const { std::ostringstream out; if(!presets.save(out))return {};return out.str(); }
    bool import_text(const std::string& text) { if(text.size()>4*1024*1024)return false;std::istringstream in(text);return presets.load(in); }
};
}

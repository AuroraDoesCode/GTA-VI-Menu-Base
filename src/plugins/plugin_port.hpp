#pragma once
#include <string>
#include <string_view>
#include <vector>
namespace aurora {
struct PluginInfo {
    std::string name, version, description;
    bool loaded = false;
};

class PluginPort {
public:
    virtual ~PluginPort() = default;
    virtual bool load(std::string_view name, std::string& error) = 0;
    virtual bool unload(std::string_view name, std::string& error) = 0;
    virtual std::vector<PluginInfo> list() const = 0;
};
}

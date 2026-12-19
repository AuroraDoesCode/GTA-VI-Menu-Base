#include "scripting/runtime.hpp"
#include <fstream>
#include <iostream>
#include <stdexcept>
using namespace aurora;
struct MockPlugins final : PluginPort {
    bool loaded = false;
    unsigned starts = 0, stops = 0;
    bool load(std::string_view id, std::string& error) override {
        if (id != "approved") { error = "not approved"; return false; }
        if (!loaded) { loaded = true; ++starts; }
        return true;
    }
    bool unload(std::string_view id, std::string& error) override {
        if (id != "approved" || !loaded) { error = "not loaded"; return false; }
        loaded = false; ++stops; return true;
    }
    std::vector<PluginInfo> list() const override { return {{"approved", "1.0", "mock", loaded}}; }
};
int main() {
    auto root = std::filesystem::current_path() / "aurora-plugin-test-scripts";
    std::filesystem::create_directories(root);
    int code = 0;
    {
        std::ofstream(root / "blocked.lua") << R"lua(
            assert(not g_plugins.available())
            assert(#g_plugins.list() == 0)
            assert(not g_plugins.is_loaded('approved'))
            assert(g_plugins.get_info('approved') == nil)
            local ok, err = g_plugins.load('approved')
            assert(ok == nil and type(err) == 'string')
            assert(package == nil and io == nil and os == nil)
        )lua";
        std::ofstream(root / "preview.lua") << R"lua(
            assert(g_plugins.available())
            assert(#g_plugins.list() == 1)
            assert(not g_plugins.is_loaded('approved'))
            assert(g_plugins.load('arbitrary.dll') == nil)
            assert(g_plugins.load('approved'))
            assert(g_plugins.load('approved'))
            assert(g_plugins.is_loaded('approved'))
            assert(g_plugins.get_info('approved').loaded)
            assert(g_plugins.get_version('approved') == '1.0')
            assert(g_plugins.unload('approved'))
            assert(not g_plugins.is_loaded('approved'))
            assert(g_plugins.unload('approved') == nil)
        )lua";
        Scripts blocked(root);
        MockPlugins mock;
        Scripts preview(root, nullptr, &mock);
        if (!blocked.load("blocked.lua") || !preview.load("preview.lua") || mock.starts != 1 || mock.stops != 1) {
            for (const auto& line : blocked.logs()) std::cerr << line << '\n';
            for (const auto& line : preview.logs()) std::cerr << line << '\n';
            code = 1;
        }
    }
    std::filesystem::remove_all(root);
    return code;
}

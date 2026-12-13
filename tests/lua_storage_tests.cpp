#include "scripting/runtime.hpp"
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <chrono>
using namespace aurora;
int main() {
    auto root = std::filesystem::temp_directory_path() / ("aurora-storage-test-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    auto scripts = root / "scripts";
    std::filesystem::create_directories(scripts / "modules");
    auto put = [&](const char* file, const char* code) { std::ofstream(scripts / file) << code; };
    auto check = [](bool ok, const char* message) { if(!ok) throw std::runtime_error(message); };
    try {
        put("modules/sample.lua", "counter=(counter or 0)+1; return {count=counter}");
        put("modules/cycle.lua", "return require('modules.cycle')");
        put("modules/false_value.lua", "return false");
        put("first.lua", R"lua(
            local a=require('modules.sample')
            assert(a==require('modules.sample') and a.count==1)
            assert(require('modules.false_value')==false)
            assert(config.get('absent',42)==42 and config.get('absent')==nil)
            assert(config.set('enabled',true))
            assert(config.set('big',0x123456789abcdef))
            assert(config.set('name','line\nwith\0bytes'))
            assert(config.set('fraction',1.2345678901234567))
            assert(config.set('remove',true) and config.set('remove',nil))
            assert(config.save())
            assert(util.joaat('WEAPON_PISTOL')==0x1b06d571)
            assert(util.clamp(8,0,5)==5 and util.lerp(2,4,0.5)==3)
            assert(util.api_version()=='0.6.1' and type(util.monotonic_ms())=='number')
        )lua");
        put("second.lua", "assert(require('modules.sample').count==1); assert(config.get('enabled')==nil)");
        put("traversal.lua", "require('modules...first')");
        put("cycle.lua", "require('modules.cycle')");
        put("bad_config.lua", "config.set('a',{})");
        put("bad_key.lua", "config.get('bad/key')");
        put("modules/binary.lua", "\x1bLua");
        put("binary.lua", "require('modules.binary')");
        put("large.lua", "require('modules.large')");
        std::ofstream(scripts / "modules/large.lua") << std::string(262145, ' ');
        std::ofstream(root / "outside.lua") << "return 1";
        std::error_code link_error;
        std::filesystem::create_symlink(root / "outside.lua", scripts / "modules/linked.lua", link_error);
        put("linked.lua", "require('modules.linked')");
        Scripts host(scripts);
        check(host.load("first.lua"), "first load");
        check(host.load("second.lua"), "isolation");
        host.unload_all();
        put("first.lua", R"lua(
            assert(config.get('enabled')==true)
            assert(config.get('big')==0x123456789abcdef)
            assert(config.get('name')=='line\nwith\0bytes')
            assert(config.get('fraction')==1.2345678901234567)
            assert(config.get('remove')==nil)
        )lua");
        check(host.load("first.lua"), "reload persisted values");
        check(!host.load("traversal.lua"), "traversal rejected");
        check(!host.load("cycle.lua"), "cycle rejected");
        check(!host.load("bad_config.lua"), "non scalar rejected");
        check(!host.load("bad_key.lua"), "invalid key rejected");
        check(!host.load("binary.lua"), "binary module rejected");
        check(!host.load("large.lua"), "oversized module rejected");
        if (!link_error) check(!host.load("linked.lua"), "linked module rejected");
        host.unload_all();
        std::filesystem::remove_all(root);
        std::cout << "Lua storage tests passed\n";
    } catch(const std::exception& e) { std::cerr << e.what() << '\n'; std::filesystem::remove_all(root); return 1; }
}

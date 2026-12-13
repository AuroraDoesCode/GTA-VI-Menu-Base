#include "scripting/runtime.hpp"
#include "games/preview_backend.hpp"
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
using namespace aurora;
int main() {
    const auto root=std::filesystem::temp_directory_path()/ ("aurora-dict-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    std::filesystem::create_directories(root);
    try {
        auto run=[&](GamePort* backend, int expected) {
            std::ofstream(root/"probe.lua") << "assert(g_natives.count()==" << expected << ")\n" << R"lua(
                assert(ui==g_imgui and game.supports('g_imgui'))
                assert(type(g_natives.source())=='string')
                assert(g_natives.invoke==nil and g_natives.call==nil)
                local rows,total,next_offset=g_natives.list(0,3)
                assert(total==g_natives.count())
                assert(game.supports('g_natives') == (total>0))
                if total==0 then assert(#rows==0 and next_offset==nil) return end
                assert(#rows==3 and next_offset==3)
                local page, count, offset=g_natives.list(total-1,64)
                assert(#page==1 and count==total and offset==nil)
                assert(#g_natives.namespaces()>0)
                assert(g_natives.exists('ENTITY::GET_ENTITY_HEALTH'))
                local e=assert(g_natives.find('entity::get_entity_health'))
                assert(type(e.hash)=='string' and #e.hash==18 and #e.params>0)
                local h=e.hash
                local matches,matched=g_natives.search('get_entity_health',0,8)
                assert(#matches>0 and matched>=#matches)
                e.name='changed'
                assert(g_natives.find('ENTITY::GET_ENTITY_HEALTH').name=='GET_ENTITY_HEALTH')
                assert(g_natives.is_supported('ENTITY::GET_ENTITY_HEALTH')==nil)
                assert(g_natives.is_supported('NO_SUCH_NATIVE')==false)
                local a=g_natives.get(h)
                if a then assert(a.hash==h) end
                assert(g_natives.find('NO_SUCH_NATIVE')==nil)
                assert(g_natives.signature('ENTITY::GET_ENTITY_HEALTH'):find('GET_ENTITY_HEALTH',1,true))
            )lua";
            Scripts scripts(root,backend);
            if (!scripts.load("probe.lua")) { for(auto& m:scripts.logs()) std::cerr<<m<<'\n'; throw std::runtime_error("Lua probe failed"); }
        };
        PreviewBackend legacy(GameTarget::GtaVLegacy), enhanced(GameTarget::GtaVEnhanced), vi(GameTarget::GtaVI);
        run(&legacy,6568); run(&enhanced,6720); run(&vi,6829); run(nullptr,0);
        std::filesystem::remove_all(root);
    } catch (...) { std::filesystem::remove_all(root); return 1; }
}

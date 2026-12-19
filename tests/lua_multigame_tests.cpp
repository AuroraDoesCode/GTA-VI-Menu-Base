#include "scripting/runtime.hpp"
#include "games/preview_backend.hpp"
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
using namespace aurora;
struct MockNative final : GamePort {
    GameSnapshot state{};
    GameIdentity identity() const noexcept override { return {GameTarget::GtaVI, BackendKind::Native, "mock-build"}; }
    GameSnapshot snapshot() const noexcept override { return state; }
    bool request_mission_hash() noexcept override { return false; }
};
int main() {
    const auto root = std::filesystem::temp_directory_path() / ("aurora-multigame-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    std::filesystem::create_directories(root);
    try {
        auto run = [&](GamePort* backend, const char* code) {
            std::ofstream(root / "probe.lua") << code;
            Scripts scripts(root, backend);
            if (!scripts.load("probe.lua")) {
                for (auto& msg : scripts.logs()) std::cerr << msg << '\n';
                throw std::runtime_error("Lua probe failed");
            }
        };
        PreviewBackend legacy(GameTarget::GtaVLegacy), enhanced(GameTarget::GtaVEnhanced);
        const std::string shared = R"lua(
            assert(game.title() == 'gta_v' and game.backend() == 'preview' and game.build() == nil)
            assert(game.supports('menu') and game.supports('config') and not game.supports('player.health'))
            assert(not game.supports('unknown') and not game.supports('menu\0junk'))
            assert(player.get() == nil and vehicle.get() == nil and not player.heal())
            assert(not vehicle.spawn('1234') and not stats.snapshot().available)
            assert(g_stats==stats and g_stats.snapshot().available==false)
            assert(g_globals.count()==0 and g_locals.count()==0)
            assert(g_globals.load_reference({edition=game.edition(),build='synthetic',source='test',entries={{name='counter',type='int'}}})==1)
            assert(g_globals.source().matches_edition and not g_globals.source().live)
            assert(g_globals.find('counter').type=='int')
            assert(g_globals.write_int('event.count', 0))
            assert(g_globals.read_int('event.count')==0)
            assert(g_globals.write_string('event.label', 'test'))
            assert(g_globals.read_string('event.label')=='test')
            assert(g_globals.write_float('event.speed', 1.5))
            assert(g_globals.read_float('event.speed')==1.5)
            assert(g_globals.write_bool('event.active', false))
            assert(g_globals.read_bool('event.active')==false)
            assert(g_globals.type('event.active')=='bool' and g_globals.exists('event.active'))
            assert(not g_globals.write_int('event.active', 1))
            assert(g_globals.reset('event.active') and not g_globals.exists('event.active'))
            assert(not g_globals.write_int(123, 1))
            assert(g_locals.load_reference({edition=game.edition(),build='synthetic',source='test',entries={{script='fixture',name='value',type='bool'}}})==1)
            assert(g_locals.find('value','fixture').type=='bool')
            local root = menu.my_root()
            local toggle = root:toggle('Enabled', false)
            toggle:set(true)
            assert(toggle:get() and toggle:is_valid())
            assert(toggle:remove() and not toggle:is_valid())
        )lua";
        run(&legacy, ("assert(game.edition() == 'legacy');" + shared).c_str());
        run(&enhanced, ("assert(game.edition() == 'enhanced');" + shared).c_str());
        run(nullptr, "assert(game.title() == 'unknown' and game.backend() == 'unavailable' and game.build() == nil and game.supports('ui'))");
        MockNative native;
        native.state.player_valid = true;
        native.state.writes_enabled = true;
        run(&native, "assert(game.title() == 'gta_vi' and game.edition() == 'development' and game.backend() == 'native' and game.build() == 'mock-build' and game.supports('player.health') and game.supports('player.write'))");
        std::filesystem::remove_all(root);
        std::cout << "Cross-game Lua SDK tests passed\n";
    } catch (...) { std::filesystem::remove_all(root); return 1; }
}

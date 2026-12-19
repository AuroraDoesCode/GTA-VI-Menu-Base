#include "scripting/runtime.hpp"
#include <algorithm>
#include <cstring>
#include <fstream>
#include <iostream>
#include <stdexcept>
using namespace aurora;
namespace {
void require(bool condition, const char* message) {
    if (!condition) throw std::runtime_error(message);
}
bool logged(const Scripts& scripts, const char* text) {
    return std::any_of(scripts.logs().begin(), scripts.logs().end(),
                       [&](const auto& line) { return line.find(text) != std::string::npos; });
}
struct MockGame final : GamePort {
    GameSnapshot state{};
    StatsSnapshot stats{};
    unsigned calls = 0;
    bool expansion = false;
    unsigned extra_calls = 0;
    GameSnapshot snapshot() const noexcept override { return state; }
    StatsSnapshot stats_snapshot() const noexcept override { return stats; }
    bool request_mission_hash() noexcept override { return false; }
    bool request_player_action(PlayerAction a) noexcept override {
        if (expansion && state.writes_enabled && a.kind != ActionKind::Heal) {
            ++extra_calls;
            return true;
        }
        if (a.kind != ActionKind::Heal || !state.writes_enabled) return false;
        ++calls; return true;
    }
    bool request_vehicle_action(VehicleAction a) noexcept override {
        if (!expansion || !state.writes_enabled || (a.kind != VehicleKind::DoorLock && a.kind != VehicleKind::AutoProtection)) return false;
        ++extra_calls; return true;
    }
};
struct MockUi final : UiPort {
    unsigned widgets = 0;
    void text(const char*) override {}
    bool button(const char*) override { return false; }
    bool checkbox(const char*, bool value) override { return value; }
    float slider(const char*, float value, float, float) override { return value; }
    bool image(const char*, float, float) override { return false; }
    void separator() override { ++widgets; }
    void same_line() override { ++widgets; }
    void input_text(const char*, char* buffer, std::size_t size) override {
        require(size >= 6, "input buffer"); std::memcpy(buffer, "Bison", 6); ++widgets;
    }
    int input_int(const char*, int, int, int) override { ++widgets; return 42; }
    void progress(float fraction, const char*) override { require(fraction == 1, "progress clamp"); ++widgets; }
};
}
int main() {
    const auto root = std::filesystem::current_path() / "aurora-sdk-test-scripts";
    std::filesystem::create_directories(root);
    auto put = [&](const char* name, const char* code) { std::ofstream(root / name) << code; };
    try {
        MockGame game;
        Scripts scripts(root, &game);
        put("sdk.lua", R"lua(
            assert(script.info().api_version == '0.6.1')
            assert(g_imgui.icon('horse') == utf8.char(0xf6f0))
            assert(ui.icon('fa-star') == utf8.char(0xf005))
            assert(g_imgui.icon('not-an-icon') == nil)
            local icons = g_imgui.icon_names()
            assert(#icons == 1355 and icons[1] < icons[#icons])
            assert(script.info().name == 'sdk.lua')
            assert(not game.capabilities().player)
            assert(not player.heal())
            assert(player.get() == nil and vehicle.get() == nil)
            local cancelled = scheduler.spawn(function() error('cancelled task ran') end)
            assert(scheduler.cancel(cancelled) and not scheduler.cancel(cancelled))
            local repeating
            repeating = scheduler.every(0, function()
                logger.info('repeat once')
                assert(scheduler.cancel(repeating))
            end)
            scheduler.after(0, function() logger.info('after fired') end)
            scheduler.spawn(function()
                scheduler.spawn(function() logger.info('child fired') end)
                logger.info('parent fired')
            end)
            events.on('ready', function()
                assert(player.get() ~= nil and game.capabilities().writes)
                assert(player.get().model == 0x3F959856)
                assert(player.get().model_key == "0x6B13B6B43F959856")
                assert(player.heal())
                logger.info('ready fired')
            end)
            events.on('unready', function() logger.info('unready fired') end)
            events.on('player_changed', function() logger.info('player changed') end)
            events.on('vehicle_entered', function() logger.info('vehicle entered') end)
            events.on('vehicle_exited', function() logger.info('vehicle exited') end)
            events.on('wanted_changed', function() logger.info('wanted changed') end)
            events.on('tick', function() error('isolated event failure') end)
            ui.on_draw(function()
                ui.separator(); ui.same_line()
                assert(ui.input_text('Search', '') == 'Bison')
                assert(ui.input_int('Number', 5, 0, 10) == 10)
                ui.progress(2, 'Done')
                assert(stats.snapshot().value == 99)
                scheduler.spawn(function() logger.info('draw task fired') end)
                logger.info('widgets verified')
            end)
            script.on_unload(function() logger.info('cleanup called') end)
        )lua");
        require(scripts.load("sdk.lua"), "SDK load");
        scripts.tick();
        require(logged(scripts, "parent fired") && !logged(scripts, "child fired"), "new task deferred");
        require(!logged(scripts, "cancelled task ran") && !logged(scripts, "after fired"), "cancel and delay");
        scripts.tick();
        require(logged(scripts, "child fired") && logged(scripts, "after fired"), "task resumes");
        require(scripts.entries().front().tasks == 0, "task cleanup");
        require(std::count_if(scripts.logs().begin(), scripts.logs().end(), [](auto& l) { return l.find("repeat once") != std::string::npos; }) == 1, "self cancellation");
        require(std::count_if(scripts.logs().begin(), scripts.logs().end(), [](auto& l) { return l.find("isolated event failure") != std::string::npos; }) == 1, "failing event disabled");
        game.state.player_valid = game.state.writes_enabled = game.state.extras_valid = true;
        game.state.ped_low = 1;
        game.state.model = 0x3F959856u;
        game.state.vi_model_key = 0x6B13B6B43F959856ULL;
        scripts.tick(); require(logged(scripts, "ready fired") && game.calls == 1, "ready transition");
        game.state.vehicle_valid = true; game.state.vehicle_low = 2; game.state.wanted = 1;
        scripts.tick(); require(logged(scripts, "vehicle entered") && logged(scripts, "wanted changed"), "vehicle and wanted events");
        game.state.vehicle_low = 3; game.state.ped_low = 2;
        scripts.tick(); require(logged(scripts, "vehicle exited") && logged(scripts, "player changed"), "identity changes");
        game.state.player_valid = game.state.vehicle_valid = false;
        scripts.tick(); require(logged(scripts, "unready fired"), "unready transition");
        game.stats.valid = true; game.stats.value.integer = 99;
        MockUi ui; scripts.draw("sdk.lua", ui);
        require(ui.widgets == 5 && logged(scripts, "widgets verified"), "widgets and stats snapshot");
        require(!logged(scripts, "draw task fired"), "draw task deferred");
        scripts.tick(); require(logged(scripts, "draw task fired"), "draw task resumed");
        scripts.unload_all(); require(logged(scripts, "cleanup called"), "unload lifecycle");
        put("limit.lua", "for i=1,17 do scheduler.spawn(function() end) end");
        require(!scripts.load("limit.lua"), "task limit");
        put("invalid.lua", "events.on('wrong',function() end)");
        require(!scripts.load("invalid.lua"), "event validation");
        put("isolate.lua", "assert(_G.marker == nil); assert(io == nil and os == nil and debug == nil)");
        put("first.lua", "marker = true");
        require(scripts.load("first.lua") && scripts.load("isolate.lua"), "state isolation");
        game.expansion = true; game.state.writes_enabled = true;
        put("expansion.lua", R"lua(
            assert(player.clean())
            assert(player.auto_heal(true))
            assert(player.undo_teleport())
            assert(vehicle.set_locked(false))
            assert(vehicle.auto_protection(true))
            assert(world.hold_weather(true, 2))
            assert(world.hold_weather(false))
            assert(world.hold_time_scale(true, 0.5))
            assert(world.hold_time_scale(false))
            assert(not world.hold_weather(true, 11))
            assert(not world.hold_time_scale(true, 2))
        )lua");
        require(scripts.load("expansion.lua") && game.extra_calls == 9,"new bindings dispatch");
        std::cout << "Lua SDK tests passed\n";
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n'; std::filesystem::remove_all(root); return 1;
    }
    std::filesystem::remove_all(root);
}

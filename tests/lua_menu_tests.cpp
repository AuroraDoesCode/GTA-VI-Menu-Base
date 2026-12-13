#include "scripting/runtime.hpp"
#include <algorithm>
#include <chrono>
#include <cstring>
#include <fstream>
#include <iostream>
#include <stdexcept>

using namespace aurora;
namespace {
void check(bool ok, const char* message) {
    if (!ok) throw std::runtime_error(message);
}
bool logged(const Scripts& scripts, const char* text) {
    return std::any_of(scripts.logs().begin(), scripts.logs().end(),
                       [&](const auto& line) { return line.find(text) != std::string::npos; });
}
struct MockUi final : UiPort {
    bool stable = false, interact = false;
    int immediate_draws = 0;
    std::vector<std::string> labels;
    void stable_ids(bool value) override { stable = value; }
    void text(const char* value) override {
        labels.emplace_back(value);
        if (!stable && std::string(value) == "immediate") ++immediate_draws;
    }
    bool button(const char* value) override {
        labels.emplace_back(value);
        return interact && std::string(value).starts_with("Action###");
    }
    bool checkbox(const char* title, bool value) override {
        check(stable, "stable checkbox ID");
        labels.emplace_back(title);
        return interact && std::string(title).starts_with("Toggle###") ? true : value;
    }
    float slider(const char* title, float value, float, float) override {
        labels.emplace_back(title);
        return interact ? 0.5f : value;
    }
    int input_int(const char* title, int value, int, int) override {
        labels.emplace_back(title);
        return interact ? 7 : value;
    }
    void input_text(const char* title, char* buffer, std::size_t size) override {
        labels.emplace_back(title);
        if (interact && size >= 4) std::memcpy(buffer, "new", 4);
    }
    bool image(const char*, float, float) override { return false; }
};
}
int main() {
    auto root = std::filesystem::temp_directory_path() / ("aurora-menu-test-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    std::filesystem::create_directories(root);
    auto put = [&](const char* file, const char* code) { std::ofstream(root / file) << code; };
    try {
        Scripts host(root);
        put("menu.lua", R"lua(
            local root=menu.my_root()
            assert(root==menu.my_root())
            local page=root:list('Page')
            local group=page:group('Group')
            local action=group:action('Action', function() logger.info('action called') end)
            local toggle=group:toggle('Toggle',false,function(v) assert(v); logger.info('toggle changed') end)
            local float=group:slider_float('Float',0,1,0.1,function(v) assert(v==0.5); logger.info('float changed') end)
            local int=group:slider_int('Integer',0,10,2,function(v) assert(v==7); logger.info('integer changed') end)
            local text=group:input_text('Text','old',function(v) assert(v=='new'); logger.info('text changed') end)
            local hidden=group:action('Hidden',function() error('hidden action invoked') end)
            hidden:set_visible(false)
            assert(not hidden:is_visible() and not hidden:trigger())
            local disabled=group:action('Disabled',function() error('disabled action invoked') end)
            disabled:set_enabled(false)
            assert(not disabled:is_enabled() and not disabled:trigger())
            local renamed=group:label('Old')
            renamed:set_label('New label')
            assert(toggle:get()==false and not toggle:set(false))
            assert(toggle:set(true) and toggle:get()==true and toggle:set(false))
            assert(action:trigger())
            assert(text:get()=='old')
            local dynamic=false
            ui.on_draw(function()
                ui.text('immediate')
                if toggle:get() and not dynamic then
                    assert(float:get()==0.5 and int:get()==7 and text:get()=='new')
                    group:label('Dynamic control')
                    dynamic=true
                    logger.info('values persisted')
                end
            end)
        )lua");
        check(host.load("menu.lua"), "menu script load");
        check(logged(host,"action called"), "explicit trigger");
        MockUi ui;
        host.draw("menu.lua", ui);
        check(!logged(host,"float changed") && !logged(host,"toggle changed"), "no initial callback");
        check(std::none_of(ui.labels.begin(),ui.labels.end(),[](const auto& v){return v.starts_with("Hidden");}), "hidden control");
        check(std::find(ui.labels.begin(),ui.labels.end(),"Disabled (disabled)")!=ui.labels.end(), "disabled label");
        check(std::find(ui.labels.begin(),ui.labels.end(),"New label")!=ui.labels.end(), "rename");
        ui.interact=true;
        host.draw("menu.lua",ui);
        check(logged(host,"toggle changed") && logged(host,"float changed") && logged(host,"integer changed") && logged(host,"text changed") && logged(host,"values persisted"), "widget change callbacks and state");
        ui.interact=false;
        host.draw("menu.lua",ui);
        check(std::find(ui.labels.begin(),ui.labels.end(),"Dynamic control")!=ui.labels.end(), "dynamic control");
        check(ui.immediate_draws==3 && !ui.stable, "immediate mode preserved");
        put("fault.lua", "menu.my_root():action('Action',function() error('menu error') end); ui.on_draw(function() ui.text('immediate') end)");
        check(host.load("fault.lua"), "fault script load");
        ui.interact=true;
        host.draw("fault.lua",ui);
        check(logged(host,"menu error") && ui.immediate_draws==4, "menu error isolated");
        host.draw("fault.lua",ui);
        check(ui.immediate_draws==5 && !ui.stable, "immediate survived menu fault");
        put("bad_range.lua", "menu.my_root():slider_float('Invalid',1,1,1)");
        put("bad_value.lua", "local x=menu.my_root():toggle('Toggle',false); x:set(1)");
        put("bad_label.lua", "menu.my_root():action('Invalid###id',function() end)");
        put("bad_size.lua", "for i=1,65 do menu.my_root():label('Too many') end");
        put("bad_depth.lua", "local r=menu.my_root(); for i=1,9 do r=r:list('Deep') end");
        for (const char* f : {"bad_range.lua","bad_value.lua","bad_label.lua","bad_size.lua","bad_depth.lua"})
            check(!host.load(f), "invalid menu rejected");
        host.unload_all();
        check(host.running_count()==0, "unload");
        check(host.load("menu.lua"), "reload");
        host.unload_all();
        std::filesystem::remove_all(root);
        std::cout << "Lua menu tests passed\n";
    } catch(const std::exception& e) {
        std::cerr << e.what() << '\n';
        std::filesystem::remove_all(root);
        return 1;
    }
}

#include "scripting/runtime.hpp"
#include <algorithm>
#include <chrono>
#include <fstream>
#include <iostream>
#include <stdexcept>
using namespace aurora;
void check(bool b,const char* t) { if(!b) throw std::runtime_error(t); }
bool logged(Scripts& s,const char* t) { return std::any_of(s.logs().begin(),s.logs().end(),[&](auto& v){return v.find(t)!=std::string::npos;}); }
struct MockUi:UiPort {
    int windows=0,children=0,tables=0,window_calls=0,draws=0;
    bool begin_window(const char*,const char*,float,float,bool&) override {++windows;++window_calls;return true;}
    void end_window() override {--windows;}
    bool begin_child(const char*,float,float) override {++children;return true;}
    void end_child() override {--children;}
    bool begin_table(const char*,int) override {++tables;return true;}
    void end_table() override {--tables;}
    bool table_next_column() override {return true;}
    void text(const char*) override {++draws;}
    bool button(const char*) override {return false;}
    bool checkbox(const char*,bool v) override {return v;}
    float slider(const char*,float v,float,float) override {return v;}
    bool image(const char*,float,float) override {return false;}
};
struct MockHud:DrawPort {
    int shapes=0;
    void rect(float x,float,float w,float,DrawColor c,float,float,bool) override {check(x==20&&w==240&&c.a==220,"rect args");++shapes;}
    void gradient(float,float,float,float,DrawColor,DrawColor,DrawColor,DrawColor) override {++shapes;}
    void line(float,float,float,float,DrawColor,float) override {++shapes;}
    void circle(float,float,float,DrawColor,float,bool) override {++shapes;}
    void triangle(float,float,float,float,float,float,DrawColor,float,bool) override {++shapes;}
    void text(float,float,const char*,DrawColor,float) override {++shapes;}
    bool image(const char*,float,float,float,float,DrawColor) override {return false;}
    std::pair<float,float> screen_size() const override {return {1920,1080};}
    std::pair<float,float> text_size(const char*,float) const override {return {20,10};}
};
int main(){
    auto root=std::filesystem::temp_directory_path()/("aurora-draw-test-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));std::filesystem::create_directories(root);
    auto put=[&](const char* f,const char* t){std::ofstream(root/f)<<t;};
    try {
        put("draw.lua",R"lua(
            assert(ui==g_imgui)
            g_imgui.on_window('Window', function()
                assert(g_imgui.is_window_visible())
                g_imgui.child('child',200,100,function()
                    g_imgui.table('table',2,function() assert(g_imgui.table_next_column());g_imgui.text('cell');error('nested failure') end)
                end)
            end)
            g_imgui.on_draw(function() g_imgui.text('panel');assert(g_imgui.slider_int('integer',9,0,4)==4);assert(g_imgui.combo('choices',1,{'one','two'})==1);logger.info('panel survived') end)
            g_draw.on_draw(function()
                local w,h=g_draw.screen_size();assert(w==1920 and h==1080)
                g_draw.rect_filled(20,20,240,60,20,20,20,220)
                g_draw.line(0,0,1,1,1,2,3,255)
                error('HUD failure')
            end)
        )lua");
        Scripts s(root);MockUi ui;MockHud hud;
        put("bad_context.lua","g_draw.screen_size()");
        check(!s.load("bad_context.lua")&&logged(s,"g_draw calls require"),"context restriction");
        put("bad_color.lua","g_draw.on_draw(function() g_draw.rect(0,0,1,1,256,0,0,255) end)");
        put("bad_number.lua","g_draw.on_draw(function() g_draw.line(0/0,0,1,1,0,0,0,255) end)");
        check(s.load("bad_color.lua")&&s.load("bad_number.lua"),"invalid draw scripts load");
        s.draw_hud(hud);check(hud.shapes==0&&logged(s,"colour channels")&&logged(s,"number outside"),"input validation");
        s.unload_all();
        check(s.load("draw.lua"),"script load");s.draw_windows(ui);
        check(ui.windows==0&&ui.children==0&&ui.tables==0&&ui.window_calls==1,"scope cleanup");
        check(logged(s,"nested failure"),"error logged");s.draw_windows(ui);check(ui.window_calls==1,"failed window disabled");
        s.draw("draw.lua",ui);check(logged(s,"panel survived"),"panel independent");
        s.draw_hud(hud);check(hud.shapes==2&&logged(s,"HUD failure"),"HUD independent");s.draw_hud(hud);check(hud.shapes==2,"failed HUD disabled");
        s.unload_all();s.draw_windows(ui);s.draw_hud(hud);check(ui.window_calls==1&&hud.shapes==2,"unload cleanup");
        std::cout<<"Lua drawing tests passed\n";
    }catch(const std::exception& e){std::cerr<<e.what()<<'\n';std::filesystem::remove_all(root);return 1;}std::filesystem::remove_all(root);
}

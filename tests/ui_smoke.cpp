#include "ui/menu.hpp"
#include "ui/theme.hpp"
#include "ui/dashboard_layout.hpp"
#include <imgui.h>
#include <imgui_internal.h> // Target the actual Workshop/Neons tab in the pinned headless UI.
#include <cstdio>
#include <cstdlib>
#include <cassert>
#include <fstream>
#include <iterator>
#include <vector>
namespace iv {
void Menu::OnCreateDevice(ID3DDevice*,PresentParameters*) {}
void Menu::OnResetDevice(ID3DDevice*,PresentParameters*) {}
void Menu::OnLostDevice(ID3DDevice*) {}
void Menu::OnDestroyDevice(ID3DDevice*) {}
void Menu::OnRender(ID3DDevice*) {}
void Menu::submit(Command c) { bridge_.submit(c); }
void Menu::save() {}
bool Menu::saveLocations() {return true;}
struct UiSmoke {
    static bool open(const Menu& m) {return m.open_;}
    static int page(const Menu& m) {return m.page_;}
    static void draw(Menu& m,int page,float scale,const View& v) {
        m.open_=true;m.page_=page;m.uiScale_=scale;
        ImGui::GetIO().FontGlobalScale=scale;
        m.speedometer(v);m.draw();
    }
};
}
int main(int argc,char** argv) {
    if(argc<2){std::fprintf(stderr,"usage: ui_smoke <fontawesome.ttf> [text font.ttf]\n");return 1;}
    std::ifstream font(argv[1],std::ios::binary);
    std::vector<unsigned char> bytes((std::istreambuf_iterator<char>(font)),{});
    assert(!bytes.empty());
    ImGui::CreateContext(); auto& io=ImGui::GetIO();io.IniFilename=nullptr;
    if(argc>2) io.Fonts->AddFontFromFileTTF(argv[2],18.f);
    if(io.Fonts->Fonts.empty()){ImFontConfig cfg;cfg.SizePixels=18;io.Fonts->AddFontDefault(&cfg);}
    iv::aurora::mergeIcons(io,bytes.data(),bytes.size());
    unsigned char* pixels{};int tw{},th{};io.Fonts->GetTexDataAsRGBA32(&pixels,&tw,&th);
    io.Fonts->SetTexID((ImTextureID)1);
    iv::aurora::applyTheme();
    io.ConfigFlags|=ImGuiConfigFlags_NavEnableKeyboard;
    for(const auto& page:iv::aurora::pages) assert(io.Fonts->Fonts[0]->FindGlyphNoFallback(page.code));
    iv::Bridge bridge;iv::LuaControl lua;iv::LuaView luaView;luaView.directory="AuroraIV.scripts";luaView.entries.push_back({"example.lua","Ready",false});lua.publish(luaView);iv::Menu menu(bridge,&lua);iv::View view;
    view.player.ready=view.player.controllable=true;view.player.menuOwnsControl=true;
    view.player.health=200;view.player.armour=100;view.player.car=5;view.player.carSpeed=30;
    view.advanced.episode=0;view.advanced.cash=1059964;
    view.status="Story-mode character ready.";view.options.god=true;view.advanced.stamina=true;
    iv::TrainRecord sampleTrain{};sampleTrain.serial=42;sampleTrain.handle=7;
    sampleTrain.model=0x2fbc4d30;sampleTrain.measured=10.f;
    sampleTrain.motion.request(15.f,2.f,4.f,10.f);sampleTrain.stationStopsKnown=true;
    view.advanced.studio.trains.push_back(sampleTrain);
    int frames=0;
    for(const auto size:{ImVec2(1920,1080),ImVec2(1280,720),ImVec2(800,600),ImVec2(640,480),ImVec2(2560,1440)}) {
        io.DisplaySize=size;io.DeltaTime=1.f/60.f;
        for(float scale:{.8f,1.f,1.5f}) {
            const auto l=iv::aurora::dashboardLayout(size.x,size.y,scale);
            assert(l.x>=0&&l.y>=0&&l.x+l.w<=size.x&&l.y+l.h<=size.y);
            assert(l.left<l.right&&l.contentTop<l.footer);
            for(bool ready:{true,false}) {
                view.player.ready=view.player.controllable=ready;bridge.publish(view);
                for(int page=0;page<int(iv::aurora::pages.size());++page) {
                    ImGui::NewFrame();iv::UiSmoke::draw(menu,page,scale,view);ImGui::Render();
                    assert(ImGui::GetDrawData()->TotalVtxCount>0);++frames;
                }
            }
        }
    }
    assert(bridge.drain().empty());
    // Mouse-driven switch and close: commands must still go through Bridge.
    io.DisplaySize={1920,1080};io.DeltaTime=1.f/60.f;
    view.player.ready=view.player.controllable=true;bridge.publish(view);
    const auto l=iv::aurora::dashboardLayout(io.DisplaySize.x,io.DisplaySize.y);
    auto frame=[&](int page) {ImGui::NewFrame();iv::UiSmoke::draw(menu,page,1.f,view);ImGui::Render();};
    frame(0); frame(0);
    io.AddMousePosEvent(l.x+l.left+50,l.y+l.contentTop+30); frame(0);
    io.AddMouseButtonEvent(0,true); frame(0);
    io.AddMouseButtonEvent(0,false); frame(0);
    auto commands=bridge.drain();
    assert(commands.size()==1&&commands[0].action==iv::Action::God&&!commands[0].enabled);
    io.AddMousePosEvent(l.x+l.w-30,l.y+27);frame(0);
    io.AddMouseButtonEvent(0,true);frame(0);
    io.AddMouseButtonEvent(0,false);frame(0);
    assert(!iv::UiSmoke::open(menu));
    assert(bridge.drain().empty());
    // Ctrl+K opens the page finder; typing and Enter choose the matching page.
    frame(0);frame(0);
    io.AddKeyEvent(ImGuiMod_Ctrl,true);io.AddKeyEvent(ImGuiKey_K,true);frame(0);
    io.AddKeyEvent(ImGuiKey_K,false);io.AddKeyEvent(ImGuiMod_Ctrl,false);frame(0);frame(0);
    io.AddInputCharactersUTF8("teleport");frame(0);
    io.AddKeyEvent(ImGuiKey_Enter,true);frame(0);
    assert(iv::UiSmoke::page(menu)==5);
    io.AddKeyEvent(ImGuiKey_Enter,false);frame(5);
    assert(bridge.drain().empty());
    // Online is an independent navigation group, discoverable without any provider.
    std::array<int,iv::aurora::pages.size()> pageCounts{};
    bool onlineGroup=false;
    for(const auto& group:iv::aurora::groups) {
        for(int i=0;i<group.count;++i) {
            const int id=group.ids[i];assert(id>=0&&id<int(pageCounts.size()));
            ++pageCounts[id];
        }
        if(std::string_view(group.name)=="ONLINE") {
            assert(group.count==1&&group.ids[0]==19);onlineGroup=true;
        }
    }
    assert(onlineGroup);
    for(auto count:pageCounts)assert(count==1);
    assert(std::string_view(iv::aurora::pages[19].label)=="Online");
    frame(0);frame(0);
    io.AddKeyEvent(ImGuiMod_Ctrl,true);io.AddKeyEvent(ImGuiKey_K,true);frame(0);
    io.AddKeyEvent(ImGuiKey_K,false);io.AddKeyEvent(ImGuiMod_Ctrl,false);frame(0);frame(0);
    io.AddInputCharactersUTF8("online");frame(0);
    io.AddKeyEvent(ImGuiKey_Enter,true);frame(0);
    assert(iv::UiSmoke::page(menu)==19);
    io.AddKeyEvent(ImGuiKey_Enter,false);frame(19);
    assert(bridge.drain().empty());
    // Render the actual Neons sub-tab (not only the first Workshop tab).
    auto neonBar=[]() -> ImGuiTabBar* {
        auto& pool=ImGui::GetCurrentContext()->TabBars;
        for(int i=0;i<pool.GetMapSize();++i) {
            auto* bar=pool.TryGetMapData(i);
            if(!bar||bar->CurrFrameVisible!=ImGui::GetFrameCount())continue;
            for(auto& item:bar->Tabs)
                if(std::string_view(ImGui::TabBarGetTabName(bar,&item))=="Neons") {
                    bar->NextSelectedTabId=item.ID;
                    return bar;
                }
        }
        return nullptr;
    };
    int neonFrames=0;
    for(const auto size:{ImVec2(1920,1080),ImVec2(1280,720),ImVec2(800,600),ImVec2(640,480),ImVec2(2560,1440)}) {
        io.DisplaySize=size;io.DeltaTime=1.f/60.f;
        for(float scale:{.8f,1.f,1.5f}) {
            auto drawNeonFrame=[&](){
                ImGui::NewFrame();iv::UiSmoke::draw(menu,11,scale,view);ImGui::Render();
                assert(ImGui::GetDrawData()->TotalVtxCount>0);
            };
            drawNeonFrame();
            auto* bar=neonBar();assert(bar);
            const auto neonId=bar->NextSelectedTabId;
            drawNeonFrame();
            bar=neonBar();assert(bar&&bar->SelectedTabId==neonId&&bar->VisibleTabId==neonId);
            ++neonFrames;
        }
    }
    assert(bridge.drain().empty());
    std::printf("PASS: %d actual Workshop/Neons sub-tab render checks.\n",neonFrames);
    ImGui::DestroyContext();
    std::printf("PASS: %d dashboard frames, all 21 pages, 5 sizes, 3 text scales and both live states; every icon loaded; switch, close Ctrl+K page search and dedicated Online navigation work.\n",frames);
}

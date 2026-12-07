#if defined(AURORA_INDEPENDENT_DLL)
#define AURORA_GAME_VERSION "0.3.4"
#else
#define AURORA_GAME_VERSION "0.3.1"
#endif
#include "dashboard.hpp"
#include <algorithm>
#include <cstdio>
#include <exception>
namespace aurora {
namespace {
constexpr ImU32 Bg=IM_COL32(16,16,24,255), Side=IM_COL32(21,21,31,255), Card=IM_COL32(28,28,41,255), Edge=IM_COL32(54,51,74,255), White=IM_COL32(245,241,255,255), Muted=IM_COL32(171,166,197,255), Green=IM_COL32(118,225,176,255);
constexpr const char* Pages[]={"Overview","Player","Vehicles","World","Lua & scripts","Settings"};
constexpr int Icons[]={0,2,3,9,17,18};
constexpr ImGuiWindowFlags Fixed=ImGuiWindowFlags_NoScrollbar|ImGuiWindowFlags_NoScrollWithMouse;
std::string name(const std::filesystem::path& p){auto s=p.u8string();return {s.begin(),s.end()};}
void line(ImDrawList* d,ImVec2 a,ImVec2 b,ImU32 c=Edge){d->AddLine(a,b,c);}
void text(ImDrawList* d,float x,float y,ImU32 c,const char* t,float size=18){d->AddText(ImGui::GetFont(),size,ImVec2(x,y),c,t);}
void card(ImDrawList* d,ImVec2 p,ImVec2 size,const char* title,const char* value,const char* note,ImU32 accent){
    d->AddRectFilled(p,{p.x+size.x,p.y+size.y},Card);d->AddRectFilled(p,{p.x+3,p.y+size.y},accent);
    d->PushClipRect({p.x+12,p.y},{p.x+size.x-12,p.y+size.y},true);
    text(d,p.x+18,p.y+16,Muted,title,16);text(d,p.x+18,p.y+47,White,value,24);text(d,p.x+18,p.y+88,Muted,note,16);d->PopClipRect();
}
class Port final:public UiPort {
    Dx12& graphics_;const std::filesystem::path& assets_;int id_=0;
    struct Id{Id(int i){ImGui::PushID(i);}~Id(){ImGui::PopID();}};
public:
    Port(Dx12& g,const std::filesystem::path& a):graphics_(g),assets_(a){}
    void text(const char* s) override {ImGui::TextUnformatted(s);}
    bool button(const char* s) override {Id id(id_++);return ImGui::Button(s);}
    bool checkbox(const char* s,bool v) override {Id id(id_++);ImGui::Checkbox(s,&v);return v;}
    float slider(const char* s,float v,float lo,float hi) override {Id id(id_++);ImGui::SliderFloat(s,&v,lo,hi,"%.2f");return v;}
    bool image(const char* file,float w,float h) override {try{auto tex=graphics_.image(assets_,std::filesystem::u8path(file));ImGui::Image(tex,{w,h});return true;}catch(const std::exception&){return false;}}
};
}
Dashboard::Dashboard(Dx12& graphics,Scripts* scripts,std::filesystem::path assets,bool in_game):graphics_(graphics),assets_(std::move(assets)),scripts_(scripts),in_game_(in_game){visible_=!in_game_;try{atlas_=graphics_.image(assets_,L"sidebar.png");}catch(const std::exception& e){asset_error_=e.what();}}
void Dashboard::draw(){
    if(scripts_)scripts_->tick();
    if(ImGui::IsKeyPressed(ImGuiKey_F7,false))visible_=!visible_;
    if(!visible_ && in_game_)return;
    if(!visible_){ImGui::SetNextWindowPos({24,24},ImGuiCond_Always);ImGui::SetNextWindowSize({300,90},ImGuiCond_Always);ImGui::Begin("Aurora hidden",nullptr,ImGuiWindowFlags_NoDecoration|ImGuiWindowFlags_NoSavedSettings);ImGui::TextUnformatted("AuroraVI is running");if(ImGui::Button("Open Aurora [F7]"))visible_=true;ImGui::End();return;}
    const ImU32 accent=purple_?IM_COL32(144,99,232,255):IM_COL32(44,202,215,255);
    const ImU32 selected=purple_?IM_COL32(57,39,89,255):IM_COL32(24,61,72,255);
    ImGuiStyle& style=ImGui::GetStyle();style.WindowRounding=0;style.ChildRounding=0;style.FrameRounding=4;style.WindowBorderSize=0;style.WindowPadding={0,0};style.ItemSpacing={8,8};
    style.Colors[ImGuiCol_WindowBg]=ImGui::ColorConvertU32ToFloat4(Bg);style.Colors[ImGuiCol_ChildBg]={0,0,0,0};style.Colors[ImGuiCol_Text]=ImGui::ColorConvertU32ToFloat4(White);style.Colors[ImGuiCol_TextDisabled]=ImGui::ColorConvertU32ToFloat4(Muted);style.Colors[ImGuiCol_Button]=ImGui::ColorConvertU32ToFloat4(Card);style.Colors[ImGuiCol_ButtonHovered]=ImGui::ColorConvertU32ToFloat4(selected);style.Colors[ImGuiCol_ButtonActive]=ImGui::ColorConvertU32ToFloat4(accent);style.Colors[ImGuiCol_CheckMark]=ImGui::ColorConvertU32ToFloat4(accent);style.Colors[ImGuiCol_SliderGrab]=style.Colors[ImGuiCol_CheckMark];style.Colors[ImGuiCol_FrameBg]=ImGui::ColorConvertU32ToFloat4(Card);
    ImVec2 screen=ImGui::GetIO().DisplaySize;float w=std::max(1.0f,std::min(1240.0f,screen.x-48)),h=std::max(1.0f,std::min(760.0f,screen.y-48));
    float side=std::min(240.0f,w*0.27f);
    ImGui::SetNextWindowPos({screen.x-w-24,std::max(24.0f,(screen.y-h)*0.5f)},ImGuiCond_Always);ImGui::SetNextWindowSize({w,h},ImGuiCond_Always);
    ImGui::Begin("AuroraVI###native",nullptr,ImGuiWindowFlags_NoDecoration|ImGuiWindowFlags_NoMove|ImGuiWindowFlags_NoSavedSettings|Fixed);
    auto p=ImGui::GetWindowPos();auto d=ImGui::GetWindowDrawList();
    d->AddRectFilled({p.x,p.y+4},{p.x+side,p.y+h},Side);d->AddRectFilled(p,{p.x+w,p.y+4},accent);line(d,{p.x+side,p.y+4},{p.x+side,p.y+h});
    text(d,p.x+24,p.y+26,White,"A U R O R A",23);text(d,p.x+24,p.y+58,accent,in_game_?"VI / IN-GAME":"VI / FOUNDATION",16);line(d,{p.x+20,p.y+92},{p.x+side-20,p.y+92});text(d,p.x+24,p.y+110,Muted,"NAVIGATION",15);
    ImGui::SetCursorPos({12,140});ImGui::BeginChild("navigation",{side-24,std::max(40.0f,h-230)},ImGuiChildFlags_None,ImGuiWindowFlags_NoBackground);
    for(int i=0;i<6;i++){
        ImGui::PushID(i);float row_w=ImGui::GetContentRegionAvail().x;auto a=ImGui::GetCursorScreenPos();bool hit=ImGui::InvisibleButton("nav",{row_w,44});auto* dl=ImGui::GetWindowDrawList();
        if(page_==i||ImGui::IsItemHovered()){dl->AddRectFilled(a,{a.x+row_w,a.y+44},selected);if(page_==i)dl->AddRectFilled(a,{a.x+3,a.y+44},accent);}
        if(atlas_){int n=Icons[i];float u=(n%5)/5.0f,v=(n/5)/4.0f;dl->AddImage(atlas_,{a.x+13,a.y+11},{a.x+35,a.y+33},{u,v},{u+0.2f,v+0.25f});}
        text(dl,a.x+46,a.y+11,page_==i?White:Muted,Pages[i],18);if(hit)page_=i;ImGui::PopID();
    }
    ImGui::EndChild();text(d,p.x+24,p.y+h-62,Muted,"C++20 / DIRECTX 12",15);text(d,p.x+24,p.y+h-39,accent,in_game_?(scripts_?"Lua 5.4 / " AURORA_GAME_VERSION:"Menu test / " AURORA_GAME_VERSION):"Lua 5.4 / 0.1.0",16);
    float cx=side+30,cw=std::max(1.0f,w-cx-30);
    text(d,p.x+cx,p.y+27,White,Pages[page_],25);text(d,p.x+cx,p.y+61,Muted,in_game_?"AuroraVI / in-game graphics host":"AuroraVI / independent development preview",16);
    ImGui::SetCursorPos({w-56,16});if(ImGui::Button("X###hide",{32,30}))visible_=false;
    if(ImGui::IsItemHovered())ImGui::SetTooltip("Hide dashboard (F7)");
    line(d,{p.x+cx,p.y+96},{p.x+w-30,p.y+96});
    ImGui::SetCursorPos({cx,116});
    // Only this child owns content scrolling. Cards are plain draw-list items.
    ImGui::PushID(page_);ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding,{8,8});ImGui::BeginChild("content",{cw,std::max(40.0f,h-184)},ImGuiChildFlags_None,ImGuiWindowFlags_NoBackground);ImGui::PopStyleVar();
    if(page_==0){
        auto a=ImGui::GetCursorScreenPos();float width=ImGui::GetContentRegionAvail().x,gap=16,card_w=std::max(1.0f,(width-gap)*0.5f);float ch=126;
        const auto sec=std::chrono::duration_cast<std::chrono::seconds>(std::chrono::steady_clock::now()-start_).count();char elapsed[40],running[32];std::snprintf(elapsed,sizeof(elapsed),"%02lld:%02lld:%02lld",static_cast<long long>(sec/3600),static_cast<long long>(sec/60%60),static_cast<long long>(sec%60));std::snprintf(running,sizeof(running),"%zu loaded",scripts_?scripts_->running_count():0);
        auto* dl=ImGui::GetWindowDrawList();card(dl,a,{card_w,ch},"LUA RUNTIME",scripts_?"READY":"DISABLED",scripts_?"Embedded Lua 5.4":"Menu-only test",scripts_?Green:Muted);card(dl,{a.x+card_w+gap,a.y},{card_w,ch},"RENDERER","DIRECTX 12","Native GPU rendering",accent);card(dl,{a.x,a.y+ch+gap},{card_w,ch},"SESSION UPTIME",elapsed,in_game_?"Game overlay":"Standalone preview",accent);card(dl,{a.x+card_w+gap,a.y+ch+gap},{card_w,ch},"SCRIPTS",running,"Load from Lua & scripts",accent);ImGui::Dummy({width,ch*2+gap});ImGui::Spacing();ImGui::TextDisabled("Fresh foundation. No gameplay features are installed.");
    }else if(page_==4 && !scripts_){
        ImGui::TextDisabled("Lua disabled in menu-only diagnostic mode.");
    }else if(page_==4){
        ImGui::TextUnformatted("Local scripts");ImGui::TextDisabled("Only scripts you explicitly load will run.");
        auto entries=scripts_->entries();
        for(auto& e:entries){auto n=name(e.file);ImGui::PushID(n.c_str());auto label=n+"  ["+e.status+"]###script";if(ImGui::Selectable(label.c_str(),selected_==e.file,ImGuiSelectableFlags_None,{0,28}))selected_=e.file;ImGui::PopID();}
        if(entries.empty())ImGui::TextDisabled("No .lua files in scripts/.");
        if(!selected_.empty()) {ImGui::Text("Selected: %s",name(selected_).c_str());if(ImGui::Button("Load"))scripts_->load(selected_);ImGui::SameLine();if(ImGui::Button("Unload"))scripts_->unload(selected_);ImGui::SameLine();if(ImGui::Button("Reload")){scripts_->unload(selected_);scripts_->load(selected_);}ImGui::Separator();Port port(graphics_,assets_);ImGui::PushID("script_controls");scripts_->draw(selected_,port);ImGui::PopID();}
        ImGui::Spacing();ImGui::Separator();ImGui::TextUnformatted("Runtime log");if(ImGui::Button("Clear log"))scripts_->clear_logs();for(auto& s:scripts_->logs())ImGui::TextWrapped("%s",s.c_str());
    }else if(page_==5){ImGui::TextUnformatted("Appearance");ImGui::Checkbox("Purple accent",&purple_);ImGui::Spacing();ImGui::TextUnformatted("Local assets");ImGui::TextDisabled("Replace assets/sidebar.png to customise navigation icons.");if(!asset_error_.empty())ImGui::TextWrapped("Asset: %s",asset_error_.c_str());if(atlas_)ImGui::Image(atlas_,{320,256});}
    else {ImGui::TextDisabled("This workspace is intentionally empty.");ImGui::Spacing();ImGui::TextUnformatted("No inherited menu entries. No game backend connected.");}
    ImGui::EndChild();ImGui::PopID();line(d,{p.x+cx,p.y+h-54},{p.x+w-30,p.y+h-54});text(d,p.x+cx,p.y+h-35,Muted,"F7  Show / hide   |   Mouse navigation",15);ImGui::End();
}
}

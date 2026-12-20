#include "ui/menu.hpp"
#include "ui/theme.hpp"
#include <imgui.h>
#include <algorithm>
namespace iv {
void Menu::drawLuaPage() {
    aurora::section("Lua 5.4 | Local scripts");
    if(!lua_){ImGui::TextDisabled("Script service unavailable.");return;}
    const auto v=lua_->view();
    ImGui::TextWrapped("%s",v.directory.c_str());
    ImGui::TextWrapped("%s",v.status.c_str());
    auto request=[&](LuaAction action,const std::string& name={}){
        if(!lua_->submit({action,name}))uiNotice_="Lua request queue full.";
    };
    if(ImGui::Button("Rescan scripts"))request(LuaAction::Scan);
    ImGui::SameLine();if(ImGui::Button("Stop all"))request(LuaAction::StopAll);
    if(ImGui::BeginListBox("##script-list",{-1,ImGui::GetTextLineHeightWithSpacing()*6})) {
        for(const auto& e:v.entries) {
            ImGui::PushID(e.name.c_str());
            if(ImGui::Selectable(e.name.c_str(),selectedScript_==e.name))selectedScript_=e.name;
            if(ImGui::IsItemHovered())ImGui::SetTooltip("%s",e.status.c_str());
            ImGui::PopID();
        }ImGui::EndListBox();
    }
    auto e=std::find_if(v.entries.begin(),v.entries.end(),[&](auto& x){return x.name==selectedScript_;});
    if(e!=v.entries.end()) {
        ImGui::TextWrapped("%s: %s",e->name.c_str(),e->status.c_str());
        ImGui::BeginDisabled(e->running);
        if(ImGui::Button("Start selected"))request(LuaAction::Start,e->name);
        ImGui::EndDisabled();ImGui::SameLine();
        if(ImGui::Button("Reload"))request(LuaAction::Reload,e->name);
        ImGui::SameLine();ImGui::BeginDisabled(!e->running);
        if(ImGui::Button("Stop"))request(LuaAction::Stop,e->name);
        ImGui::EndDisabled();
    }
    aurora::section("Script messages");
    ImGui::BeginChild("##lua-log",{0,150},ImGuiChildFlags_Borders);
    for(const auto& line:v.messages)ImGui::TextWrapped("%s",line.c_str());
    ImGui::EndChild();
    ImGui::TextWrapped("Copy trusted .lua files into the script folder, click Rescan, then Start. Scripts run on the game script thread; actions use the existing trainer queue. See LUA_API.md.");
}
}

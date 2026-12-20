#pragma once
#include <imgui.h>
#include <algorithm>
#include <cstddef>
#include "ui/navigation.hpp"

namespace iv::aurora {
inline constexpr ImU32 bg=IM_COL32(17,12,26,255), side=IM_COL32(20,13,32,255),
    card=IM_COL32(30,23,40,255), edge=IM_COL32(60,45,76,255),
    white=IM_COL32(245,241,255,255), muted=IM_COL32(177,170,199,255),
    green=IM_COL32(118,225,176,255), violet=IM_COL32(198,53,224,255),
    selected=IM_COL32(80,36,116,255), pink=IM_COL32(245,169,184,255),
    blue=IM_COL32(91,206,250,255);
inline ImVec4 rgba(ImU32 c) { return ImGui::ColorConvertU32ToFloat4(c); }
inline ImVec4 accent() { return rgba(violet); }
inline ImU32 tint(ImU32 c) { return ImGui::GetColorU32(rgba(c)); }
inline void applyTheme() {
    auto& s=ImGui::GetStyle();
    s.WindowRounding=12.f; s.ChildRounding=10.f; s.FrameRounding=7.f;
    s.PopupRounding=9.f; s.ScrollbarRounding=6.f; s.GrabRounding=6.f;
    s.TabRounding=7.f; s.WindowBorderSize=1.f; s.ChildBorderSize=1.f;
    s.FrameBorderSize=0.f; s.WindowPadding=ImVec2(12,10);
    s.ItemSpacing=ImVec2(10,8); s.FramePadding=ImVec2(10,7);
    s.ScrollbarSize=10.f;
    auto* c=s.Colors;
    c[ImGuiCol_Text]=rgba(white);
    c[ImGuiCol_TextDisabled]=rgba(muted);
    c[ImGuiCol_WindowBg]=rgba(bg);
    c[ImGuiCol_ChildBg]=rgba(side);
    c[ImGuiCol_PopupBg]=rgba(card);
    c[ImGuiCol_Border]=rgba(edge);
    c[ImGuiCol_TitleBg]=rgba(side);
    c[ImGuiCol_TitleBgActive]=rgba(selected);
    c[ImGuiCol_TitleBgCollapsed]=rgba(side);
    c[ImGuiCol_FrameBg]=rgba(card);
    c[ImGuiCol_FrameBgHovered]=rgba(IM_COL32(48,34,65,255));
    c[ImGuiCol_FrameBgActive]=rgba(selected);
    c[ImGuiCol_Button]=rgba(IM_COL32(67,33,91,255));
    c[ImGuiCol_ButtonHovered]=rgba(IM_COL32(103,48,143,255));
    c[ImGuiCol_ButtonActive]=rgba(IM_COL32(135,51,170,255));
    c[ImGuiCol_Header]=rgba(selected);
    c[ImGuiCol_HeaderHovered]=rgba(IM_COL32(61,32,88,255));
    c[ImGuiCol_HeaderActive]=c[ImGuiCol_ButtonActive];
    c[ImGuiCol_CheckMark]=accent();
    c[ImGuiCol_SliderGrab]=accent();
    c[ImGuiCol_SliderGrabActive]=rgba(pink);
    c[ImGuiCol_Separator]=c[ImGuiCol_Border];
    c[ImGuiCol_SeparatorHovered]=c[ImGuiCol_HeaderHovered];
    c[ImGuiCol_SeparatorActive]=accent();
    c[ImGuiCol_ScrollbarBg]=rgba(side);
    c[ImGuiCol_ScrollbarGrab]=rgba(edge);
    c[ImGuiCol_ScrollbarGrabHovered]=c[ImGuiCol_ButtonHovered];
    c[ImGuiCol_ScrollbarGrabActive]=c[ImGuiCol_ButtonActive];
    c[ImGuiCol_Tab]=rgba(card);
    c[ImGuiCol_TabHovered]=c[ImGuiCol_HeaderHovered];
    c[ImGuiCol_TabSelected]=c[ImGuiCol_Header];
    c[ImGuiCol_TabSelectedOverline]=accent();
    c[ImGuiCol_TabDimmed]=c[ImGuiCol_WindowBg];
    c[ImGuiCol_TabDimmedSelected]=c[ImGuiCol_FrameBg];
    c[ImGuiCol_TabDimmedSelectedOverline]=c[ImGuiCol_Border];
    c[ImGuiCol_TextSelectedBg]=rgba(IM_COL32(122,49,169,132));
    c[ImGuiCol_NavHighlight]=rgba(pink);
    c[ImGuiCol_TableHeaderBg]=c[ImGuiCol_FrameBg];
    c[ImGuiCol_TableBorderStrong]=c[ImGuiCol_Border];
    c[ImGuiCol_TableBorderLight]=rgba(card);
    c[ImGuiCol_TableRowBgAlt]=rgba(IM_COL32(40,25,60,95));
}
inline void mergeIcons(ImGuiIO& io, const unsigned char* bytes, std::size_t size) {
    ImFontConfig cfg{};
    cfg.MergeMode=true; cfg.PixelSnapH=true; cfg.FontDataOwnedByAtlas=false; cfg.GlyphMinAdvanceX=17.f;
    static const ImWchar ranges[]={0xe000,0xf8ff,0};
    io.Fonts->AddFontFromMemoryTTF(const_cast<unsigned char*>(bytes),static_cast<int>(size),17.f,&cfg,ranges);
}
inline const char* glyph(const Page& p) {
    return ImGui::GetFont()->FindGlyphNoFallback(static_cast<ImWchar>(p.code))?p.icon:p.fallback;
}
// Selectable participates in keyboard navigation; the drawing is visual only.
inline bool switchRow(const char* label,bool* value) {
    const float width=std::max(1.f,ImGui::GetContentRegionAvail().x);
    const float switchW=42.f, switchH=22.f, labelW=std::max(1.f,width-switchW-32.f);
    const float height=std::max(40.f,ImGui::CalcTextSize(label,nullptr,false,labelW).y+16.f);
    ImGui::PushID(label);
    const bool pressed=ImGui::Selectable("##switch",false,ImGuiSelectableFlags_None,ImVec2(width,height));
    if(pressed) *value=!*value;
    auto* d=ImGui::GetWindowDrawList();
    auto a=ImGui::GetItemRectMin(), b=ImGui::GetItemRectMax();
    // Selectable extends into spacing; inset to keep adjacent cards separate.
    a.x+=2; b.x-=2; a.y+=3; b.y-=3;
    d->AddRectFilled(a,b,tint(ImGui::IsItemHovered()?IM_COL32(47,31,61,255):card),8.f);
    d->AddRect(a,b,tint(ImGui::IsItemFocused()?pink:edge),8.f);
    float textH=ImGui::CalcTextSize(label,nullptr,false,labelW).y;
    d->AddText(ImGui::GetFont(),ImGui::GetFontSize(),{a.x+12,(a.y+b.y-textH)*.5f},ImGui::GetColorU32(ImGuiCol_Text),label,nullptr,labelW);
    const float x=b.x-switchW-12, y=(a.y+b.y-switchH)*.5f;
    d->AddRectFilled({x,y},{x+switchW,y+switchH},tint(*value?violet:edge),switchH*.5f);
    d->AddCircleFilled({x+(*value?switchW-11.f:11.f),y+11.f},8.f,tint(white));
    ImGui::PopID();
    return pressed;
}
inline void section(const char* title) {
    const auto p=ImGui::GetCursorScreenPos();
    const float width=ImGui::GetContentRegionAvail().x;
    const float h=ImGui::GetTextLineHeight()+10.f;
    auto* d=ImGui::GetWindowDrawList();
    d->AddRectFilled({p.x,p.y+3},{p.x+3,p.y+h-4},tint(violet),2.f);
    d->AddText({p.x+12,p.y+5},tint(white),title);
    const float end=p.x+22+ImGui::CalcTextSize(title).x;
    if(end<p.x+width) d->AddLine({end,p.y+h*.5f},{p.x+width,p.y+h*.5f},tint(edge));
    ImGui::Dummy({std::max(1.f,width),h});
}
}

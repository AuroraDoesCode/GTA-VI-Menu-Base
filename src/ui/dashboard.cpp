#include "games/gta_vi/features/inventory/consumables.hpp"
#include <fstream>
#include "games/gta_vi/catalogues/appearance_reference.hpp"
#include "games/common/gta_v_player_features.hpp"
#include "games/common/gta_v_outfit_library.hpp"
#define AURORA_GAME_VERSION "0.6.1"
#include "ui/dashboard.hpp"
#include "core/feature_feedback.hpp"
#include "games/rdr2/backend.hpp"
#include "games/gta_v_enhanced/features/live_controls.hpp"
#include "games/gta_v_enhanced/features/vehicle/model_catalog.hpp"
#include "games/gta_v_enhanced/features/vehicle/model_metadata.hpp"
#include "games/common/gta_v_vehicle_features.hpp"
#include "games/gta_v_enhanced/features/player/activity_catalog.hpp"
#include "ui/capability_report.hpp"
#include "games/gta_vi/ui/vehicle_controls.hpp"
#include "games/gta_vi/ui/maintenance.hpp"
#include "games/gta_vi/features/vehicle/tuning_metadata.hpp"
#include "ui/composition_layout.hpp"
#include "ui/notification_layout.hpp"
#include "games/gta_vi/catalogues/vehicle_models.hpp"
#include "games/gta_vi/catalogues/stat_names.hpp"
#include "games/gta_vi/natives/stat_actions.hpp"
#include "games/gta_vi/natives/vehicle_actions.hpp"
#include "games/gta_vi/natives/player_actions.hpp"
#include <algorithm>
#include <charconv>
#include <iterator>
#include <cctype>
#include <string>
#include <cmath>
#include <cfloat>
#include "ui/dashboard_layout.hpp"
#include "ui/quick_navigation.hpp"
#include "ui/page_navigation.hpp"
#include "games/gta_vi/catalogues/reference_browser.hpp"
#include "games/gta_vi/catalogues/character_models.hpp"
#include "games/gta_vi/catalogues/ped_catalogue.hpp"
#include "games/gta_vi/features/weapons/display_names.hpp"
#include <cstdio>
#include <exception>
#include <cstring>
#include <fstream>
namespace aurora {
namespace {
constexpr ImU32 Bg = IM_COL32(17, 12, 26, 255), Side = IM_COL32(20, 13, 32, 255),
                Card = IM_COL32(30, 23, 40, 255), Edge = IM_COL32(60, 45, 76, 255),
                White = IM_COL32(245, 241, 255, 255), Muted = IM_COL32(177, 170, 199, 255),
                Green = IM_COL32(118, 225, 176, 255);
constexpr ImGuiWindowFlags Fixed = ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse;
std::string name(const std::filesystem::path& p) {
    auto s = p.u8string();
    return {s.begin(), s.end()};
}
void line(ImDrawList* d, ImVec2 a, ImVec2 b, ImU32 c = Edge) {

    d->AddLine({std::floor(a.x) + .5f, std::floor(a.y) + .5f},
               {std::floor(b.x) + .5f, std::floor(b.y) + .5f}, c);
}
void text(ImDrawList* d, float x, float y, ImU32 c, const char* t, float size = 18) {
    d->AddText(ImGui::GetFont(), size, ImVec2(x, y), c, t);
}

thread_local float glow_strength = 1.f;
ImU32 glow_color(ImU32 color, unsigned alpha) {
    alpha = static_cast<unsigned>(std::clamp(alpha * glow_strength, 0.f, 255.f));
    return (color & ~IM_COL32_A_MASK) | (alpha << IM_COL32_A_SHIFT);
}
void glowing_text(ImDrawList* d, float x, float y, ImU32 color, const char* label, float size) {
    for (float radius : {3.f, 1.5f}) {
        for (ImVec2 offset : {ImVec2{-radius, 0}, ImVec2{radius, 0}, ImVec2{0, -radius}, ImVec2{0, radius}})
            text(d, x + offset.x, y + offset.y, glow_color(color, radius > 2.f ? 13 : 24), label, size);
    }
    text(d, x, y, color, label, size);
}
void glowing_slash(ImDrawList* d, ImVec2 a, ImVec2 b, ImU32 color) {
    d->AddLine(a, b, glow_color(color, 18), 9.f);
    d->AddLine(a, b, glow_color(color, 40), 5.5f);
    d->AddLine(a, b, color, 2.5f);
}
void glowing_icon(ImDrawList* d, ImTextureID atlas, ImVec2 a, float size, ImVec2 uv0, ImVec2 uv1, bool active) {
    const ImU32 tint = active ? IM_COL32(245, 185, 255, 255) : IM_COL32(184, 126, 242, 255);
    for (float radius : {3.f, 1.5f}) {
        for (ImVec2 offset : {ImVec2{-radius, 0}, ImVec2{radius, 0}, ImVec2{0, -radius}, ImVec2{0, radius}}) {
            ImVec2 pos{a.x + offset.x, a.y + offset.y};
            d->AddImage(atlas, pos, {pos.x + size, pos.y + size}, uv0, uv1,
                        glow_color(tint, active ? (radius > 2.f ? 26 : 45) : (radius > 2.f ? 7 : 15)));
        }
    }
    d->AddImage(atlas, a, {a.x + size, a.y + size}, uv0, uv1);
}
void card(ImDrawList* d, ImVec2 p, ImVec2 size, const char* title, const char* value, const char* note,
          ImU32 accent) {
    const ImVec2 end{p.x + size.x, p.y + size.y};
    d->AddRectFilled(p, end, Card, 8);
    d->AddRect(p, end, Edge, 8);
    const float inset = 12.f;
    const float left = p.x + inset;

    d->AddRectFilled({left, p.y + inset}, {left + 3, end.y - inset}, accent, 1.5f);
    d->PushClipRect({left + 9, p.y}, {end.x - inset, end.y}, true);
    text(d, left + 11, p.y + 13, Muted, title, 15);
    text(d, left + 11, p.y + 35, White, value, 23);
    text(d, left + 11, p.y + 62, Muted, note, 15);
    d->PopClipRect();
}

void section(const char* title, const char* subtitle = nullptr) {
    ImGui::Spacing();
    const auto pos = ImGui::GetCursorScreenPos();
    const float width = ImGui::GetContentRegionAvail().x;
    const float height = ImGui::GetTextLineHeight() + 12;
    auto* dl = ImGui::GetWindowDrawList();
    const auto accent = ImGui::GetColorU32(ImGuiCol_CheckMark);
    dl->AddRectFilled({pos.x, pos.y + 6}, {pos.x + 3, pos.y + height - 6}, accent, 1.5f);
    dl->AddText({pos.x + 11, pos.y + 6}, ImGui::GetColorU32(ImGuiCol_Text), title);
    dl->AddLine({pos.x, pos.y + height}, {pos.x + width, pos.y + height}, Edge);
    ImGui::Dummy({width, height});
    if (subtitle) {
        ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
        ImGui::TextWrapped("%s", subtitle);
        ImGui::PopStyleColor();
    }
}
void note(const char* value) {
    ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
    ImGui::TextWrapped("%s", value);
    ImGui::PopStyleColor();
}
void toggle_row(const char* id, const char* label, const char* description, bool value, bool enabled,
                auto&& callback) {
    ImGui::PushID(id);
    ImGui::BeginDisabled(!enabled);

    const float width = std::max(1.f, ImGui::GetContentRegionAvail().x);
    auto* font = ImGui::GetFont();
    const float font_size = ImGui::GetFontSize();
    const float description_size = std::max(12.f, font_size * 0.85f);
    const float wrap = std::max(1.f, width - 76.f);
    const float label_height = font->CalcTextSizeA(font_size, FLT_MAX, wrap, label).y;
    const float description_height = description && *description
        ? font->CalcTextSizeA(description_size, FLT_MAX, wrap, description).y : 0.f;
    const float height = std::max(40.f, 14.f + label_height +
        (description_height > 0.f ? description_height + 3.f : 0.f));
    const auto a = ImGui::GetCursorScreenPos();
    const bool hit = ImGui::InvisibleButton("switch", {width, height});
    auto* d = ImGui::GetWindowDrawList();
    const ImU32 fg = ImGui::GetColorU32(ImGuiCol_Text), muted = ImGui::GetColorU32(ImGuiCol_TextDisabled);
    d->AddRectFilled(a, {a.x + width, a.y + height},
                     ImGui::GetColorU32(ImGui::IsItemHovered() ? ImGuiCol_ButtonHovered : ImGuiCol_FrameBg),
                     6);
    d->AddRect(a, {a.x + width, a.y + height}, Edge, 6);
    const float sw = 42, sh = 22, sx = a.x + width - sw - 12, sy = a.y + (height - sh) * 0.5f;
    d->AddRectFilled({sx, sy}, {sx + sw, sy + sh},
                     value ? ImGui::GetColorU32(ImGuiCol_CheckMark) : IM_COL32(73, 69, 91, 255), sh * 0.5f);
    d->AddCircleFilled({sx + (value ? sw - 11 : 11), sy + 11}, 8, fg);
    d->PushClipRect({a.x + 10, a.y}, {sx - 8, a.y + height}, true);
    d->AddText(font, font_size, {a.x + 12, a.y + 7}, fg, label, nullptr, wrap);
    if (description_height > 0.f)
        d->AddText(font, description_size, {a.x + 12, a.y + 10 + label_height},
                   muted, description, nullptr, wrap);
    d->PopClipRect();
    if (hit && enabled)
        callback(!value);
    ImGui::EndDisabled();
    ImGui::PopID();
}
void status_line(const char* status, bool ready) {
    ImGui::TextColored(ImGui::ColorConvertU32ToFloat4(ready ? Green : Muted), "%s",
                       ready ? "READY" : "WAITING");
    ImGui::SameLine();
    ImGui::TextWrapped("%s", status);
}
const char* game_state_label(bool ready) noexcept {
    return ready ? "Player ready" : "Waiting for player";
}
void game_state_line(const char* diagnostic, bool ready) {
    const char* label = ready && diagnostic && std::string_view(diagnostic) == "Player ready (read-only)"
        ? diagnostic : game_state_label(ready);
    ImGui::TextColored(ImGui::ColorConvertU32ToFloat4(ready ? Green : Muted), "%s", label);
    if (diagnostic && *diagnostic && std::string_view(diagnostic) != label) ImGui::TextWrapped("%s", diagnostic);
}
void pair_buttons(const char* id, const char* first, const char* second, auto&& a, auto&& b) {
    ImGui::PushID(id);
    const float w = ImGui::GetContentRegionAvail().x;
    const float half = std::max(1.f, (w - ImGui::GetStyle().ItemSpacing.x) * 0.5f);
    if (ImGui::Button(first, {half, 0}))
        a();
    ImGui::SameLine();
    if (ImGui::Button(second, {half, 0}))
        b();
    ImGui::PopID();
}
void metric_pair(const char* a, const char* av, const char* b, const char* bv, ImU32 accent) {
    const float width = std::max(1.f, ImGui::GetContentRegionAvail().x), gap = 10.f;
    const bool stacked = width < 310.f;
    const float card_width = stacked ? width : std::max(1.f, (width - gap) * 0.5f);
    const float wrap = std::max(1.f, card_width - 24.f);
    auto* font = ImGui::GetFont();
    const float label_size = 14.f, value_size = 20.f;
    const auto label_h = [&](const char* label) {
        return font->CalcTextSizeA(label_size, FLT_MAX, wrap, label).y;
    };
    const auto value_h = [&](const char* value) {
        return font->CalcTextSizeA(value_size, FLT_MAX, wrap, value).y;
    };
    const float height = std::max(54.f, 22.f + std::max(label_h(a), label_h(b)) +
        std::max(value_h(av), value_h(bv)));
    const auto p = ImGui::GetCursorScreenPos();
    auto* d = ImGui::GetWindowDrawList();
    const auto draw = [&](ImVec2 q, const char* label, const char* value) {
        d->AddRectFilled(q, {q.x + card_width, q.y + height}, Card, 7);
        d->AddRect(q, {q.x + card_width, q.y + height}, Edge, 7);
        d->PushClipRect({q.x + 8, q.y}, {q.x + card_width - 8, q.y + height}, true);
        d->AddText(font, label_size, {q.x + 12, q.y + 7}, Muted, label, nullptr, wrap);
        d->AddText(font, value_size, {q.x + 12, q.y + 11 + label_h(label)}, accent, value, nullptr, wrap);
        d->PopClipRect();
    };
    draw(p, a, av);
    draw(stacked ? ImVec2{p.x, p.y + height + gap} : ImVec2{p.x + card_width + gap, p.y}, b, bv);
    ImGui::Dummy({width, stacked ? 2.f * height + gap : height});
}
void tab_row(const char* id, const char* const* labels, int count, int& active) {
    ImGui::PushID(id);
    const float gap = ImGui::GetStyle().ItemSpacing.x;
    const float available = ImGui::GetContentRegionAvail().x;
    float required = gap * (count - 1);
    for (int i = 0; i < count; ++i)
        required += ImGui::CalcTextSize(labels[i]).x + 2 * ImGui::GetStyle().FramePadding.x;
    float max_label = 0.f;
    for (int i = 0; i < count; ++i)
        max_label = std::max(max_label, ImGui::CalcTextSize(labels[i]).x + 2 * ImGui::GetStyle().FramePadding.x);
    const bool stacked = required > available || max_label * count + gap * (count - 1) > available;
    const float w = stacked ? std::max(1.f, available) :
        std::max(1.f, (available - gap * (count - 1)) / count);
    for (int i = 0; i < count; ++i) {
        if (i && !stacked)
            ImGui::SameLine();
        ImGui::PushID(i);
        if (active == i) {
            ImGui::PushStyleColor(ImGuiCol_Button, ImGui::GetStyleColorVec4(ImGuiCol_CheckMark));
            ImGui::PushStyleColor(ImGuiCol_Text, ImGui::ColorConvertU32ToFloat4(Bg));
        }
        const bool pressed = ImGui::Button(labels[i], {w, 32});
        if (active == i)
            ImGui::PopStyleColor(2);
        if (pressed)
            active = i;
        ImGui::PopID();
    }
    ImGui::PopID();
}
void panels(const char* id, auto&& left, auto&& right) {
    if (ImGui::GetContentRegionAvail().x < 620.f) {
        left();
        right();
        return;
    }
    ImGui::PushStyleVar(ImGuiStyleVar_CellPadding, {7.f, 2.f});
    if (ImGui::BeginTable(id, 2, ImGuiTableFlags_SizingStretchSame | ImGuiTableFlags_NoPadOuterX)) {
        ImGui::TableNextColumn();
        left();
        ImGui::TableNextColumn();
        right();
        ImGui::EndTable();
    }
    ImGui::PopStyleVar();
}
void stepper(const char* id, const char* label, float& value, float min, float max, float step,
             const char* fmt) {
    ImGui::PushID(id);
    ImGui::TextUnformatted(label);
    const float gap = ImGui::GetStyle().ItemSpacing.x;
    const float button = ImGui::GetFrameHeight();
    const float w = std::max(1.f, ImGui::GetContentRegionAvail().x - 2 * (button + gap));
    if (ImGui::Button("-", {button, 0}))
        value = std::clamp(value - step, min, max);
    ImGui::SameLine();
    ImGui::SetNextItemWidth(w);
    ImGui::SliderFloat("##value", &value, min, max, fmt, ImGuiSliderFlags_AlwaysClamp);
    ImGui::SameLine();
    if (ImGui::Button("+", {button, 0}))
        value = std::clamp(value + step, min, max);
    ImGui::PopID();
}
class Port final : public UiPort {
    Dx12& graphics_;
    const std::filesystem::path& assets_;
    int id_ = 0;
    bool stable_ids_ = false;
    int widget_id() { return stable_ids_ ? -1 : id_++; }
    struct Id {
        Id(int i) {
            ImGui::PushID(i);
        }
        ~Id() {
            ImGui::PopID();
        }
    };

  public:
    Port(Dx12& g, const std::filesystem::path& a) : graphics_(g), assets_(a) {}
    void stable_ids(bool enabled) override { stable_ids_ = enabled; }
    void text(const char* s) override {
        ImGui::TextUnformatted(s);
    }
    void heading(const char* s) override {
        if (ImGui::GetContentRegionAvail().x > 30.f) section(s);
        else ImGui::TextUnformatted(s);
    }
    bool button(const char* s) override {
        Id id(widget_id());
        return stable_ids_ ? ImGui::Button(s, {-1, 0}) : ImGui::Button(s);
    }
    bool checkbox(const char* s, bool v) override {
        Id id(widget_id());
        const char* suffix = stable_ids_ ? std::strstr(s, "###aurora_menu_") : nullptr;
        if (suffix && ImGui::GetContentRegionAvail().x >= 100.f) {
            const std::string label(s, suffix);
            toggle_row(suffix, label.c_str(), nullptr, v, true, [&](bool value) { v = value; });
        } else {
            ImGui::Checkbox(s, &v);
        }
        return v;
    }
    float slider(const char* s, float v, float lo, float hi) override {
        Id id(widget_id());
        ImGui::SliderFloat(s, &v, lo, hi, "%.2f");
        return v;
    }
    void separator() override { ImGui::Separator(); }
    void same_line() override { ImGui::SameLine(); }
    void input_text(const char* label, char* buffer, std::size_t size) override {
        Id id(widget_id());
        const char* suffix = stable_ids_ ? std::strstr(label, "###aurora_menu_") : nullptr;
        if (suffix) ImGui::TextUnformatted(label, suffix);
        ImGui::SetNextItemWidth(-1);
        ImGui::InputText(suffix ? suffix : label, buffer, size);
    }
    int input_int(const char* label, int value, int lo, int hi) override {
        Id id(widget_id());
        ImGui::SliderInt(label, &value, lo, hi, "%d", ImGuiSliderFlags_AlwaysClamp);
        return value;
    }
    void progress(float value, const char* label) override {
        ImGui::ProgressBar(value, {-1, 0}, *label ? label : nullptr);
    }
    void spacing() override { ImGui::Spacing(); }
    void dummy(float w,float h) override { ImGui::Dummy({w,h}); }
    void text_colored(const char* t,DrawColor c) override {
        ImGui::PushStyleColor(ImGuiCol_Text,IM_COL32(c.r,c.g,c.b,c.a));
        ImGui::TextUnformatted(t); ImGui::PopStyleColor();
    }
    void item_width(float w) override { ImGui::SetNextItemWidth(w); }
    int slider_int(const char* t,int v,int lo,int hi) override { return input_int(t,v,lo,hi); }
    bool selectable(const char* t,bool selected) override { Id id(widget_id()); return ImGui::Selectable(t,selected); }
    int combo(const char* t,int v,const char* const* values,int n) override { Id id(widget_id()); ImGui::Combo(t,&v,values,n); return v; }
    void color_edit3(const char* t,float* v) override { Id id(widget_id()); ImGui::ColorEdit3(t,v,ImGuiColorEditFlags_NoPicker); }
    bool begin_child(const char* t,float w,float h) override { return ImGui::BeginChild(t,{w,h},ImGuiChildFlags_Borders); }
    void end_child() override { ImGui::EndChild(); }
    bool begin_table(const char* t,int cols) override { return ImGui::BeginTable(t,cols,ImGuiTableFlags_Borders|ImGuiTableFlags_RowBg); }
    void end_table() override { ImGui::EndTable(); }
    bool table_next_column() override { return ImGui::TableNextColumn(); }
    bool begin_window(const char* title,const char* identity,float w,float h,bool& open) override {

        const auto screen=ImGui::GetIO().DisplaySize;
        const auto layout=composition_layout(static_cast<int>(screen.x),static_cast<int>(screen.y));
        const float available_w=std::max(1.f,static_cast<float>(layout.w)-24.f), available_h=std::max(1.f,static_cast<float>(layout.h)-24.f);
        w=std::min(w,available_w); h=std::min(h,available_h);
        const float x=static_cast<float>(layout.x)+std::max(0.f,(layout.w-w)*.5f);
        const float y=static_cast<float>(layout.y)+std::max(0.f,(layout.h-h)*.5f);
        ImGui::SetNextWindowPos({x,y},ImGuiCond_Always);
        ImGui::SetNextWindowSize({w,h},ImGuiCond_Always);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding,{10,10});
        const std::string label=std::string(title)+"###aurora_script_window_"+identity;
        id_=0;
        return ImGui::Begin(label.c_str(),&open,ImGuiWindowFlags_NoSavedSettings|ImGuiWindowFlags_NoMove|ImGuiWindowFlags_NoResize|ImGuiWindowFlags_NoCollapse);
    }
    void end_window() override { ImGui::End(); ImGui::PopStyleVar(); }
    bool image(const char* file, float w, float h) override {
        try {
            auto tex = graphics_.image(assets_, std::filesystem::u8path(file));
            ImGui::Image(tex, {w, h});
            return true;
        } catch (const std::exception&) {
            return false;
        }
    }
};
class HudPort final : public DrawPort {
    Dx12& graphics_;
    const std::filesystem::path& assets_;
    DrawRect& bounds_;
    ImDrawList* list_;
    ImVec2 screen_;
    static ImU32 packed(DrawColor c) { return IM_COL32(c.r,c.g,c.b,c.a); }
    void track(float x,float y,float x2,float y2,float pad=2.f) {
        bounds_=merge_draw_bounds(bounds_,draw_bounds(std::min(x,x2)-pad,std::min(y,y2)-pad,
                  std::max(x,x2)+pad,std::max(y,y2)+pad,static_cast<int>(screen_.x),static_cast<int>(screen_.y)));
    }
public:
    HudPort(Dx12& gfx,const std::filesystem::path& assets,DrawRect& bounds)
        : graphics_(gfx),assets_(assets),bounds_(bounds),list_(ImGui::GetForegroundDrawList()),screen_(ImGui::GetIO().DisplaySize) {}
    void rect(float x,float y,float w,float h,DrawColor c,float round,float thick,bool filled) override {
        if(!c.a||w<=0||h<=0) return;
        if(filled) list_->AddRectFilled({x,y},{x+w,y+h},packed(c),round);
        else list_->AddRect({x,y},{x+w,y+h},packed(c),round,0,thick);
        track(x,y,x+w,y+h,thick+2);
    }
    void gradient(float x,float y,float w,float h,DrawColor tl,DrawColor tr,DrawColor br,DrawColor bl) override {
        if(w<=0||h<=0||!(tl.a||tr.a||br.a||bl.a))return;
        list_->AddRectFilledMultiColor({x,y},{x+w,y+h},packed(tl),packed(tr),packed(br),packed(bl)); track(x,y,x+w,y+h);
    }
    void line(float x,float y,float x2,float y2,DrawColor c,float thick) override {
        if(!c.a) return; list_->AddLine({x,y},{x2,y2},packed(c),thick); track(x,y,x2,y2,thick+2);
    }
    void circle(float x,float y,float r,DrawColor c,float thick,bool filled) override {
        if(!c.a||r<=0) return;
        if(filled) list_->AddCircleFilled({x,y},r,packed(c),64);
        else list_->AddCircle({x,y},r,packed(c),64,thick);
        track(x-r,y-r,x+r,y+r,thick+2);
    }
    void triangle(float x,float y,float x2,float y2,float x3,float y3,DrawColor c,float thick,bool filled) override {
        if(!c.a) return;
        if(filled) list_->AddTriangleFilled({x,y},{x2,y2},{x3,y3},packed(c));
        else list_->AddTriangle({x,y},{x2,y2},{x3,y3},packed(c),thick);
        track(std::min({x,x2,x3}),std::min({y,y2,y3}),std::max({x,x2,x3}),std::max({y,y2,y3}),thick+2);
    }
    void text(float x,float y,const char* t,DrawColor c,float size) override {
        if(!c.a||!*t) return; auto [w,h]=text_size(t,size);
        list_->AddText(ImGui::GetFont(),size,{x,y},packed(c),t); track(x,y,x+w,y+h);
    }
    bool image(const char* path,float x,float y,float w,float h,DrawColor c) override {
        try { auto tex=graphics_.image(assets_,std::filesystem::u8path(path));
            if(c.a) {list_->AddImage(tex,{x,y},{x+w,y+h},{0,0},{1,1},packed(c)); track(x,y,x+w,y+h);} return true;
        } catch(const std::exception&) { return false; }
    }
    std::pair<float,float> screen_size() const override { return {screen_.x,screen_.y}; }
    std::pair<float,float> text_size(const char* t,float size) const override {
        auto v=ImGui::GetFont()->CalcTextSizeA(size,FLT_MAX,0,t); return {v.x,v.y};
    }
};
}
Dashboard::Dashboard(Dx12& graphics, Scripts* scripts, std::filesystem::path assets, bool in_game,
                     GamePort* game)
    : graphics_(graphics), assets_(std::move(assets)), scripts_(scripts), game_(game), in_game_(in_game) {
    visible_ = !in_game_;
    prefs_ = load_preferences(assets_.parent_path() / "preferences.cfg");
    garage_loaded_ = vi::garage::load(assets_.parent_path() / "vi-garage.cfg", garage_);
    warp_spawn_ = prefs_.spawn_warp;
    ground_spawn_ = prefs_.spawn_ground;
    purple_ = prefs_.purple;
    notices_enabled_ = prefs_.notices;
    notice_animations_ = prefs_.animation;
    favourite_models_ = prefs_.favourites;
    bookmark_valid_ = prefs_.bookmark_valid;
    std::copy(prefs_.bookmark.begin(), prefs_.bookmark.end(), bookmark_);
    try {
        atlas_ = graphics_.image(assets_, L"sidebar.png");
    } catch (const std::exception& e) {
        asset_error_ = e.what();
    }
}
void Dashboard::store_preferences() {
    prefs_.purple = purple_;
    prefs_.notices = notices_enabled_;
    prefs_.animation = notice_animations_;
    prefs_.favourites = favourite_models_;
    prefs_.bookmark_valid = bookmark_valid_;
    std::copy(std::begin(bookmark_), std::end(bookmark_), prefs_.bookmark.begin());
    if (!save_preferences(assets_.parent_path() / "preferences.cfg", prefs_))
        notices().push("Unable to save preferences", NoticeTone::Warning);
}
void Dashboard::draw_menu_hint(ImVec2 screen) {
    if (!prefs_.closed_menu_hint) return;
    const auto r = menu_hint_layout(static_cast<int>(screen.x), static_cast<int>(screen.y));
    if (!r.w || !r.h) return;
    constexpr const char* label = "F7 to open Aurora";
    ImGui::SetNextWindowPos({float(r.x), float(r.y)}, ImGuiCond_Always);
    ImGui::SetNextWindowSize({float(r.w), float(r.h)}, ImGuiCond_Always);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 6.f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 1.f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, {6.f, 3.f});
    ImGui::PushStyleColor(ImGuiCol_WindowBg, ImGui::ColorConvertU32ToFloat4(Bg));
    ImGui::PushStyleColor(ImGuiCol_Border, ImGui::ColorConvertU32ToFloat4(Edge));
    ImGui::PushStyleColor(ImGuiCol_Text, ImGui::ColorConvertU32ToFloat4(White));
    constexpr ImGuiWindowFlags flags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoSavedSettings |
        ImGuiWindowFlags_NoInputs | ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoBringToFrontOnFocus;
    if (ImGui::Begin("##aurora_closed_menu_hint", nullptr, flags)) {
        const auto size = ImGui::CalcTextSize(label);
        ImGui::SetCursorPos({std::max(6.f, (float(r.w) - size.x) * .5f),
                            std::max(3.f, (float(r.h) - size.y) * .5f)});
        ImGui::TextUnformatted(label);
        menu_hint_drawn_ = true;
    }
    ImGui::End();
    ImGui::PopStyleColor(3);
    ImGui::PopStyleVar(3);
}
void Dashboard::draw_speedometer(ImVec2 screen) {
    if (!prefs_.speedometer || !graphics_.composition() || !game_ || !speedometer_.visible) return;
    const auto r = speedometer_layout(static_cast<int>(screen.x), static_cast<int>(screen.y));
    if (!r.w || !r.h) return;
    speedometer_drawn_ = true;
    auto* dl = ImGui::GetForegroundDrawList();
    const ImVec2 a{float(r.x), float(r.y)}, b{float(r.x + r.w), float(r.y + r.h)};
    constexpr ImU32 Accent = IM_COL32(190, 105, 255, 255);
    constexpr ImU32 AccentDim = IM_COL32(111, 63, 145, 210);
    constexpr ImU32 Track = IM_COL32(73, 57, 88, 220);
    constexpr float Pi = 3.14159265358979323846f;
    const float value = ui::display_speed(speedometer_.speed, prefs_.speed_unit);
    const float limit = prefs_.speed_unit == 0 ? 240.f : prefs_.speed_unit == 1 ? 160.f : 70.f;
    const float ratio = std::clamp(value / limit, 0.f, 1.f);
    const ImVec2 center{a.x + 166.f, a.y + 105.f};
    const float radius = 75.f;
    dl->AddRectFilled(a, b, IM_COL32(12, 9, 19, 232), 12.f);
    dl->AddRect(a, b, IM_COL32(105, 67, 132, 220), 12.f, 0, 1.2f);

    const bool fuel_known=valid_fuel_fraction(speedometer_.fuel_fraction);
    const float fuel=fuel_known?speedometer_.fuel_fraction:0.f;
    const ImU32 fuel_colour=!fuel_known?Muted:fuel<=.10f?IM_COL32(255,86,98,255):fuel<=.25f?IM_COL32(251,182,72,255):Accent;
    const ImVec2 gauge_top{a.x+20.f,a.y+28.f},gauge_bottom{a.x+31.f,a.y+112.f};
    const auto centered_fuel_text=[&](const char* value,float y,float size,ImU32 c) {
        const float width=ImGui::GetFont()->CalcTextSizeA(size,FLT_MAX,0.f,value).x;
        text(dl,a.x+25.5f-width*.5f,y,c,value,size);
    };
    centered_fuel_text("FUEL",a.y+10.f,10.f,Muted);
    dl->AddRectFilled(gauge_top,gauge_bottom,Track,3.f);
    if(fuel_known&&fuel>0.f)
        dl->AddRectFilled({gauge_top.x,gauge_bottom.y-(gauge_bottom.y-gauge_top.y)*fuel},gauge_bottom,fuel_colour,2.f);
    for(int k=0;k<=4;++k){
        const float y=gauge_bottom.y-(gauge_bottom.y-gauge_top.y)*float(k)/4.f;
        dl->AddLine({gauge_bottom.x+3.f,y},{gauge_bottom.x+7.f,y},Muted,1.f);
    }
    char fuel_text[12]="N/A";
    if(fuel_known)std::snprintf(fuel_text,sizeof(fuel_text),"%.0f%%",fuel*100.f);
    centered_fuel_text(fuel_text,a.y+120.f,11.f,fuel_colour);
    text(dl, a.x + 50.f, a.y + 12.f, Muted, "AURORA", 11.f);
    text(dl, a.x + 50.f, a.y + 27.f, White, speedometer_.stale ? "SPEED / HOLD" : "SPEED", 13.f);
    dl->PathArcTo(center, radius, Pi, Pi * 2.f, 72);
    dl->PathStroke(Track, 0, 8.f);
    if (ratio > 0.f) {
        dl->PathArcTo(center, radius, Pi, Pi + Pi * ratio, 72);
        dl->PathStroke(Accent, 0, 8.f);
    }
    for (int i = 0; i <= 12; ++i) {
        const float angle = Pi + Pi * (static_cast<float>(i) / 12.f);
        const float cs = std::cos(angle), sn = std::sin(angle);
        const float inner = radius - (i % 3 == 0 ? 11.f : 6.f);
        const ImVec2 p1{center.x + cs * inner, center.y + sn * inner};
        const ImVec2 p2{center.x + cs * (radius + 2.f), center.y + sn * (radius + 2.f)};
        dl->AddLine(p1, p2, i / 12.f <= ratio ? Accent : AccentDim, i % 3 == 0 ? 2.f : 1.f);
    }
    char speed[16]{};
    std::snprintf(speed, sizeof(speed), "%03.0f", std::min(value, 999.f));
    const ImVec2 speed_size = ImGui::GetFont()->CalcTextSizeA(31.f, FLT_MAX, 0.f, speed);
    dl->AddText(ImGui::GetFont(), 31.f, {center.x - speed_size.x * .5f, a.y + 65.f}, White, speed);
    const char* unit = ui::speed_units[prefs_.speed_unit];
    const ImVec2 unit_size = ImGui::GetFont()->CalcTextSizeA(11.f, FLT_MAX, 0.f, unit);
    dl->AddText(ImGui::GetFont(), 11.f, {center.x - unit_size.x * .5f, a.y + 99.f}, Muted, unit);
    text(dl, center.x-radius-5.f, a.y+112.f, Muted, "0", 9.f);
    char range[16]{};
    std::snprintf(range, sizeof(range), "%.0f", limit);
    const ImVec2 range_size = ImGui::GetFont()->CalcTextSizeA(9.f, FLT_MAX, 0.f, range);
    dl->AddText(ImGui::GetFont(), 9.f, {center.x+radius+5.f-range_size.x, a.y+112.f}, Muted, range);
    if (game_->identity().target != GameTarget::Unknown) {
        char journey[80]{};
        std::snprintf(journey, sizeof(journey), "PEAK %.0f %s   /   %.2f KM",
            ui::display_speed(journey_.peak_mps, prefs_.speed_unit), unit, journey_.distance_m / 1000.0);
        const auto size = ImGui::GetFont()->CalcTextSizeA(10.f, FLT_MAX, 0.f, journey);
        dl->PushClipRect({a.x + 49.f, a.y + 122.f}, {b.x - 12.f, b.y - 5.f}, true);
        text(dl, center.x - size.x * .5f, a.y + 124.f, Muted, journey, 10.f);
        dl->PopClipRect();
    }
}
void Dashboard::draw_visual_hud(ImVec2 screen) {
    if (!graphics_.composition() || !game_ || prefs_.hud_clean) return;
    const auto snapshot = game_->snapshot();
    auto* dl = ImGui::GetForegroundDrawList();
    const auto region = [&](int slot) {
        const auto r = ui::visual_layout(int(screen.x),int(screen.y),slot);
        visual_regions_[slot] = {r.x,r.y,r.w,r.h};
        return r;
    };
    const auto panel = [&](CompositionLayout r) {
        const ImVec2 a{float(r.x),float(r.y)}, b{float(r.x+r.w),float(r.y+r.h)};
        dl->AddRectFilled(a,b,Card,8.f); dl->AddRect(a,b,Edge,8.f);
    };
    if (prefs_.hud_player) {
        const auto r=region(0);
        if (r.w) {
            panel(r);
            text(dl,float(r.x+12),float(r.y+8),Muted,"AURORA / PLAYER",14);
            char buf[100]{};
            if (snapshot.player_valid && snapshot.sample_age_ms<=500) {
                std::snprintf(buf,sizeof(buf),"Health %d / %d  |  Heading %.0f",snapshot.health,snapshot.max_health,snapshot.heading);
                text(dl,float(r.x+12),float(r.y+30),White,buf,14);
                std::snprintf(buf,sizeof(buf),"%.1f, %.1f, %.1f",snapshot.x,snapshot.y,snapshot.z);
                text(dl,float(r.x+12),float(r.y+52),Muted,buf,14);
            } else text(dl,float(r.x+12),float(r.y+32),Muted,"Player sample unavailable",15);
        }
    }
    if (prefs_.hud_performance) {
        const auto r=region(1);
        if (r.w) {
            panel(r);
            text(dl,float(r.x+12),float(r.y+8),Muted,"AURORA / OVERLAY TIMING",14);
            char buf[80]{};
            std::snprintf(buf,sizeof(buf),"%.0f FPS  |  %.2f ms",frame_history_.fps(),frame_history_.average_ms());
            text(dl,float(r.x+12),float(r.y+30),White,buf,17);
        }
    }
    if (prefs_.hud_crosshair) {
        const auto r=region(2);
        if (r.w) {
            const ImVec2 c{float(r.x+24),float(r.y+24)};
            const float n=prefs_.crosshair_size;
            const auto color=ImGui::ColorConvertFloat4ToU32({prefs_.crosshair_color[0],prefs_.crosshair_color[1],prefs_.crosshair_color[2],prefs_.crosshair_opacity});
            if (prefs_.crosshair_style==1) dl->AddCircleFilled(c,std::max(2.f,n*.25f),color);
            else if (prefs_.crosshair_style==2) dl->AddCircle(c,n,color,32,2.f);
            else {
                dl->AddLine({c.x-n,c.y},{c.x-3,c.y},color,2.f);
                dl->AddLine({c.x+3,c.y},{c.x+n,c.y},color,2.f);
                dl->AddLine({c.x,c.y-n},{c.x,c.y-3},color,2.f);
                dl->AddLine({c.x,c.y+3},{c.x,c.y+n},color,2.f);
            }
        }
    }
}
#include "ui/pages/visuals.inc"

void Dashboard::draw_script_hud() {
    if(scripts_) { HudPort port(graphics_,assets_,script_hud_bounds_); scripts_->draw_hud(port); }
}
void Dashboard::draw_script_windows() {
    if(scripts_&&visible_) { Port port(graphics_,assets_); scripts_->draw_windows(port); }
}
void Dashboard::update_persistent_toggles(const GameSnapshot& s) {
    if (!game_) return;
    const auto target = game_->identity().target;
    if (!is_gta_v(target) && target != GameTarget::GtaVI) return;
    const bool ready = s.player_valid && s.writes_enabled && s.health > 0;
    const auto update = [&](ui::PersistentToggle& toggle, bool available, bool reported, ActionKind kind, float value = 0.f) {
        toggle.observe(available, reported, s.ped_low, s.ped_high);
        if (toggle.needs_request()) {
            toggle.attempted();
            player_request_status_ = game_->request_player_action({kind, toggle.selected, value})
                ? "Persistent toggle request queued" : "Persistent toggle request refused";
        }
    };
    update(god_toggle_, ready, s.god_requested, ActionKind::God);
    update(visible_toggle_, ready && s.extras_valid, s.visible, ActionKind::Visible);
    if (target == GameTarget::GtaVI) {
        update(heal_toggle_, ready, s.auto_heal, ActionKind::AutoHeal);
        update(ammo_toggle_, ready && native::extra_available(s.player_extra_mask, ActionKind::InfiniteAmmo),
               s.infinite_ammo_requested, ActionKind::InfiniteAmmo);
        update(weather_hold_toggle_, ready && native::extra_available(s.player_extra_mask, ActionKind::HoldWeather),
               s.hold_weather, ActionKind::HoldWeather, selected_hold_weather_);
        update(speed_hold_toggle_, ready && native::extra_available(s.player_extra_mask, ActionKind::HoldSpeed),
               s.hold_speed, ActionKind::HoldSpeed, selected_hold_speed_);
        if (weather_cycle_ && ready && !s.hold_weather && !weather_hold_toggle_.selected &&
            native::extra_available(s.player_extra_mask, ActionKind::SetWeather) &&
            std::chrono::steady_clock::now() >= next_weather_) {
            const int next = (world_weather_ + 1) % int(std::size(native::weather_labels));
            if (game_->request_player_action({ActionKind::SetWeather, false, float(next)})) {
                world_weather_ = next;
                player_request_status_ = "Weather cycle request queued";
            } else player_request_status_ = "Weather cycle request refused; selection retained";
            next_weather_ = std::chrono::steady_clock::now() + std::chrono::seconds(weather_cycle_seconds_);
        }
        const bool vehicle_ready = ready && s.vehicle_valid && s.vehicle_controls && s.sample_age_ms<=500;


        if(ready&&s.sample_age_ms<=500&&(s.vehicle_valid||!s.in_vehicle)){
            const vehicle_tuning::Target target=s.vehicle_valid?
                vehicle_tuning::Target{s.ped_low,s.ped_high,s.vehicle_low,s.vehicle_high,s.vehicle_model}:vehicle_tuning::Target{};
            if(ui::change_vehicle_scope(vehicle_scope_,target,repair_toggle_,protection_toggle_,fuel_toggle_)){
                vehicle_power_=1.f;vehicle_top_=0.f;vehicle_grip_=2.f;vehicle_speed_=25.f;
                vehicle_jump_height_=3.f;performance_preset_=0;
            }
        }
        const auto update_vehicle = [&](ui::PersistentToggle& toggle, bool available, bool reported, VehicleKind kind) {
            toggle.observe(available, reported, s.vehicle_low, s.vehicle_high);
            if (toggle.needs_request()) {
                toggle.attempted();
                vehicle_request_status_ = game_->request_vehicle_action({kind, toggle.selected})
                    ? "Persistent vehicle toggle request queued" : "Persistent vehicle toggle request refused";
            }
        };
        update_vehicle(repair_toggle_, vehicle_ready, s.auto_repair, VehicleKind::AutoRepair);
        update_vehicle(protection_toggle_, vehicle_ready, s.auto_protection, VehicleKind::AutoProtection);
        update_vehicle(fuel_toggle_, vehicle_ready && s.vehicle_fuel_available, s.infinite_fuel, VehicleKind::InfiniteFuel);
    }
}
void Dashboard::draw() {
    script_hud_bounds_={};
    visual_regions_={};
    frame_history_.push(ImGui::GetIO().DeltaTime);
    const bool vi_game=game_ && game_->identity().target==GameTarget::GtaVI;
    const auto hud_sample = game_ ? game_->snapshot() : GameSnapshot{};
    update_persistent_toggles(hud_sample);
    const bool speed_enabled = game_ && prefs_.speedometer && graphics_.composition() && !(prefs_.hud_clean && !visible_);
    if (game_) game_->set_speedometer_sampling(speed_enabled);
    const auto speed_sample = vi_game && speed_enabled ? game_->speedometer_snapshot() : hud_sample;
    const auto target = game_ ? game_->identity().target : GameTarget::Unknown;
    if (vi_game) journey_.observe_published(speed_sample, ImGui::GetTime(), speed_enabled);
    else if (game_) journey_.observe(hud_sample,ImGui::GetIO().DeltaTime);
    else journey_.reset();
    if (!speed_enabled) speed_telemetry_.reset();
    else speed_telemetry_.observe(speed_sample, target, ImGui::GetTime());
    speedometer_.observe(speed_sample, target, ImGui::GetTime(), speed_enabled);
    drawn_notice_count_ = 0;
    speedometer_drawn_ = false;
    menu_hint_drawn_ = false;
    glow_strength = prefs_.glow;
    if (scripts_ && !autoload_done_ && (!game_ || game_->snapshot().player_valid)) {
        autoload_done_ = true;
        for (const auto& file : prefs_.autoload) {
            try { scripts_->load(std::filesystem::u8path(file)); }
            catch (...) { notices().push("Invalid startup script filename",NoticeTone::Warning); }
        }
    }
    if (scripts_)
        scripts_->tick();
    poll_notifications();
    if (ImGui::IsKeyPressed(ImGuiKey_F7, false))
        visible_ = !visible_;
    if(visible_ && prefs_.gamepad_navigation) ImGui::GetIO().ConfigFlags |= ImGuiConfigFlags_NavEnableGamepad;
    else ImGui::GetIO().ConfigFlags &= ~ImGuiConfigFlags_NavEnableGamepad;
    if (!visible_ && in_game_) {
        if (prefs_.hud_clean) return;
        const auto screen = ImGui::GetIO().DisplaySize;
        draw_menu_hint(screen);
        if (graphics_.composition() && notices_enabled_ && prefs_.closed_notices)
            draw_notifications({0.f,0.f},screen.x,screen.y);
        draw_speedometer(screen);
        draw_visual_hud(screen);
        draw_script_hud();
        return;
    }
    if (!visible_) {
        ImGui::SetNextWindowPos({24, 24}, ImGuiCond_Always);
        ImGui::SetNextWindowSize({300, 90}, ImGuiCond_Always);
        ImGui::Begin("Aurora hidden", nullptr,
                     ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoSavedSettings);
        ImGui::TextUnformatted("Aurora is running");
        if (ImGui::Button("Open Aurora [F7]"))
            visible_ = true;
        ImGui::End();
        draw_script_hud();
        return;
    }
    const ImU32 accent = prefs_.custom_accent ? ImGui::ColorConvertFloat4ToU32({prefs_.accent[0],prefs_.accent[1],prefs_.accent[2],1.f}) :
        purple_ ? IM_COL32(198, 53, 224, 255) : IM_COL32(44, 202, 215, 255);
    const ImU32 selected = prefs_.custom_accent ? ImGui::ColorConvertFloat4ToU32({prefs_.accent[0]*.35f,prefs_.accent[1]*.35f,prefs_.accent[2]*.35f,1.f}) :
        purple_ ? IM_COL32(80, 36, 116, 255) : IM_COL32(24, 61, 72, 255);
    ImGuiStyle& style = ImGui::GetStyle();
    style.WindowRounding = 12;
    style.ChildRounding = 8;
    style.FrameRounding = 5;
    style.GrabRounding = 6;
    style.ScrollbarRounding = 6;
    style.ScrollbarSize = 10;
    style.FramePadding = {8, 4};
    style.FrameBorderSize = 0;
    style.TabRounding = 6;
    style.IndentSpacing = 16;
    style.WindowBorderSize = 0;
    style.WindowPadding = {0, 0};
    style.ItemSpacing = {10, 8};
    style.Colors[ImGuiCol_WindowBg] = ImGui::ColorConvertU32ToFloat4(Bg);
    style.Colors[ImGuiCol_ChildBg] = {0, 0, 0, 0};
    style.Colors[ImGuiCol_Text] = ImGui::ColorConvertU32ToFloat4(White);
    style.Colors[ImGuiCol_TextDisabled] = ImGui::ColorConvertU32ToFloat4(Muted);
    style.Colors[ImGuiCol_Button] = ImGui::ColorConvertU32ToFloat4(Card);
    style.Colors[ImGuiCol_ButtonHovered] = ImGui::ColorConvertU32ToFloat4(selected);
    style.Colors[ImGuiCol_ButtonActive] = ImGui::ColorConvertU32ToFloat4(accent);
    style.Colors[ImGuiCol_CheckMark] = ImGui::ColorConvertU32ToFloat4(accent);
    style.Colors[ImGuiCol_SliderGrab] = style.Colors[ImGuiCol_CheckMark];
    style.Colors[ImGuiCol_FrameBg] = ImGui::ColorConvertU32ToFloat4(Card);
    style.Colors[ImGuiCol_FrameBgHovered] = ImGui::ColorConvertU32ToFloat4(selected);
    style.Colors[ImGuiCol_FrameBgActive] = style.Colors[ImGuiCol_FrameBgHovered];
    style.Colors[ImGuiCol_Header] = style.Colors[ImGuiCol_Button];
    style.Colors[ImGuiCol_HeaderHovered] = style.Colors[ImGuiCol_ButtonHovered];
    style.Colors[ImGuiCol_HeaderActive] = style.Colors[ImGuiCol_ButtonActive];
    style.Colors[ImGuiCol_Tab] = style.Colors[ImGuiCol_Button];
    style.Colors[ImGuiCol_TabHovered] = style.Colors[ImGuiCol_ButtonHovered];
    style.Colors[ImGuiCol_TabSelected] = style.Colors[ImGuiCol_ButtonHovered];
    style.Colors[ImGuiCol_TabSelectedOverline] = style.Colors[ImGuiCol_CheckMark];
    style.Colors[ImGuiCol_Separator] = ImGui::ColorConvertU32ToFloat4(Edge);
    style.Colors[ImGuiCol_Border] = style.Colors[ImGuiCol_Separator];
    style.Colors[ImGuiCol_ScrollbarBg] = ImGui::ColorConvertU32ToFloat4(Bg);
    style.Colors[ImGuiCol_ScrollbarGrab] = ImGui::ColorConvertU32ToFloat4(Edge);
    style.Colors[ImGuiCol_ScrollbarGrabHovered] = style.Colors[ImGuiCol_ButtonHovered];
    style.Colors[ImGuiCol_ScrollbarGrabActive] = style.Colors[ImGuiCol_CheckMark];
    ImVec2 screen = ImGui::GetIO().DisplaySize;
    float w = std::max(1.0f, std::min(1240.0f, screen.x - 48)),
          h = std::max(1.0f, std::min(760.0f, screen.y - 48));
    ImVec2 position = {screen.x - w - 24, std::max(24.0f, (screen.y - h) * 0.5f)};
    if (graphics_.composition()) {
        const auto layout = composition_layout(static_cast<int>(screen.x), static_cast<int>(screen.y));
        position = {static_cast<float>(layout.x), static_cast<float>(layout.y)};
        w = static_cast<float>(layout.w);
        h = static_cast<float>(layout.h);
    }
    const float side = ui::nav_width(w);
    const bool expanded_nav = side >= 180.f;
    const auto identity = game_ ? game_->identity() : GameIdentity{};
    const bool vi = game_ && identity.target == GameTarget::GtaVI;
    const bool rdr2 = identity.target == GameTarget::Rdr2;
    if (const auto* nav = ui::nav_page(page_); !nav || !ui::nav_visible(*nav, vi, rdr2)) page_ = 0;
    ImGui::SetNextWindowPos(position, ImGuiCond_Always);
    ImGui::SetNextWindowSize({w, h}, ImGuiCond_Always);
    ImGui::Begin("Aurora###native", nullptr,
                 ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings |
                     Fixed);
    auto p = ImGui::GetWindowPos();
    auto d = ImGui::GetWindowDrawList();

    d->AddRect({p.x + 1, p.y + 1}, {p.x + w - 1, p.y + h - 1}, Edge, 12, 0, 1.f);
    d->AddRectFilled({p.x + 14, p.y + 2}, {p.x + w - 14, p.y + 4}, accent, 1.f);

    const auto shell = dashboard_layout(w, h, side);
    const float cx = shell.left, right = shell.right, cw = shell.width;
    const float header_y = shell.header, footer_y = shell.footer;
    const ImU32 pink = IM_COL32(245, 169, 184, 255), blue = IM_COL32(91, 206, 250, 255);
    auto* font = ImGui::GetFont();
    const float brand_size = 33;
    const float aurora_w = font->CalcTextSizeA(brand_size, 1000, 0, "Aurora").x;
    const float bx = p.x + (w - aurora_w) * .5f;
    glowing_text(d, bx, p.y + 11, pink, "Aurora", brand_size);
    for (int i = 0; i < 3; ++i)
        glowing_slash(d, {p.x + 20 + i * 10.f, p.y + 35}, {p.x + 33 + i * 10.f, p.y + 15},
                      i == 0 ? pink : i == 1 ? White : blue);
    line(d, {p.x + cx, p.y + header_y}, {p.x + right, p.y + header_y}, Edge);
    d->AddRectFilled({p.x + 8, p.y + 62}, {p.x + side - 7, p.y + h - 14}, Side, 8);
    line(d, {p.x + side, p.y + header_y}, {p.x + side, p.y + footer_y});
    ImGui::SetCursorPos({12, 68});
    ImGui::BeginChild("navigation", {side - 24, std::max(40.0f, h - 86)}, ImGuiChildFlags_None,
                      ImGuiWindowFlags_NoBackground);
    const float nav_h = expanded_nav ? 31.f : 32.f;
    int previous_group = -1;
    for (const auto& nav : ui::nav_pages) {
        if (!ui::nav_visible(nav, vi, rdr2)) continue;
        const int i = nav.id;
        const char* nav_label = ui::nav_label(nav, rdr2);
        if (nav.group != previous_group) {
            if (previous_group >= 0) ImGui::Spacing();
            if (expanded_nav) {
                ImGui::PushID(100+nav.group);
                std::string label = std::string(prefs_.collapsed_groups[nav.group]?"+ ":"- ")+ui::nav_groups[nav.group];
                ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0,0,0,0));
                ImGui::PushStyleColor(ImGuiCol_Text, ImGui::ColorConvertU32ToFloat4(Muted));
                if (ImGui::SmallButton(label.c_str())) {prefs_.collapsed_groups[nav.group]=!prefs_.collapsed_groups[nav.group];store_preferences();}
                ImGui::PopStyleColor(2);
                ImGui::PopID();
            }
            previous_group = nav.group;
        }
        if (expanded_nav && prefs_.collapsed_groups[nav.group] && page_!=i) continue;
        ImGui::PushID(i);
        const float row_w = std::max(1.f, ImGui::GetContentRegionAvail().x);
        auto a = ImGui::GetCursorScreenPos();
        bool hit = ImGui::Selectable("##nav", page_==i, ImGuiSelectableFlags_None, {row_w, nav_h});
        auto* dl = ImGui::GetWindowDrawList();
        if (page_ == i || ImGui::IsItemHovered()) {
            dl->AddRectFilled(a, {a.x + row_w, a.y + nav_h}, selected, 6);
            if (page_ == i) dl->AddRectFilled({a.x,a.y+3}, {a.x+3,a.y+nav_h-3}, accent, 1.5f);
        }
        const float icon = std::max(1.f, std::min(24.f, std::min(row_w - 4, nav_h - 8)));
        dl->PushClipRect(a, {a.x+row_w,a.y+nav_h}, true);
        const auto* glyph = ui::nav_glyph(nav, rdr2);
        const bool font_icon = glyph && font->FindGlyphNoFallback(static_cast<ImWchar>(glyph->codepoint));
        const bool atlas_icon = atlas_ && nav.icon >= 0 && !(rdr2 && i == 2);
        if (font_icon) {
            const float glyph_size = std::min(icon, 20.f);
            const float glyph_width = font->CalcTextSizeA(glyph_size, 1000.f, 0.f, glyph->glyph).x;
            const float x = a.x + (expanded_nav ? 7.f + (24.f-glyph_width)*.5f : (row_w-glyph_width)*.5f);
            const float y = a.y + (nav_h-glyph_size)*.5f;
            glowing_text(dl, x, y, page_ == i ? IM_COL32(245,185,255,255) : IM_COL32(184,126,242,255), glyph->glyph, glyph_size);
        } else if (atlas_icon) {
            int n = nav.icon;
            float u = (n % 5) / 5.0f, v = (n / 5) / 4.0f;
            const float x = a.x + (expanded_nav ? 7.f : (row_w - icon) * .5f), y = a.y + (nav_h - icon) * .5f;
            glowing_icon(dl, atlas_, {x, y}, icon, {u, v}, {u + 0.2f, v + 0.25f}, page_ == i);
        } else if (!expanded_nav) {
            const char* fallback = rdr2 && i == 2 ? "MNT" : nav.short_label;
            const float width = ImGui::GetFont()->CalcTextSizeA(13,1000,0,fallback).x;
            text(dl,a.x + (row_w-width)*.5f, a.y+(nav_h-13)*.5f, Muted, fallback, 13);
        }
        if (expanded_nav) text(dl,a.x+(font_icon || atlas_icon ? 39.f : 10.f),a.y+(nav_h-14.f)*.5f,page_==i?White:Muted,nav_label,14);
        dl->PopClipRect();
        if (ImGui::IsItemFocused()) dl->AddRect(a,{a.x+row_w,a.y+nav_h},accent,6);
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("%s", nav_label);
        if (hit) page_ = i;
        ImGui::PopID();
    }
    ImGui::EndChild();
    ImGui::SetCursorPos({w - 51, 12});
    if (ImGui::Button("X###hide", {34, 34}))
        visible_ = false;
    if (ImGui::IsItemHovered())
        ImGui::SetTooltip("Hide dashboard (F7)");
    line(d, {p.x + cx, p.y + 105}, {p.x + right, p.y + 105}, Edge);
    const float jump_width = std::min(112.f, std::max(40.f, cw * .28f));
    ImGui::SetCursorPos({right - jump_width - 5.f, 72.f});
    const bool focused = ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows) && !ImGui::GetIO().WantTextInput && !ImGui::IsAnyItemActive() && !ImGui::IsPopupOpen(nullptr,ImGuiPopupFlags_AnyPopupId);
    if (focused && ImGui::GetIO().KeyCtrl && !ImGui::GetIO().KeyAlt && !ImGui::GetIO().KeyShift) {
        constexpr ImGuiKey keys[]{ImGuiKey_1,ImGuiKey_2,ImGuiKey_3,ImGuiKey_4};
        for(int slot=0;slot<4;++slot) if(ImGui::IsKeyPressed(keys[slot],false)) {
            if(const auto* dest=ui::destination(prefs_.shortcuts[slot]); dest && ui::matches(*dest,"",vi,scripts_!=nullptr,rdr2)) navigate(*dest);
        }
    }
    const bool jump_clicked=ImGui::Button("Go to...##quicknav", {jump_width, 29.f});
    if (jump_clicked || (focused && ImGui::GetIO().KeyCtrl && !ImGui::GetIO().KeyAlt && !ImGui::GetIO().KeyShift && ImGui::IsKeyPressed(ImGuiKey_K,false))) {
        navigation_search_[0] = '\0';
        ImGui::OpenPopup("Quick navigation");
    }
    if (ImGui::IsItemHovered()) ImGui::SetTooltip("Search pages and tabs");
    ImGui::SetNextWindowSize({std::min(380.f, std::max(1.f, screen.x - 30.f)),
                              std::min(380.f, std::max(1.f, screen.y - 30.f))}, ImGuiCond_Appearing);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, {8, 8});
    if (ImGui::BeginPopup("Quick navigation")) {
        ImGui::TextUnformatted("Quick navigation");
        ImGui::RadioButton("All",&quick_filter_,0); ImGui::SameLine();
        ImGui::RadioButton("Pinned",&quick_filter_,1); ImGui::SameLine();
        ImGui::RadioButton("Recent",&quick_filter_,2);
        if (ImGui::IsWindowAppearing()) ImGui::SetKeyboardFocusHere();
        ImGui::SetNextItemWidth(-1.f);
        ImGui::InputTextWithHint("##jump_search", "Search pages and tabs", navigation_search_, sizeof(navigation_search_));
        int count = 0;
        const auto draw_destination=[&](const ui::Destination& dest) {
            if (!ui::matches(dest,navigation_search_,vi,scripts_!=nullptr,rdr2)) return;
            ++count;
            if(ImGui::Selectable(dest.label.data(),false)) {navigate(dest);ImGui::CloseCurrentPopup();}
        };
        if(quick_filter_==0) for(const auto& dest:ui::destinations) draw_destination(dest);
        else for(const auto& label:quick_filter_==1?prefs_.pinned_pages:prefs_.recent_pages)
            if(const auto* dest=ui::destination(label)) draw_destination(*dest);
        if (!count) note("No matching pages or tabs.");
        ImGui::EndPopup();
    }
    ImGui::PopStyleVar();
    const std::string crumb = vi && page_==1 && player_group_==0 && player_tab_==2
        ? "Player / Teleport" : ui::nav_label(*ui::nav_page(page_),rdr2);
    d->PushClipRect({p.x + cx + 10.f, p.y + 68.f},
                    {p.x + right - jump_width - 12.f, p.y + 105.f}, true);
    text(d, p.x + cx + 14, p.y + 76, White, crumb.c_str(), 22);
    d->PopClipRect();
    ImGui::SetCursorPos({cx, shell.content_top});
    ImGui::PushID(page_);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, {8, 8});
    ImGui::BeginChild("content", {cw, shell.content_height}, ImGuiChildFlags_AlwaysUseWindowPadding,
                      ImGuiWindowFlags_NoBackground);
    ImGui::PopStyleVar();


    const bool gta_v_live = game_ && page_ >= 1 && page_ <= 3 &&
                            (identity.target == GameTarget::GtaVEnhanced ||
                             (identity.target == GameTarget::GtaVLegacy && identity.backend == BackendKind::Native));
    const char* const edition = identity.target == GameTarget::GtaVLegacy ? "Legacy" : "Enhanced";
    if (rdr2 && (page_ == 1 || page_ == 2 || page_ == 3 || page_ == 7)) {
        section(page_ == 1 ? "Player / RDR2" : page_ == 2 ? "Mounts & wagons" : page_ == 3 ? "World / RDR2" : "RDR2 backend diagnostics");
        const auto s = game_->snapshot();
        ImGui::TextWrapped("%s", s.status);
        auto* backend = dynamic_cast<aurora::rdr2::Backend*>(game_);
        const auto view = backend ? backend->view() : aurora::rdr2::BackendView{};
        const auto* player = view.sample.player ? &*view.sample.player : nullptr;
        const auto* mount = player && player->mount ? &*player->mount : nullptr;
        const auto action = [&](const char* label, aurora::rdr2::Operation op, bool enabled) {
            ImGui::BeginDisabled(!backend || view.pending || !enabled);
            if (ImGui::Button(label)) backend->request({op});
            ImGui::EndDisabled();
        };
        const auto submit = [&](PlayerAction request) { game_->request_player_action(request); };
        if (page_ == 1) {
            if (player) {
                ImGui::Text("Health: %d / %d", player->vitals.health, player->vitals.max_health);
                if (player->vitals.stamina) ImGui::Text("Stamina: %.1f%%", *player->vitals.stamina);
                if (player->vitals.dead_eye) ImGui::Text("Dead Eye: %.1f%%", *player->vitals.dead_eye);
                ImGui::Text("Position: %.2f, %.2f, %.2f", player->x, player->y, player->z);
                ImGui::Text("Heading: %.1f", player->heading);
            } else note("Waiting for validated player telemetry.");
            action("Restore health", aurora::rdr2::Operation::RestoreHealth, player && view.capabilities.restore_health);
            action("Restore stamina", aurora::rdr2::Operation::RestoreStamina, player && player->vitals.stamina && view.capabilities.restore_stamina);
            action("Restore Dead Eye", aurora::rdr2::Operation::RestoreDeadEye, player && player->vitals.dead_eye && view.capabilities.restore_dead_eye);
            section("Attribute cores", "Cores are separate from the outer stamina and Dead Eye rings.");
            if(player){const char* names[]={"Health core","Stamina core","Dead Eye core"};
                const aurora::rdr2::Operation ops[]={aurora::rdr2::Operation::RestoreHealthCore,aurora::rdr2::Operation::RestoreStaminaCore,aurora::rdr2::Operation::RestoreDeadEyeCore};
                const char* buttons[]={"Restore health core","Restore stamina core","Restore Dead Eye core"};
                for(int i=0;i<3;++i){if(player->vitals.cores[i]>=0)ImGui::Text("%s: %d%%",names[i],player->vitals.cores[i]);else ImGui::TextDisabled("%s unavailable",names[i]);action(buttons[i],ops[i],view.capabilities.cores&&player->vitals.cores[i]>=0);}
            }
            section("Health and orientation");
            ImGui::BeginDisabled(!player || view.pending || !view.capabilities.health_percent);
            ImGui::SliderInt("Health target (%)", &enhanced_health_percent_, 1, 100);
            if (ImGui::Button("Apply health target")) submit({ActionKind::HealthPercent,false,static_cast<float>(enhanced_health_percent_)});
            ImGui::EndDisabled();
            ImGui::BeginDisabled(!player || view.pending || !view.capabilities.heading);
            ImGui::SliderFloat("Heading target", &heading_, 0.f, 360.f);
            if (ImGui::Button("Apply heading")) submit({ActionKind::Heading,false,heading_});
            ImGui::EndDisabled();
            section("Player appearance and movement");
            ImGui::BeginDisabled(!player || view.pending || !view.capabilities.god || !player->invincible.has_value());
            bool god = player && player->invincible.value_or(false);
            if (ImGui::Checkbox("Invincible", &god)) submit({ActionKind::God,god});
            ImGui::EndDisabled();
            ImGui::BeginDisabled(!player || view.pending || !view.capabilities.visibility || !player->visible.has_value());
            bool visible = player && player->visible.value_or(true);
            if (ImGui::Checkbox("Visible", &visible)) submit({ActionKind::Visible,visible});
            ImGui::EndDisabled();
            ImGui::BeginDisabled(!player || view.pending || !view.capabilities.ragdoll || !player->ragdoll.has_value());
            bool ragdoll = player && player->ragdoll.value_or(true);
            if (ImGui::Checkbox("Allow ragdoll", &ragdoll)) submit({ActionKind::Ragdoll,ragdoll});
            ImGui::EndDisabled();
            action("Clean blood damage", aurora::rdr2::Operation::Clean, player && view.capabilities.clean);
            section("Story Mode cash and attributes");
            if(s.story_cash_cents>=0)ImGui::Text("Cash: $%d.%02d",s.story_cash_cents/100,s.story_cash_cents%100);
            ImGui::BeginDisabled(!player||view.pending||!s.story_cash_write);
            if(ImGui::Button("Copy cash balance"))rdr_cash_target_=s.story_cash_cents;
            if(ImGui::InputInt("Cash target (cents)",&rdr_cash_target_))rdr_cash_target_=std::clamp(rdr_cash_target_,0,2000000000);
            if(ImGui::Button("Set story cash")){PlayerAction a{ActionKind::SetStoryCash};a.amount=rdr_cash_target_;submit(a);}ImGui::EndDisabled();
            const char* rank_names[]={"Health","Stamina","Dead Eye"};ImGui::Combo("Attribute",&rdr_rank_slot_,rank_names,3);
            if(s.base_attribute_ranks[rdr_rank_slot_]>=0)ImGui::Text("Base rank: %d / %d",s.base_attribute_ranks[rdr_rank_slot_],s.max_attribute_ranks[rdr_rank_slot_]);
            ImGui::BeginDisabled(!player||view.pending||!s.attribute_rank_write||s.max_attribute_ranks[rdr_rank_slot_]<1);
            const int max_rank=std::max(1,s.max_attribute_ranks[rdr_rank_slot_]);rdr_rank_target_=std::clamp(rdr_rank_target_,1,max_rank);ImGui::SliderInt("Base rank target",&rdr_rank_target_,1,max_rank);
            if(ImGui::Button("Set base attribute rank")){PlayerAction a{ActionKind::SetAttributeRank,false,float(rdr_rank_slot_)};a.amount=rdr_rank_target_;submit(a);}ImGui::EndDisabled();
            note("These edits can persist in the save. Keep a separate save before using them.");
        } else if (page_ == 2) {
            if (mount) {
                ImGui::Text("Horse health: %d / %d", mount->vitals.health, mount->vitals.max_health);
                if (mount->vitals.stamina) ImGui::Text("Horse stamina: %.1f%%", *mount->vitals.stamina);
            } else note("No validated mount telemetry.");
            action("Restore horse health", aurora::rdr2::Operation::RestoreMountHealth, mount && view.capabilities.restore_mount_health);
            action("Restore horse stamina", aurora::rdr2::Operation::RestoreMountStamina, mount && mount->vitals.stamina && view.capabilities.restore_mount_stamina);
            if(mount){
                if(mount->vitals.cores[0]>=0)ImGui::Text("Horse health core: %d%%",mount->vitals.cores[0]);
                if(mount->vitals.cores[1]>=0)ImGui::Text("Horse stamina core: %d%%",mount->vitals.cores[1]);
                action("Restore horse health core",aurora::rdr2::Operation::RestoreMountHealthCore,view.capabilities.mount_cores&&mount->vitals.cores[0]>=0);
                action("Restore horse stamina core",aurora::rdr2::Operation::RestoreMountStaminaCore,view.capabilities.mount_cores&&mount->vitals.cores[1]>=0);
            }
            note("Wagon operations are not connected.");
        } else if (page_ == 3) {
            if (view.sample.clock) ImGui::Text("Game time: %02d:%02d", view.sample.clock->hour, view.sample.clock->minute);
            ImGui::BeginDisabled(!backend || view.pending || !view.capabilities.set_clock || !view.sample.clock);
            if (ImGui::Button("Morning")) backend->request({aurora::rdr2::Operation::SetClock, {8, 0}});
            ImGui::SameLine();
            if (ImGui::Button("Noon")) backend->request({aurora::rdr2::Operation::SetClock, {12, 0}});
            ImGui::SameLine();
            if (ImGui::Button("Evening")) backend->request({aurora::rdr2::Operation::SetClock, {18, 0}});
            ImGui::SameLine();
            if (ImGui::Button("Midnight")) backend->request({aurora::rdr2::Operation::SetClock, {0, 0}});
            ImGui::SliderInt("Hour", &world_hour_, 0, 23);
            ImGui::SliderInt("Minute", &world_minute_, 0, 59);
            if (ImGui::Button("Apply time")) submit({ActionKind::SetClock,false,static_cast<float>(world_hour_),static_cast<float>(world_minute_)});
            ImGui::EndDisabled();
            ImGui::BeginDisabled(!player || view.pending || !view.capabilities.pause_clock);
            if (ImGui::Button("Freeze clock")) submit({ActionKind::PauseClock,true});
            ImGui::SameLine();
            if (ImGui::Button("Resume clock")) submit({ActionKind::PauseClock,false});
            ImGui::EndDisabled();
            ImGui::BeginDisabled(!player || view.pending || !view.capabilities.time_scale);
            ImGui::SliderFloat("Time scale", &world_speed_, .1f, 1.f);
            if (ImGui::Button("Apply speed")) submit({ActionKind::TimeScale,false,world_speed_});
            ImGui::SameLine();
            if (ImGui::Button("Normal speed")) { world_speed_=1.f; submit({ActionKind::TimeScale,false,1.f}); }
            ImGui::EndDisabled();
            note("Clock pause and time scale have no readback. Resume clock and restore normal speed before unloading. Weather operations are not connected.");
        } else {
            ImGui::TextUnformatted("Game identity: rdr2 / pc");
            ImGui::TextUnformatted(graphics_.composition() ? "Renderer: independent DirectComposition / DX12" : "Renderer: standalone DX12 preview");
            ImGui::Text("Gameplay adapter: %s", view.attached ? "Attached" : "Not installed");
            ImGui::Text("Sample: %s", view.fresh ? "Fresh" : "Unavailable / stale");
            ImGui::Text("Session: %s", view.sample.session == aurora::rdr2::Session::Story ? "Validated" : "Not confirmed");
            ImGui::Text("Ticks: %llu", static_cast<unsigned long long>(s.ticks));
            ImGui::Text("Native definitions: %llu", static_cast<unsigned long long>(view.natives.defined));
            ImGui::Text("Handlers resolved: %llu", static_cast<unsigned long long>(view.natives.resolved));
            ImGui::Text("Actions returned/confirmed: %llu | Failed/rejected: %llu", static_cast<unsigned long long>(s.action_completed), static_cast<unsigned long long>(s.action_failed));
            if (!view.attached) ImGui::TextDisabled("Waiting for live provider; no native handler table attached.");
        }
        ImGui::TextWrapped("%s", s.action_status);
        if (!view.attached) note("Gameplay adapter not installed. Controls remain disabled until one is attached.");
    } else if (rdr2 && (page_ == 6 || page_ == 8 || page_ == 9 || page_ == 10 || page_ == 13)) {
        const auto s = game_->snapshot();
        section(ui::nav_label(*ui::nav_page(page_), true));
        if (page_ == 6) {
            if (s.player_valid) {
                ImGui::Text("Health: %d / %d", s.health, s.max_health);
                ImGui::Text("Player model: %08X", static_cast<unsigned>(s.model));
                ImGui::Text("Frame: %d | Game timer: %d ms", s.frame, s.timer_ms);
            } else note("Waiting for validated RDR2 telemetry.");
            ImGui::Text("Resolved native handlers: %llu", static_cast<unsigned long long>(s.native_count));
            ImGui::Text("Completed actions: %llu | Failed: %llu", static_cast<unsigned long long>(s.action_completed), static_cast<unsigned long long>(s.action_failed));
            const char* rank_names[]={"Health rank","Stamina rank","Dead Eye rank"};
            for(unsigned i=0;i<3;++i)if(s.attribute_ranks[i]>=0)ImGui::Text("%s: %d",rank_names[i],s.attribute_ranks[i]);
            if(s.story_cash_cents>=0)ImGui::Text("Story cash: $%d.%02d",s.story_cash_cents/100,s.story_cash_cents%100);
            note("Change base ranks and Story Mode cash on the Player page.");
        } else if (page_ == 8) {
            if (s.player_valid) {
                ImGui::Text("Position: %.2f, %.2f, %.2f", s.x, s.y, s.z);
                ImGui::Text("Heading: %.1f", s.heading);
                if (ImGui::Button("Copy current coordinates")) {
                    char coords[128]; std::snprintf(coords,sizeof(coords),"%.3f, %.3f, %.3f",s.x,s.y,s.z);
                    ImGui::SetClipboardText(coords);
                }
            } else note("Waiting for validated player telemetry.");
            auto* backend=dynamic_cast<aurora::rdr2::Backend*>(game_);
            const auto view=backend?backend->view():aurora::rdr2::BackendView{};
            ImGui::InputFloat3("Destination XYZ",teleport_,"%.2f");
            if(ImGui::Button("Use current position")&&s.player_valid){teleport_[0]=s.x;teleport_[1]=s.y;teleport_[2]=s.z;}
            ImGui::BeginDisabled(!view.sample.player||!view.sample.player->on_foot||view.pending||!view.capabilities.teleport);
            if(ImGui::Button("Teleport on foot"))game_->request_player_action({ActionKind::Teleport,false,teleport_[0],teleport_[1],teleport_[2]});
            ImGui::EndDisabled();
            note("Use known safe coordinates; this does not find ground or stream collision. Dismount and exit wagons first.");
            ImGui::TextWrapped("%s",s.action_status);
        } else if (page_ == 9) {
            if (s.player_valid) ImGui::Text("Player model: %08X", static_cast<unsigned>(s.model));
            auto* backend=dynamic_cast<aurora::rdr2::Backend*>(game_);
            const auto view=backend?backend->view():aurora::rdr2::BackendView{};
            const auto* p=view.sample.player?&*view.sample.player:nullptr;
            const int count=p?std::max(0,p->outfit_count):0;
            if(p)ImGui::Text("Outfit hash: %08X | Preset count: %d",p->outfit_hash,p->outfit_count);
            rdr_outfit_preset_=std::clamp(rdr_outfit_preset_,0,std::max(0,count-1));
            ImGui::BeginDisabled(!p||!p->on_foot||!s.model||!view.capabilities.outfit_presets||view.pending||!count);
            ImGui::SliderInt("Model outfit preset",&rdr_outfit_preset_,0,std::max(0,count-1));
            if(ImGui::Button("Apply outfit preset")){PlayerAction a{ActionKind::RdrOutfitPreset};a.target_hash=s.model;a.amount=rdr_outfit_preset_;game_->request_player_action(a);}ImGui::EndDisabled();
            ImGui::BeginDisabled(!p||!p->on_foot||!s.model||!view.capabilities.character_scale||view.pending);
            ImGui::SliderFloat("Character scale",&rdr_body_scale_,.75f,1.25f,"%.2fx");
            if(ImGui::Button("Apply character scale")){PlayerAction a{ActionKind::RdrCharacterScale,false,rdr_body_scale_};a.target_hash=s.model;game_->request_player_action(a);}
            ImGui::SameLine();if(ImGui::Button("Reset scale to 1x")){rdr_body_scale_=1.f;PlayerAction a{ActionKind::RdrCharacterScale,false,1.f};a.target_hash=s.model;game_->request_player_action(a);}ImGui::EndDisabled();
            ImGui::TextWrapped("%s",s.action_status);
            note("Model-specific outfit presets and scale are experimental: native return only, no confirmed visual readback. Reset scale manually before leaving. Individual components and body morphs are not connected.");
        } else if (page_ == 10) {
            note("RDR2 ped spawning and animation catalogues are not implemented.");
        } else {
            auto* backend=dynamic_cast<aurora::rdr2::Backend*>(game_);
            const auto view=backend?backend->view():aurora::rdr2::BackendView{};
            const auto* p=view.sample.player?&*view.sample.player:nullptr;
            if(p&&p->weapon){ImGui::Text("Equipped weapon: %08X",p->weapon);ImGui::Text("Ammo: %d / %d",p->ammo,p->max_ammo);}
            else note("Equip a weapon to inspect ammunition.");
            const int maximum=p?std::max(0,p->max_ammo):0;
            rdr_ammo_target_=std::clamp(rdr_ammo_target_,0,maximum);
            ImGui::BeginDisabled(!p||!p->weapon||!view.capabilities.ammo_write||view.pending);
            ImGui::SliderInt("Ammo target",&rdr_ammo_target_,0,std::max(1,maximum));
            if(ImGui::Button("Apply ammo")&&p){PlayerAction a{ActionKind::SetCurrentAmmo,false,float(rdr_ammo_target_)};a.target_hash=p->weapon;game_->request_player_action(a);}
            if(ImGui::Button("Refill equipped weapon")&&p){PlayerAction a{ActionKind::SetCurrentAmmo,false,float(maximum)};a.target_hash=p->weapon;game_->request_player_action(a);}
            ImGui::EndDisabled();
            ImGui::TextWrapped("%s",s.action_status);
            note("Full weapon inventory, condition and loadouts remain unavailable.");
        }
    } else if (gta_v_live) {
        const auto s = game_->snapshot();
        char section_title[48];
        game_state_line(s.status, s.player_valid);
        const auto player = [&](PlayerAction a) { player_request_status_ = game_->request_player_action(a) ? "Request queued" : "Request rejected"; };
        const auto vehicle = [&](VehicleAction a) { vehicle_request_status_ = game_->request_vehicle_action(a) ? "Request queued" : "Request rejected"; };
        if (!s.player_valid) note("Waiting for a valid player sample.");
        if (page_ == 1) {
            std::snprintf(section_title, sizeof(section_title), "Player / %s", edition); section(section_title);
            if (s.player_valid) {
                ImGui::Text("Health: %d / %d | Wanted: %d", s.health, s.max_health, s.wanted);
                ImGui::Text("Position: %.2f, %.2f, %.2f", s.x,s.y,s.z);
                ImGui::Text("Heading: %.1f", s.heading);
            }
            ImGui::BeginDisabled(!s.writes_enabled);
            pair_buttons("player_quick", "Restore health", "Clear wanted",
                [&]{player({ActionKind::Heal});}, [&]{player({ActionKind::ClearWanted});});
            ImGui::EndDisabled();
            bool god=god_toggle_.selected, visible=visible_toggle_.selected;
            if (ImGui::Checkbox("Invincible", &god)) god_toggle_.select(god);
            if (ImGui::Checkbox("Visible", &visible)) visible_toggle_.select(visible);
            if (god_toggle_.pending() || visible_toggle_.pending())
                note("Toggle selection retained; waiting for available gameplay/readback.");
            section("Health and orientation");
            ImGui::BeginDisabled(!s.player_valid || !s.writes_enabled);
            ImGui::SliderInt("Health target (%)", &enhanced_health_percent_, 1, 100);
            if (ImGui::Button("Apply health target", {-1,0})) {
                if (auto a=enhanced::features::health_action(s, enhanced_health_percent_)) player(*a);
            }
            note("The backend clamps health to its supported living-character range.");
            ImGui::BeginDisabled(s.in_vehicle);
            ImGui::SliderFloat("Heading (degrees)", &heading_, 0.f, 360.f, "%.1f");
            if (ImGui::Button("Use current heading", {-1,0}))
                heading_ = std::clamp(s.heading,0.f,360.f);
            if (ImGui::Button("Apply heading", {-1,0})) {
                if (auto a=enhanced::features::heading_action(s, heading_)) player(*a);
            }
            ImGui::EndDisabled();
            ImGui::EndDisabled();
            section("Armour and stamina");
            if(s.armour>=0)ImGui::Text("Armour: %d / %d",s.armour,s.max_armour);else note("Armour readback unavailable.");
            ImGui::BeginDisabled(!s.writes_enabled||!s.armour_write);
            v_armour_=std::clamp(v_armour_,0,std::max(0,s.max_armour));
            ImGui::SliderInt("Armour target",&v_armour_,0,std::max(0,s.max_armour));
            if(ImGui::Button("Apply armour"))player({ActionKind::SetArmour,false,float(v_armour_)});
            ImGui::SameLine();if(ImGui::Button("Full armour"))player({ActionKind::SetArmour,false,float(s.max_armour)});
            ImGui::EndDisabled();
            if(s.stamina_percent>=0)ImGui::Text("Sprint stamina: %.1f%%",s.stamina_percent);
            ImGui::BeginDisabled(!s.writes_enabled||!s.stamina_write);
            if(ImGui::Button("Restore stamina"))player({ActionKind::RestoreStamina});
            ImGui::EndDisabled();
            section("Protection and cleanup");
            ImGui::BeginDisabled(!s.writes_enabled||!s.ragdoll_available);
            bool rag=s.ragdoll_allowed;if(ImGui::Checkbox("Allow ragdoll",&rag))player({ActionKind::Ragdoll,rag});ImGui::EndDisabled();
            ImGui::BeginDisabled(!s.writes_enabled||!s.clean_available);if(ImGui::Button("Clean and dry player"))player({ActionKind::CleanPlayer});ImGui::EndDisabled();
            section("Wanted level");
            ImGui::BeginDisabled(!s.writes_enabled||!s.wanted_write);
            v_wanted_=std::clamp(v_wanted_,0,std::max(0,s.wanted_cap));
            ImGui::SliderInt("Wanted target",&v_wanted_,0,std::max(0,s.wanted_cap));
            if(ImGui::Button("Set wanted level"))player({ActionKind::SetWantedLevel,false,float(v_wanted_)});ImGui::EndDisabled();
            section("Movement modifiers", "One-shot native requests; reset to 1.0 before missions.");
            ImGui::BeginDisabled(!s.writes_enabled||!s.run_multiplier_write);
            ImGui::SliderFloat("Run multiplier",&v_run_multiplier_,1.f,1.49f,"%.2f");if(ImGui::Button("Apply run multiplier"))player({ActionKind::SetRunMultiplier,false,v_run_multiplier_});ImGui::SameLine();if(ImGui::Button("Reset run"))player({ActionKind::SetRunMultiplier,false,1.f});ImGui::EndDisabled();
            ImGui::BeginDisabled(!s.writes_enabled||!s.swim_multiplier_write);
            ImGui::SliderFloat("Swim multiplier",&v_swim_multiplier_,1.f,1.49f,"%.2f");if(ImGui::Button("Apply swim multiplier"))player({ActionKind::SetSwimMultiplier,false,v_swim_multiplier_});ImGui::SameLine();if(ImGui::Button("Reset swim"))player({ActionKind::SetSwimMultiplier,false,1.f});ImGui::EndDisabled();
            ImGui::BeginDisabled(!s.writes_enabled||!s.launch_player_available||s.in_vehicle||s.health<=0);
            ImGui::SliderFloat("Upward launch speed",&v_launch_speed_,2.f,15.f,"%.1f m/s");
            if(ImGui::Button("Launch player upward"))player({ActionKind::LaunchPlayer,false,v_launch_speed_});ImGui::EndDisabled();
            note("One-shot vertical velocity; fall damage still applies.");
            section("Camera perspective");
            const char* views[]={"Close third person","Medium third person","Far third person","First person"};
            const int modes[]={0,1,2,4};
            ImGui::BeginDisabled(!s.writes_enabled||!s.ped_camera_write);
            if(s.ped_camera>=0)ImGui::Text("Current on-foot view: %d",s.ped_camera);
            ImGui::Combo("On-foot view",&v_ped_camera_,views,4);if(ImGui::Button("Apply on-foot view"))player({ActionKind::SetPedCamera,false,float(modes[v_ped_camera_])});ImGui::EndDisabled();
            ImGui::BeginDisabled(!s.writes_enabled||!s.vehicle_camera_write);
            if(s.vehicle_camera>=0)ImGui::Text("Current vehicle view: %d",s.vehicle_camera);
            ImGui::Combo("Vehicle view",&v_vehicle_camera_,views,4);if(ImGui::Button("Apply vehicle view"))player({ActionKind::SetVehicleCamera,false,float(modes[v_vehicle_camera_])});ImGui::EndDisabled();
            section("Story Mode cash");
            if(s.story_cash_dollars>=0)ImGui::Text("Current protagonist cash: $%d",s.story_cash_dollars);
            ImGui::BeginDisabled(!s.writes_enabled||!s.story_cash_write);
            if(ImGui::Button("Copy current cash"))v_cash_target_=s.story_cash_dollars;
            if(ImGui::InputInt("Cash target (dollars)",&v_cash_target_))v_cash_target_=std::clamp(v_cash_target_,0,2000000000);
            if(ImGui::Button("Set protagonist cash")){PlayerAction a{ActionKind::SetStoryCash};a.amount=v_cash_target_;player(a);}ImGui::EndDisabled();
            note("Only Michael, Franklin and Trevor Story Mode cash is supported. Keep a separate save before editing persistent values.");
            section("Current weapon ammunition");
            if(s.current_weapon)ImGui::Text("Weapon: %08X | Ammo: %d",s.current_weapon,s.current_ammo);
            ImGui::BeginDisabled(!s.writes_enabled||!s.current_ammo_write);
            if(ImGui::InputInt("Ammo target",&v_ammo_))v_ammo_=std::clamp(v_ammo_,0,9999);
            if(ImGui::Button("Set current weapon ammo")){PlayerAction a{ActionKind::SetCurrentAmmo,false,float(v_ammo_)};a.target_hash=s.current_weapon;player(a);}ImGui::EndDisabled();
            if(ImGui::CollapsingHeader("Weapon inventory")){
                note("Inspect, add, remove or refill a selected weapon from the reference catalogue. Availability is checked in the game; inspections are on demand.");
                v_weapon_filter_.Draw("Search weapon names");
                if(ImGui::BeginChild("weapon_catalogue",{0,180},ImGuiChildFlags_Borders)){
                    for(unsigned i=0;i<v_player::weapon_names.size();++i){const auto name=v_player::weapon_names[i];if(v_weapon_filter_.PassFilter(name.data())&&ImGui::Selectable(name.data(),v_weapon_index_==int(i)))v_weapon_index_=int(i);}
                }ImGui::EndChild();
                const auto hash=v_player::scenario_hash(v_player::weapon_names[unsigned(v_weapon_index_)]);
                const auto& read=s.inspected_weapon;
                if(read.hash==hash){ImGui::Text("Last inspected: %s | Ammo %d | Capacity %d",read.owned?"Owned":"Not owned",read.ammo,read.capacity);}
                const auto weapon_action=[&](ActionKind k){PlayerAction a{k};a.target_hash=hash;player(a);};
                ImGui::BeginDisabled(!s.writes_enabled||!s.weapon_inventory_available);
                if(ImGui::Button("Inspect weapon"))weapon_action(ActionKind::InspectWeapon);
                if(ImGui::Button("Add selected weapon"))weapon_action(ActionKind::GrantWeapon);
                if(ImGui::Button("Refill selected weapon"))weapon_action(ActionKind::RefillSelectedWeapon);
                if(ImGui::Button("Remove selected weapon"))weapon_action(ActionKind::RemoveWeapon);
                ImGui::EndDisabled();
                note("Adding a weapon starts with zero ammo; refill separately. Removing a weapon does not preserve its attachments.");
                section("Attachments and tint", "Use a game component identifier or hexadecimal hash. Compatibility and ownership are checked on the game thread.");
                ImGui::InputTextWithHint("##weapon_component","Component name or 0x hash",v_weapon_component_,sizeof(v_weapon_component_));
                std::string_view input(v_weapon_component_);uint32_t component=0;
                if(input.size()>2&&input.substr(0,2)=="0x"){auto r=std::from_chars(input.data()+2,input.data()+input.size(),component,16);if(r.ec!=std::errc{}||r.ptr!=input.data()+input.size())component=0;}
                else if(!input.empty()&&std::all_of(input.begin(),input.end(),[](unsigned char c){return std::isalnum(c)||c=='_';}))component=v_player::scenario_hash(input);
                const auto component_action=[&](ActionKind k,bool on=false){PlayerAction a{k,on};a.target_hash=hash;a.component_hash=component;player(a);};
                const auto& cr=s.inspected_component;if(cr.weapon==hash&&cr.component==component&&component)ImGui::Text("Component: %s / %s",cr.compatible?"Compatible":"Incompatible",cr.installed?"Installed":"Not installed");
                ImGui::BeginDisabled(!s.writes_enabled||!s.weapon_customization_available||!component);
                if(ImGui::Button("Inspect component"))component_action(ActionKind::InspectWeaponComponent);
                if(ImGui::Button("Install component"))component_action(ActionKind::SetWeaponComponent,true);ImGui::SameLine();if(ImGui::Button("Remove component"))component_action(ActionKind::SetWeaponComponent,false);ImGui::EndDisabled();
                ImGui::BeginDisabled(!s.writes_enabled||!s.weapon_customization_available||read.hash!=hash||!read.owned||read.tint_count<=0);
                if(read.hash==hash&&read.tint_count>0)ImGui::Text("Tint: %d of %d",read.tint,read.tint_count);
                v_weapon_tint_=std::clamp(v_weapon_tint_,0,std::max(0,read.tint_count-1));ImGui::SliderInt("Tint target",&v_weapon_tint_,0,std::max(0,read.tint_count-1));
                if(ImGui::Button("Apply tint")){PlayerAction a{ActionKind::SetWeaponTint,false,float(v_weapon_tint_)};a.target_hash=hash;player(a);}ImGui::EndDisabled();
                section("Saved loadouts", "Build up to eight weapons with ammo, tint and explicitly selected attachments. Applying does not remove other weapons or attachments; shared ammo pools and partial failures can affect results.");
                const auto loadout_path=assets_.parent_path()/(game_->identity().target==GameTarget::GtaVLegacy?"legacy-weapon-loadouts.cfg":"enhanced-weapon-loadouts.cfg");
                if(!v_loadout_attempted_){v_loadout_attempted_=true;v_loadout_loaded_=v_player::load_loadouts(loadout_path,v_loadout_library_);}
                if(!v_loadout_loaded_)note("Loadout library load failed; disk writes disabled until reload succeeds.");
                if(ImGui::Button("New loadout")){v_loadout_draft_={};v_loadout_entry_=0;}
                ImGui::BeginDisabled(v_loadout_draft_.count>=v_loadout_draft_.weapons.size());
                if(ImGui::Button("Add selected weapon to loadout")){auto next=v_loadout_draft_;auto& w=next.weapons[next.count++];w.hash=hash;if(read.hash==hash&&read.owned){w.ammo=std::max(0,read.ammo);w.tint=read.tint;}if(v_player::LoadoutCodec::valid(next)){v_loadout_draft_=next;v_loadout_entry_=int(next.count-1);}else v_loadout_status_="Duplicate or invalid weapon";}
                ImGui::EndDisabled();
                for(unsigned i=0;i<v_loadout_draft_.count;++i){ImGui::PushID(int(i)+6000);const auto& w=v_loadout_draft_.weapons[i];std::string label;for(auto name:v_player::weapon_names)if(v_player::scenario_hash(name)==w.hash){label=name;break;}if(label.empty())label=std::to_string(w.hash);if(ImGui::Selectable(label.c_str(),v_loadout_entry_==int(i)))v_loadout_entry_=int(i);ImGui::PopID();}
                if(v_loadout_draft_.count){v_loadout_entry_=std::clamp(v_loadout_entry_,0,int(v_loadout_draft_.count-1));auto& w=v_loadout_draft_.weapons[unsigned(v_loadout_entry_)];
                    if(ImGui::InputInt("Loadout ammo",&w.ammo))w.ammo=std::clamp(w.ammo,0,100000);
                    if(ImGui::InputInt("Loadout tint (-1 keeps current)",&w.tint))w.tint=std::clamp(w.tint,-1,255);
                    ImGui::BeginDisabled(!component||w.count>=w.components.size());if(ImGui::Button("Add component to loadout weapon")){if(std::find(w.components.begin(),w.components.begin()+w.count,component)==w.components.begin()+w.count)w.components[w.count++]=component;}ImGui::EndDisabled();
                    for(unsigned j=0;j<w.count;++j){ImGui::PushID(int(j)+7000);ImGui::Text("Component %08X",w.components[j]);ImGui::SameLine();bool remove=ImGui::SmallButton("Remove##loadoutcomp");ImGui::PopID();if(remove){for(unsigned k=j+1;k<w.count;++k)w.components[k-1]=w.components[k];--w.count;break;}}
                    if(ImGui::Button("Remove weapon from draft")){for(unsigned j=unsigned(v_loadout_entry_)+1;j<v_loadout_draft_.count;++j)v_loadout_draft_.weapons[j-1]=v_loadout_draft_.weapons[j];v_loadout_draft_.weapons[--v_loadout_draft_.count]={};v_loadout_entry_=0;}
                }
                ImGui::InputText("Loadout name",v_loadout_name_,sizeof(v_loadout_name_));ImGui::BeginDisabled(!v_loadout_loaded_||!v_player::LoadoutCodec::valid(v_loadout_draft_));
                if(ImGui::Button("Save named loadout"))v_loadout_status_=v_loadout_library_.put("Local",v_loadout_name_,v_loadout_draft_)&&v_player::save_loadouts(loadout_path,v_loadout_library_)?"Saved loadout":"Save failed";ImGui::EndDisabled();
                for(const auto& e:v_loadout_library_.list()){ImGui::PushID(e.name.c_str());if(ImGui::Selectable(e.name.c_str())){v_loadout_draft_=e.value;v_loadout_entry_=0;std::snprintf(v_loadout_name_,sizeof(v_loadout_name_),"%s",e.name.c_str());}ImGui::PopID();}
                ImGui::BeginDisabled(!v_loadout_loaded_||!v_loadout_library_.find("Local",v_loadout_name_));if(ImGui::Button("Delete loadout")){v_loadout_library_.erase("Local",v_loadout_name_);v_loadout_status_=v_player::save_loadouts(loadout_path,v_loadout_library_)?"Deleted":"Save failed";}ImGui::EndDisabled();
                if(ImGui::Button("Reload loadouts")){v_loadout_loaded_=v_player::load_loadouts(loadout_path,v_loadout_library_);v_loadout_status_=v_loadout_loaded_?"Reloaded":"Reload failed";}
                ImGui::BeginDisabled(!s.writes_enabled||!s.weapon_customization_available||!v_player::LoadoutCodec::valid(v_loadout_draft_));if(ImGui::Button("Apply loadout")){PlayerAction a{ActionKind::ApplyLoadout};a.loadout=v_loadout_draft_;player(a);}ImGui::EndDisabled();
                ImGui::TextWrapped("%s",v_loadout_status_);

            }
            section("Live clothing components", "Read the selected slot before editing. Complete outfits and props are below.");
            const char* slot_names[]={"Head","Masks","Hair","Torso","Legs","Bags","Shoes","Accessories","Undershirt","Armour","Decals","Tops"};
            ImGui::Combo("Component",&v_clothing_slot_,slot_names,12);
            const auto& clothing=s.clothing[static_cast<unsigned>(v_clothing_slot_)];
            ImGui::BeginDisabled(!s.writes_enabled||!s.clothing_write);
            if(ImGui::Button("Inspect selected component"))player({ActionKind::InspectClothing,false,float(v_clothing_slot_)});
            if(clothing.drawable>=0){ImGui::Text("Last read: drawable %d, texture %d (of %d drawables)",clothing.drawable,clothing.texture,clothing.count);
                if(ImGui::Button("Copy inspected values")){v_clothing_draw_=clothing.drawable;v_clothing_texture_=clothing.texture;}}
            if(ImGui::InputInt("Drawable",&v_clothing_draw_))v_clothing_draw_=std::clamp(v_clothing_draw_,0,4095);
            if(ImGui::InputInt("Texture",&v_clothing_texture_))v_clothing_texture_=std::clamp(v_clothing_texture_,0,4095);
            if(ImGui::Button("Apply component"))player({ActionKind::SetClothingComponent,false,float(v_clothing_slot_),float(v_clothing_draw_),float(v_clothing_texture_)});
            ImGui::EndDisabled();
            ImGui::TextWrapped("%s | %s", player_request_status_, s.action_status);
            if(ImGui::CollapsingHeader("Model changer")){
                note("Changing models can reset appearance, weapons and story-specific state. Use outside missions and remember the current model first.");
                if(s.model)ImGui::Text("Current model: %08X",s.model);
                ImGui::BeginDisabled(!s.player_valid||!s.model);if(ImGui::Button("Remember current model"))v_original_model_=s.model;ImGui::EndDisabled();
                if(!entity_catalog_read_){entity_catalog_read_=true;const auto root=assets_.parent_path();const bool p=entity_catalog_.load(root/"PedList.ini",false),o=entity_catalog_.load(root/"ObjectList.ini",true);entity_catalog_ok_=p&&o;}
                ImGui::InputTextWithHint("##model_search","Search character models",v_model_search_,sizeof(v_model_search_));
                const auto query=v_vehicle::fold_model(v_model_search_);
                auto select_model=[&](std::string_view model){if(model.find(query)==std::string_view::npos)return;const std::string value(model);if(ImGui::Selectable(value.c_str(),v_model_target_==v_player::scenario_hash(model))){v_model_target_=v_player::scenario_hash(model);std::snprintf(v_model_name_,sizeof(v_model_name_),"%s",value.c_str());}};
                if(ImGui::BeginChild("character_catalog",{0,160},ImGuiChildFlags_Borders)){
                    for(auto name:{"player_zero","player_one","player_two","mp_m_freemode_01","mp_f_freemode_01"})select_model(name);
                    for(const auto& name:entity_catalog_.peds)select_model(name);
                    for(const auto& name:entity_catalog_.animals)select_model(name);
                }ImGui::EndChild();
                ImGui::InputText("Model name",v_model_name_,sizeof(v_model_name_));
                if(ImGui::Button("Hash model name")&&v_vehicle::valid_model_name(v_model_name_))v_model_target_=v_player::scenario_hash(v_model_name_);
                ImGui::InputScalar("Target model (hex)",ImGuiDataType_U32,&v_model_target_,nullptr,nullptr,"%08X",ImGuiInputTextFlags_CharsHexadecimal);
                ImGui::BeginDisabled(!s.writes_enabled||!s.model_change_available||s.in_vehicle||s.player_stream_busy);
                if(ImGui::Button("Change character model")){PlayerAction a{ActionKind::ChangeModel};a.target_hash=v_model_target_;player(a);}
                ImGui::BeginDisabled(!v_original_model_||v_original_model_==s.model);
                if(ImGui::Button("Restore remembered model")){PlayerAction a{ActionKind::ChangeModel};a.target_hash=v_original_model_;player(a);}ImGui::EndDisabled();ImGui::EndDisabled();
                ImGui::BeginDisabled(!s.player_stream_busy);if(ImGui::Button("Cancel model streaming"))player({ActionKind::CancelPlayerStream});ImGui::EndDisabled();
                ImGui::TextWrapped("%s",s.player_stream_status);
            }
            if(ImGui::CollapsingHeader("Complete wardrobe"))draw_enhanced_wardrobe(s);
            if(ImGui::CollapsingHeader("Hair and face overlays")){
                note("Supported on GTA V freemode character models. Changes are dispatched, not visually confirmed.");
                ImGui::BeginDisabled(!s.writes_enabled||!s.hair_tint_available||s.in_vehicle);
                const int max_tint=std::max(0,s.hair_tint_count-1);v_hair_tint_=std::clamp(v_hair_tint_,0,max_tint);v_hair_highlight_=std::clamp(v_hair_highlight_,0,max_tint);
                ImGui::SliderInt("Hair tint",&v_hair_tint_,0,max_tint);ImGui::SliderInt("Highlight tint",&v_hair_highlight_,0,max_tint);
                if(ImGui::Button("Apply hair tint"))player({ActionKind::SetHairTint,false,float(v_hair_tint_),float(v_hair_highlight_)});ImGui::EndDisabled();
                ImGui::BeginDisabled(!s.writes_enabled||!s.head_overlay_available||s.in_vehicle);
                const char* overlays[]={"Blemishes","Facial hair","Eyebrows","Ageing","Makeup","Blush","Complexion","Sun damage","Lipstick","Moles / freckles","Chest hair","Body blemishes","Additional blemishes"};
                ImGui::Combo("Overlay",&v_overlay_slot_,overlays,13);if(ImGui::InputInt("Overlay index (255 clears)",&v_overlay_index_))v_overlay_index_=std::clamp(v_overlay_index_,0,255);
                ImGui::SliderFloat("Opacity",&v_overlay_opacity_,0.f,1.f);if(ImGui::Button("Apply overlay"))player({ActionKind::SetHeadOverlay,false,float(v_overlay_slot_),float(v_overlay_index_),v_overlay_opacity_});ImGui::EndDisabled();
                const int tint_type=v_player::overlay_type(v_overlay_slot_),tint_count=tint_type==1?s.hair_tint_count:tint_type==2?s.makeup_tint_count:0;
                ImGui::BeginDisabled(!s.writes_enabled||!s.overlay_tint_available||s.in_vehicle||s.player_stream_busy||tint_count<=0);
                const int tint_max=std::max(0,tint_count-1);v_overlay_primary_=std::clamp(v_overlay_primary_,0,tint_max);v_overlay_secondary_=std::clamp(v_overlay_secondary_,0,tint_max);
                ImGui::SliderInt("Primary overlay colour",&v_overlay_primary_,0,tint_max);ImGui::SliderInt("Secondary overlay colour",&v_overlay_secondary_,0,tint_max);
                if(ImGui::Button("Apply overlay colours"))player({ActionKind::SetOverlayTint,false,float(v_overlay_slot_),float(v_overlay_primary_),float(v_overlay_secondary_)});ImGui::EndDisabled();
                ImGui::BeginDisabled(!s.writes_enabled||!s.face_feature_available||s.in_vehicle);
                const char* face[]={"Nose width","Nose peak height","Nose peak length","Nose bone height","Nose peak lowering","Nose bone twist","Eyebrow height","Eyebrow depth","Cheekbone height","Cheekbone width","Cheek width","Eye opening","Lip thickness","Jaw width","Jaw height","Chin height","Chin length","Chin width","Chin cleft","Neck thickness"};
                ImGui::Combo("Face feature",&v_face_feature_,face,20);ImGui::SliderFloat("Feature amount",&v_face_amount_,-1.f,1.f);
                if(ImGui::Button("Apply face feature"))player({ActionKind::SetFaceFeature,false,float(v_face_feature_),v_face_amount_});ImGui::EndDisabled();
                ImGui::BeginDisabled(!s.writes_enabled||!s.eye_colour_available||s.in_vehicle);if(s.eye_colour>=0)ImGui::Text("Current eye colour: %d",s.eye_colour);ImGui::SliderInt("Eye colour",&v_eye_colour_,0,31);if(ImGui::Button("Apply eye colour"))player({ActionKind::SetEyeColour,false,float(v_eye_colour_)});ImGui::EndDisabled();
            }
            if(ImGui::CollapsingHeader("Heritage")){
                note("Two-parent blend for freemode characters. Applying can alter existing facial features.");
                ImGui::BeginDisabled(!s.writes_enabled||!s.heritage_available||s.in_vehicle||s.player_stream_busy);
                ImGui::SliderInt("Shape parent 1",&v_heritage_.shape_first,0,45);ImGui::SliderInt("Shape parent 2",&v_heritage_.shape_second,0,45);
                ImGui::SliderInt("Skin parent 1",&v_heritage_.skin_first,0,45);ImGui::SliderInt("Skin parent 2",&v_heritage_.skin_second,0,45);
                ImGui::SliderFloat("Shape mix",&v_heritage_.shape_mix,0.f,1.f);ImGui::SliderFloat("Skin mix",&v_heritage_.skin_mix,0.f,1.f);
                if(ImGui::Button("Apply heritage")){PlayerAction a{ActionKind::SetHeritage};a.heritage=v_heritage_;player(a);}ImGui::EndDisabled();
            }
            if(ImGui::CollapsingHeader("Tattoos")){
                note("Model-specific catalogue. The engine must confirm the decoration zone before application. Clearing removes all decorations except scars, including ones not applied by Aurora.");
                const char* zones[]={"All regions","Torso","Head","Left arm","Right arm","Left leg","Right leg"};int filter_zone=v_tattoo_zone_+1;
                if(ImGui::Combo("Region",&filter_zone,zones,7))v_tattoo_zone_=filter_zone-1;
                v_tattoo_filter_.Draw("Search tattoos");
                ImGui::BeginDisabled(!s.writes_enabled||!s.tattoo_available||s.in_vehicle||s.player_stream_busy);
                if(ImGui::BeginListBox("##tattoos",ImVec2(-1,180))){
                    for(unsigned i=0;i<v_player::tattoos.size();++i){const auto& t=v_player::tattoos[i];if(v_player::tattoo_overlay(t,s.model).empty()||(v_tattoo_zone_>=0&&t.zone!=v_tattoo_zone_)||(!v_tattoo_filter_.PassFilter(t.name.data())&&!v_tattoo_filter_.PassFilter(t.collection.data())))continue;
                        ImGui::PushID(int(i));std::string label=std::string(t.name)+" ["+std::string(t.collection)+"]";if(ImGui::Selectable(label.c_str(),v_tattoo_selected_==int(i)))v_tattoo_selected_=int(i);ImGui::PopID();}
                    ImGui::EndListBox();}
                ImGui::BeginDisabled(v_tattoo_selected_<0||v_tattoo_selected_>=int(v_player::tattoos.size())||(v_tattoo_selected_>=0&&v_tattoo_selected_<int(v_player::tattoos.size())&&v_player::tattoo_overlay(v_player::tattoos[size_t(v_tattoo_selected_)],s.model).empty()));
                if(ImGui::Button("Apply selected tattoo"))player({ActionKind::ApplyTattoo,false,float(v_tattoo_selected_)});ImGui::EndDisabled();ImGui::EndDisabled();
                section("Saved tattoo sets", "Build named sets from catalogue entries. Applying is additive; existing tattoos cannot be read back.");
                const auto tattoo_path=assets_.parent_path()/(game_->identity().target==GameTarget::GtaVLegacy?"legacy-tattoo-sets.cfg":"enhanced-tattoo-sets.cfg");
                if(!v_tattoo_attempted_){v_tattoo_attempted_=true;v_tattoo_loaded_=v_player::load_tattoos(tattoo_path,v_tattoo_library_);}
                if(!v_tattoo_loaded_)note("Tattoo library load failed; disk overwrite disabled until a successful reload.");
                if(ImGui::Button("New set for current model")){v_tattoo_draft_={};v_tattoo_draft_.model=s.model;}
                ImGui::Text("Draft model: %08X | %u / 32 entries",v_tattoo_draft_.model,v_tattoo_draft_.count);
                ImGui::BeginDisabled(v_tattoo_selected_<0||v_tattoo_selected_>=int(v_player::tattoos.size())||v_tattoo_draft_.model!=s.model||v_tattoo_draft_.count>=v_tattoo_draft_.indices.size());
                if(ImGui::Button("Add selected to set")){auto next=v_tattoo_draft_;next.indices[next.count++]=unsigned(v_tattoo_selected_);if(v_player::valid_tattoo_set(next)){v_tattoo_draft_=next;v_tattoo_status_="Added";}else v_tattoo_status_="Duplicate or incompatible tattoo";}
                ImGui::EndDisabled();
                for(unsigned i=0;i<v_tattoo_draft_.count;++i){ImGui::PushID(int(i)+5000);ImGui::TextUnformatted(v_player::tattoos[v_tattoo_draft_.indices[i]].name.data());ImGui::SameLine();bool remove=ImGui::SmallButton("Remove##set");ImGui::PopID();if(remove){for(unsigned j=i+1;j<v_tattoo_draft_.count;++j)v_tattoo_draft_.indices[j-1]=v_tattoo_draft_.indices[j];--v_tattoo_draft_.count;break;}}
                ImGui::InputText("Set name",v_tattoo_set_name_,sizeof(v_tattoo_set_name_));
                ImGui::BeginDisabled(!v_player::valid_tattoo_set(v_tattoo_draft_)||!v_tattoo_loaded_);
                if(ImGui::Button("Save named set")){v_tattoo_status_=v_tattoo_library_.put("Local",v_tattoo_set_name_,v_tattoo_draft_)&&v_player::save_tattoos(tattoo_path,v_tattoo_library_)?"Saved tattoo set":"Save failed";}ImGui::EndDisabled();
                for(const auto& e:v_tattoo_library_.list()){ImGui::PushID(e.name.c_str());if(ImGui::Selectable(e.name.c_str())){v_tattoo_draft_=e.value;std::snprintf(v_tattoo_set_name_,sizeof(v_tattoo_set_name_),"%s",e.name.c_str());}ImGui::PopID();}
                ImGui::BeginDisabled(!v_tattoo_loaded_||!v_tattoo_library_.find("Local",v_tattoo_set_name_));if(ImGui::Button("Delete named set")){v_tattoo_library_.erase("Local",v_tattoo_set_name_);v_tattoo_status_=v_player::save_tattoos(tattoo_path,v_tattoo_library_)?"Deleted":"Save failed";}ImGui::EndDisabled();
                if(ImGui::Button("Reload tattoo library")){v_tattoo_loaded_=v_player::load_tattoos(tattoo_path,v_tattoo_library_);v_tattoo_status_=v_tattoo_loaded_?"Reloaded":"Reload failed";}
                ImGui::BeginDisabled(!s.writes_enabled||!s.tattoo_available||s.in_vehicle||s.player_stream_busy||v_tattoo_draft_.model!=s.model||!v_player::valid_tattoo_set(v_tattoo_draft_));
                if(ImGui::Button("Apply tattoo set (additive)")){PlayerAction a{ActionKind::ApplyTattooSet};a.tattoo_set=v_tattoo_draft_;player(a);}ImGui::EndDisabled();
                ImGui::TextWrapped("%s",v_tattoo_status_);
                ImGui::BeginDisabled(!s.writes_enabled||!s.tattoo_clear_available||s.in_vehicle||s.player_stream_busy);ImGui::Checkbox("Confirm clearing all decorations except scars",&v_confirm_tattoo_clear_);ImGui::BeginDisabled(!v_confirm_tattoo_clear_);
                if(ImGui::Button("Clear decorations (leave scars)")){player({ActionKind::ClearTattoos});v_confirm_tattoo_clear_=false;}ImGui::EndDisabled();ImGui::EndDisabled();
            }
            if(ImGui::CollapsingHeader("Activities and scenarios"))draw_enhanced_activities();
            note("Additional weapon, movement, camera and inventory features remain incomplete.");
        } else if (page_ == 2) {
            std::snprintf(section_title, sizeof(section_title), "Current vehicle / %s", edition); section(section_title);
            if (s.vehicle_valid) {
                ImGui::Text("Model: %08llX", static_cast<unsigned long long>(s.vehicle_model));
                ImGui::Text("Speed: %.1f km/h", s.vehicle_speed*3.6f);
                ImGui::Text("Engine: %.1f | Body: %.1f", s.engine_health,s.body_health);
            }
            const char* tabs[]={"Maintenance","Mod Shop","Spawner","Saved tuning","Auto Drive"};
            tab_row("gta_v_vehicle_tabs",tabs,5,v_vehicle_tab_);
            if(v_vehicle_tab_==0){
                ImGui::BeginDisabled(!s.vehicle_valid || !s.vehicle_controls);
                pair_buttons("vehicle_quick", "Repair", "Wash",
                    [&]{vehicle({VehicleKind::Repair});}, [&]{vehicle({VehicleKind::Wash});});
                ImGui::SliderInt("Dirt target (%)", &enhanced_dirt_percent_, 0, 100);
                if (ImGui::Button("Apply dirt level", {-1,0})) {
                    if (auto a=enhanced::features::dirt_action(s, enhanced_dirt_percent_)) vehicle(*a);
                }
                ImGui::EndDisabled();
            } else if(v_vehicle_tab_==1){
                section("Performance and bodywork");
                ImGui::BeginDisabled(!s.vehicle_valid||!s.vehicle_controls);
                if(ImGui::Button("Max performance",{-1,0})) vehicle({VehicleKind::MaxPerformance});
                ImGui::Checkbox("Turbo target",&v_turbo_);
                ImGui::SameLine();if(ImGui::Button("Apply turbo")) vehicle({VehicleKind::Turbo,v_turbo_});
                if(ImGui::Button("Read current modifications",{-1,0}))vehicle({VehicleKind::InspectMods});
                const bool inspected=s.mods.valid&&s.mods.vehicle==s.vehicle_low;
                if(ImGui::BeginCombo("Modification slot",v_vehicle::mod_names[v_mod_slot_])){for(int i=0;i<50;++i){if(!v_vehicle::slot_valid(i))continue;if(inspected&&s.mods.counts[i]==0)continue;char text[96];std::snprintf(text,sizeof(text),"%d - %s",i,v_vehicle::mod_names[i]);if(ImGui::Selectable(text,v_mod_slot_==i)){v_mod_slot_=i;v_mod_index_=0;}}ImGui::EndCombo();}
                const int count=inspected?s.mods.counts[v_mod_slot_]:-1;
                if(count>0){ImGui::Text("Available: %d | Installed: %d",count,s.mods.selections[v_mod_slot_]);v_mod_index_=std::clamp(v_mod_index_,-1,count-1);ImGui::SliderInt("Modification index (-1 = stock)",&v_mod_index_,-1,count-1);}
                else if(ImGui::InputInt("Modification index (-1 = stock)",&v_mod_index_))v_mod_index_=std::clamp(v_mod_index_,-1,1024);
                auto tune=[&](VehicleKind kind,int selection,int slot=0,bool on=false){VehicleAction a{kind};a.slot=slot;a.selection=selection;a.on=on;vehicle(a);};
                if(v_mod_slot_==23||v_mod_slot_==24)ImGui::Checkbox("Custom tyres",&v_custom_tyres_);
                ImGui::BeginDisabled(count==0);
                if(ImGui::Button("Apply modification",{-1,0}))tune(VehicleKind::ModSlot,v_mod_index_,v_mod_slot_,v_custom_tyres_);
                if(ImGui::Button("Restore stock for selected slot",{-1,0}))tune(VehicleKind::ModSlot,-1,v_mod_slot_);
                ImGui::EndDisabled();
                section("Exterior");
                const auto style_combo=[](const char* label,int& selected,const auto& choices){
                    const char* preview="Select";for(const auto& item:choices)if(item.id==selected)preview=item.label.data();
                    if(ImGui::BeginCombo(label,preview)){for(const auto& item:choices)if(ImGui::Selectable(item.label.data(),selected==item.id))selected=item.id;ImGui::EndCombo();}
                };
                style_combo("Wheel type",v_wheel_type_,enhanced::features::vehicle::wheel_styles);
                if(ImGui::Button("Apply wheel type",{-1,0}))tune(VehicleKind::WheelType,v_wheel_type_);
                style_combo("Window tint",v_tint_,enhanced::features::vehicle::window_tints);
                if(ImGui::Button("Apply window tint",{-1,0}))tune(VehicleKind::WindowTint,v_tint_);
                if(ImGui::InputInt("Livery index",&v_livery_))v_livery_=std::clamp(v_livery_,0,1024);
                if(ImGui::Button("Apply livery",{-1,0}))tune(VehicleKind::Livery,v_livery_);
                if(ImGui::Button("Use captured exterior values",{-1,0})&&inspected){
                    if(s.mods.primary>=0){v_primary_=s.mods.primary;v_secondary_=s.mods.secondary;}
                    if(s.mods.pearl>=0){v_pearl_=s.mods.pearl;v_wheel_colour_=s.mods.wheel_colour;}
                    if(s.mods.plate>=0)v_plate_=s.mods.plate;
                    if(s.mods.tyre_smoke>=0)v_smoke_=s.mods.tyre_smoke!=0;
                    if(s.mods.xenon>=0)v_xenon_=s.mods.xenon!=0;
                    if(s.mods.wheel_variation[0]>=0)v_custom_tyres_=s.mods.wheel_variation[0]!=0;
                }
                ImGui::SliderInt("Primary colour index",&v_primary_,0,255);
                ImGui::SliderInt("Secondary colour index",&v_secondary_,0,255);
                if(ImGui::Button("Apply indexed paint",{-1,0}))tune(VehicleKind::PaintColours,v_secondary_,v_primary_);
                ImGui::SliderInt("Pearlescent index",&v_pearl_,0,255);
                ImGui::SliderInt("Wheel colour index",&v_wheel_colour_,0,255);
                if(ImGui::Button("Apply extra colours",{-1,0}))tune(VehicleKind::ExtraColours,v_wheel_colour_,v_pearl_);
                ImGui::SliderInt("Plate style",&v_plate_,0,12);
                if(ImGui::Button("Apply plate style",{-1,0}))tune(VehicleKind::PlateStyle,v_plate_);
                ImGui::SliderInt("Extra ID",&v_extra_id_,0,20);
                if(inspected)ImGui::TextDisabled("Captured extra: %s",s.mods.extras[v_extra_id_]<0?"Unavailable":s.mods.extras[v_extra_id_]?"On":"Off");
                ImGui::Checkbox("Extra enabled",&v_extra_on_);
                if(ImGui::Button("Apply extra",{-1,0}))tune(VehicleKind::VehicleExtra,0,v_extra_id_,v_extra_on_);
                ImGui::Checkbox("Tyre smoke",&v_smoke_);ImGui::SameLine();if(ImGui::Button("Apply smoke"))tune(VehicleKind::ToggleVehicleMod,0,20,v_smoke_);
                ImGui::Checkbox("Xenon",&v_xenon_);ImGui::SameLine();if(ImGui::Button("Apply xenon"))tune(VehicleKind::ToggleVehicleMod,0,22,v_xenon_);
                ImGui::EndDisabled();
                note("Select a modification index supported by the current vehicle. Changes require driver position and readback confirmation.");
            } else if(v_vehicle_tab_==4){draw_auto_drive();
            } else if(v_vehicle_tab_==3){draw_tuning_library(s);
            } else {
                section("Local vehicle spawner");
                using namespace enhanced::features::vehicle;
                ImGui::InputTextWithHint("##v_spawn_search","Search name, manufacturer or model",v_spawn_search_,sizeof(v_spawn_search_));
                auto filter_combo=[](const char* label,int& value,const auto& options){
                    if(ImGui::BeginCombo(label,value<0?"All":options[value].data())){
                        if(ImGui::Selectable("All",value<0))value=-1;
                        for(int i=0;i<static_cast<int>(std::size(options));++i)if(ImGui::Selectable(options[i].data(),value==i))value=i;
                        ImGui::EndCombo();
                    }
                };
                filter_combo("Class",v_spawn_class_,model_classes);
                filter_combo("Update",v_spawn_update_,model_updates);
                const char* scopes[]={"All models","Favourites","Recently spawned"};
                ImGui::Combo("Show",&v_spawn_scope_,scopes,3);
                const auto active_reference=identity.target==GameTarget::GtaVLegacy ? ModelReference::Legacy : ModelReference::Enhanced;
                ImGui::Checkbox("Current edition reference only",&v_spawn_current_reference_only_);
                const auto reference=v_spawn_current_reference_only_ ? active_reference : ModelReference::All;
                ImGui::TextDisabled("%s reference catalogue",edition);
                const auto query=enhanced::features::fold(std::string(v_spawn_search_));
                std::vector<int> matches;
                for(int i=0;i<static_cast<int>(model_names.size());++i){
                    const auto& m=model_metadata[i];
                    if(!metadata_matches(m,query,v_spawn_class_,v_spawn_update_,reference))continue;
                    const auto key=v_vehicle::model_hash(m.model);
                    if(v_spawn_scope_==1&&!has_model(favourite_models_,key))continue;
                    if(v_spawn_scope_==2&&!has_model(recent_models_,key))continue;
                    matches.push_back(i);
                }
                if(v_spawn_scope_==2)std::stable_sort(matches.begin(),matches.end(),[&](int a,int b){
                    return std::find(recent_models_.begin(),recent_models_.end(),v_vehicle::model_hash(model_names[a]))<std::find(recent_models_.begin(),recent_models_.end(),v_vehicle::model_hash(model_names[b]));
                });
                ImGui::TextDisabled("%zu / %zu models",matches.size(),reference_catalogue_count(reference));
                if(ImGui::BeginChild("##v_spawn_models",{0,170},ImGuiChildFlags_Borders)){
                    ImGuiListClipper clipper;clipper.Begin(static_cast<int>(matches.size()));
                    while(clipper.Step())for(int j=clipper.DisplayStart;j<clipper.DisplayEnd;++j){
                        const int i=matches[j]; const auto& m=model_metadata[i];
                        std::string label=std::string(m.display)+" ("+std::string(m.model)+")";
                        ImGui::PushID(i);
                        if(ImGui::Selectable(label.c_str(),v_spawn_selected_==i))v_spawn_selected_=i;
                        ImGui::PopID();
                    }
                }ImGui::EndChild();
                const bool selection_visible=std::find(matches.begin(),matches.end(),v_spawn_selected_)!=matches.end();
                if(!selection_visible) {
                    note(matches.empty()?"No models match the current filters.":"Select a vehicle from the filtered list.");
                } else {
                const auto& selected=model_metadata[static_cast<std::size_t>(v_spawn_selected_)];
                ImGui::Text("Selected: %s (%s)",selected.display.data(),selected.model.data());
                ImGui::TextDisabled("%s | %s",selected.manufacturer.data(),model_classes[selected.vehicle_class].data());
                ImGui::TextWrapped("Legacy reference: %s | Enhanced reference: %s",
                    in_reference(selected.model,ModelReference::Legacy)?"listed":"not listed",
                    in_reference(selected.model,ModelReference::Enhanced)?"listed":"not listed");
                note("Reference membership is not confirmed in-game availability. Existing spawn validation still applies.");
                const auto selected_key=v_vehicle::model_hash(selected.model);
                if(ImGui::Button(has_model(favourite_models_,selected_key)?"Remove favourite":"Add favourite",{-1,0})){
                    toggle_favourite(favourite_models_,selected_key);store_preferences();
                }
                ImGui::Checkbox("Place on ground",&ground_spawn_);
                ImGui::BeginDisabled(!s.spawn_available||s.spawn_busy||s.in_vehicle);
                if(ImGui::Button(s.spawn_busy?"Loading model...":"Spawn nearby",{-1,0})){
                    VehicleAction a{VehicleKind::Spawn};a.model=v_vehicle::model_hash(model_names[static_cast<std::size_t>(v_spawn_selected_)]);a.ground=ground_spawn_;vehicle(a);
                }
                ImGui::EndDisabled();
                }
                note("Stand on foot in a clear, flat area. Only supported road cars and motorcycles can spawn from the vehicle catalogue.");
            }
            ImGui::TextWrapped("%s | %s", vehicle_request_status_, s.vehicle_status);
        } else {
            std::snprintf(section_title, sizeof(section_title), "World / %s", edition); section(section_title);
            if (s.clock_valid) ImGui::Text("Clock: %02d:%02d", s.clock_hour,s.clock_minute);
            ImGui::BeginDisabled(!s.writes_enabled || !s.clock_valid);
            ImGui::SliderInt("Hour", &world_hour_,0,23);
            ImGui::SliderInt("Minute", &world_minute_,0,59);
            const auto apply_clock = [&] {
                enhanced::features::world::WorldPreset preset;
                preset.hour=world_hour_; preset.minute=world_minute_;
                if (auto a=enhanced::features::clock_action(s,preset)) player(*a);
            };
            if (ImGui::Button("Apply time", {-1,0})) apply_clock();
            if (ImGui::Button("Use current time", {-1,0})) {
                world_hour_=std::clamp(s.clock_hour,0,23); world_minute_=std::clamp(s.clock_minute,0,59);
            }
            section("Time presets");
            pair_buttons("day_presets", "Morning (07:00)", "Noon (12:00)",
                [&]{world_hour_=7; world_minute_=0; apply_clock();},
                [&]{world_hour_=12; world_minute_=0; apply_clock();});
            pair_buttons("night_presets", "Sunset (19:00)", "Midnight (00:00)",
                [&]{world_hour_=19; world_minute_=0; apply_clock();},
                [&]{world_hour_=0; world_minute_=0; apply_clock();});
            ImGui::EndDisabled();
            ImGui::TextWrapped("%s | %s", player_request_status_, s.action_status);
            section("Time control");
            ImGui::BeginDisabled(!s.writes_enabled||!s.clock_valid);
            pair_buttons("v_clock_pause", "Freeze clock", "Resume clock", [&]{player({ActionKind::PauseClock,true});}, [&]{player({ActionKind::PauseClock,false});});
            ImGui::EndDisabled();
            ImGui::BeginDisabled(!s.writes_enabled);
            ImGui::SliderFloat("Time scale",&world_speed_,.1f,1.f,"%.2fx");
            pair_buttons("v_world_speed","Apply speed","Normal speed",[&]{player({ActionKind::TimeScale,false,world_speed_});},[&]{world_speed_=1.f;player({ActionKind::TimeScale,false,1.f});});
            ImGui::EndDisabled();
            note("One-shot requests; actual pause or time-scale effect is not read back. Resume clock and normal speed before missions. Weather and persistent holds remain unavailable.");
        }
    } else if (identity.target == GameTarget::GtaVLegacy && (page_ == 1 || page_ == 2 || page_ == 3 || page_ == 6)) {

        const auto s = game_->snapshot();
        game_state_line(s.status, s.player_valid);
        if (identity.backend == BackendKind::Preview)
            note("Legacy interface preview. Gameplay controls are not connected.");
        if (page_ == 1) {
            section("Player / Legacy");
            if (s.player_valid) {
                ImGui::Text("Health: %d / %d | Wanted: %d", s.health, s.max_health, s.wanted);
                ImGui::Text("Position: %.2f, %.2f, %.2f", s.x, s.y, s.z);
                ImGui::Text("Heading: %.1f", s.heading);
            } else {
                ImGui::TextDisabled("Health: -- / -- | Wanted: --");
                ImGui::TextDisabled("Position: --, --, --");
                ImGui::TextDisabled("Heading: --");
            }
            section("Player status");
            ImGui::TextWrapped("%s", s.action_status);
            note("Read-only presentation. Player actions are not connected in this interface revision.");
        } else if (page_ == 2) {
            section("Current vehicle / Legacy");
            if (s.vehicle_valid) {
                ImGui::Text("Model: %08llX", static_cast<unsigned long long>(s.vehicle_model));
                ImGui::Text("Speed: %.1f km/h", s.vehicle_speed * 3.6f);
                ImGui::Text("Engine: %.1f | Body: %.1f", s.engine_health, s.body_health);
            } else {
                ImGui::TextDisabled("Model: --");
                ImGui::TextDisabled("Speed: -- km/h");
                ImGui::TextDisabled("Engine: -- | Body: --");
            }
            section("Vehicle status");
            ImGui::TextWrapped("%s", s.vehicle_status);
            note("Read-only presentation. Vehicle actions and catalogs are not connected.");
        } else if (page_ == 3) {
            section("World / Legacy");
            if (s.clock_valid)
                ImGui::Text("Clock: %02d:%02d", s.clock_hour, s.clock_minute);
            else
                ImGui::TextDisabled("Clock: --:--");
            section("World status");
            ImGui::TextWrapped("%s", s.status);
            note("Read-only presentation. World controls are not connected.");
        } else {
            section("Stats / Legacy");
            ImGui::TextDisabled("Edition-specific stat catalog unavailable.");
            note("No GTA VI stat entries are displayed in Legacy.");
        }
    } else if (is_gta_v(identity.target) && (page_ == 1 || page_ == 2 || page_ == 3 || page_ == 6)) {
        ImGui::TextUnformatted(game_display_name(identity.target));
        ImGui::TextWrapped("This gameplay workspace needs an edition-specific backend and catalog.");
    } else switch (page_) {
    case 0:
        draw_overview(accent);
        break;
    case 1:
        if (game_)
            draw_player(game_->snapshot(), accent);
        else
            draw_unavailable();
        break;
    case 2:
        if (game_)
            draw_vehicles(game_->snapshot(), accent);
        else
            draw_unavailable();
        break;
    case 3:
        if (game_)
            draw_world(game_->snapshot(), accent);
        else
            draw_unavailable();
        break;
    case 4:
        draw_scripts();
        break;
    case 5:
        draw_settings();
        break;
    case 6:
        if (game_)
            draw_stats();
        else
            draw_unavailable();
        break;
    case 7:
        if (game_)
            draw_diagnostics();
        else
            draw_unavailable();
        break;
    case 14:
        if (game_ && (is_gta_v(identity.target)||vi)) draw_sandbox();
        else draw_unavailable();
        break;
    case 12:
        draw_favourites(vi,rdr2);
        break;
    case 11:
        draw_visuals();
        break;
    case 8: case 9: case 10: case 15:
        draw_reference_catalogue();
        break;
    case 16: case 17: case 18: case 19:
        draw_asset_catalogue();
        break;
    default:
        draw_unavailable();
        break;
    }
    const auto destination_now=current_destination(vi);
    if(last_destination_!=destination_now) {
        last_destination_=destination_now;
        if(remember_page(prefs_.recent_pages,destination_now)) store_preferences();
    }
    ImGui::EndChild();
    ImGui::PopID();
    line(d, {p.x + cx, p.y + footer_y}, {p.x + right, p.y + footer_y});
    text(d, p.x + cx, p.y + h - 27, Muted, "F7  Show / hide  |  Click menu to type", 15);
    const char* version = "Lua 5.4 / " AURORA_GAME_VERSION;
    const float vw = ImGui::GetFont()->CalcTextSizeA(15, 1000, 0, version).x;
    text(d, p.x + right - vw, p.y + h - 27, accent, version, 15);
    if (game_ && cw > 800.f) {
        const auto snapshot = game_->snapshot();
        const char* state = (rdr2 && identity.backend == BackendKind::Preview) ? "UI only | No gameplay adapter" : game_state_label(snapshot.player_valid);
        const float state_width = font->CalcTextSizeA(15, 1000, 0, state).x;
        text(d, p.x + cx + (cw - state_width) * .5f, p.y + h - 27,
             snapshot.player_valid ? Green : Muted, state, 15);
    }
    ImGui::End();
    draw_script_windows();
    draw_script_hud();
    if (notices_enabled_ && (visible_ || (graphics_.composition() && prefs_.closed_notices)))
        draw_notifications({0.f, 0.f}, screen.x, screen.y);
    draw_speedometer(screen);
}

void Dashboard::poll_notifications() {
    auto& queue = notices();
    queue.expire();
    if (!game_) return;
    const auto s = game_->snapshot();
    const auto stats = game_->stats_snapshot();
    const auto field=game_->black_hole_status();
    const bool is_vi=game_->identity().target==GameTarget::GtaVI;
    const auto wardrobe=is_vi?game_->vi_wardrobe_status():vi::wardrobe::Status{};
    if (s.spawned_model && s.spawned_model != last_spawned_model_) {
        last_spawned_model_ = s.spawned_model;
        remember_model(recent_models_, s.spawned_model);
    }
    if (s.player_valid && !native_ready_notified_) {
        queue.push(game_state_label(true), NoticeTone::Success);
        native_ready_notified_ = true;
    }
    if (counters_initialized_) {
        if (s.action_completed > player_done_) {
            const std::string_view result = s.action_status;
            if (feedback::success(result)) queue.push(result, NoticeTone::Success);
            else if (result == "Legacy action readback matched" || result == "Enhanced action readback matched")
                queue.push("Player action confirmed successful", NoticeTone::Success);
            else if (result == "wanted cap zero verified")
                queue.push("Never Wanted: zero cap verified", NoticeTone::Success);
            else if (result == "wanted cap zero verified; residual wanted score remains")
                queue.push(result, NoticeTone::Warning);
            else if (result == "previous wanted cap restored or released")
                queue.push("Never Wanted disabled; cap restored or released", NoticeTone::Info);
            else if (result == "wanted score zero; police reports cancelled")
                queue.push("Wanted score zero; police reports cancelled", NoticeTone::Success);
            else if (result.starts_with("wanted score zero;") || result.starts_with("wanted clear returned;"))
                queue.push(result, NoticeTone::Warning);
            else if (result=="exact XYZ arrival verified; normal physics resumed"||result=="ground landing verified") queue.push(result,NoticeTone::Success);
            else if (result.starts_with("exact XYZ verified;")) queue.push(result,NoticeTone::Warning);
            else
                queue.push(result, result.find("mismatch")!=std::string_view::npos?NoticeTone::Warning:NoticeTone::Info);
        }
        if (s.action_failed > player_failed_) queue.push("Player action rejected or faulted", NoticeTone::Error);
        if (s.vehicle_completed > vehicle_done_) {
            const std::string_view result = s.vehicle_status;
            if (feedback::success(result)) queue.push(result, NoticeTone::Success);
            else if (result == "Legacy vehicle readback matched" || result == "Enhanced vehicle readback matched") {
                queue.push("Vehicle action confirmed successful", NoticeTone::Success);
            } else if (result.starts_with("vehicle spawned;")) {
                const auto tone = result.find("not confirmed") != std::string_view::npos ||
                                  result.find("failed") != std::string_view::npos || result.find("unverified") != std::string_view::npos
                    ? NoticeTone::Warning : NoticeTone::Success;
                queue.push(result, tone);
            } else if (result == "Tracker removal confirmed" || result == "Tracker absence confirmed") {
                queue.push(result, NoticeTone::Success);
            } else if (result.starts_with("Tracker clear confirmed;")) {
                queue.push(result, NoticeTone::Info);
            } else if (result == "ownership flags sent; sale eligibility unverified") {
                queue.push("Ownership flags sent; check sale eligibility", NoticeTone::Info);
            } else if(result=="Underglow channels off confirmed"||result=="Underglow channels confirmed") {
                queue.push("Success: neon channels read back; actual illumination not verified",NoticeTone::Success);
            } else {
                queue.push(result,result.find("mismatch")!=std::string_view::npos?NoticeTone::Warning:NoticeTone::Info);
            }
        }
        if (s.vehicle_failed > vehicle_failed_) {
            const std::string_view result = s.vehicle_status;
            if (result.starts_with("Tracker")) queue.push(result, NoticeTone::Warning);
            else queue.push("Vehicle action rejected or faulted", NoticeTone::Error);
        }
        if(s.ped_spawn_completed>ped_done_){
            const bool confirmed=std::string_view(s.ped_spawn_status)=="ped spawned; visibility confirmed";
            queue.push(confirmed?"Success: ped created; model and visibility verified":s.ped_spawn_status,confirmed?NoticeTone::Success:NoticeTone::Warning);
        }
        if(s.ped_spawn_failed>ped_failed_)queue.push(s.ped_spawn_status,NoticeTone::Error);
        if(s.item_grant_completion>item_completion_)queue.push(s.item_grant_status,feedback::success(s.item_grant_status)?NoticeTone::Success:NoticeTone::Warning);
        if(wardrobe.completion>wardrobe_completion_&&!wardrobe.busy)queue.push(wardrobe.confirmed?"Success: clothing presence verified":wardrobe.message,wardrobe.confirmed?NoticeTone::Success:NoticeTone::Warning);
        if(field.applied_serial>field_applied_&&field.active&&field.available)queue.push(feedback::field_applied,NoticeTone::Success);

        if(field.active&&field.swallowed>0&&(field_removed_==0||field.swallowed<field_removed_))queue.push(feedback::field_consumed,NoticeTone::Success);
        if (stats.token != stat_token_ && !stats.busy && stats.token != 0) {
            const std::string_view status = stats.status;
            const auto tone = status == "Write readback matched" || status == "Read succeeded; confirm type before editing" || status == "Scope scan completed"
                ? NoticeTone::Success : NoticeTone::Warning;
            queue.push(status, tone);
        }
    }
    counters_initialized_ = true;
    player_done_ = s.action_completed;
    player_failed_ = s.action_failed;
    vehicle_done_ = s.vehicle_completed;
    vehicle_failed_ = s.vehicle_failed;
    stat_token_ = stats.token;
    item_completion_=s.item_grant_completion;ped_done_=s.ped_spawn_completed;ped_failed_=s.ped_spawn_failed;wardrobe_completion_=wardrobe.completion;field_applied_=field.applied_serial;field_removed_=field.swallowed;
    if (!notices_enabled_) queue.clear();
}

void Dashboard::draw_notifications(ImVec2 origin, float width, float height) {
    auto& queue = notices();
    const auto now = Notifications::Clock::now();
    queue.expire(now);
    const auto& items = queue.items();
    const auto layout = notification_layout(static_cast<int>(width), static_cast<int>(height), items.size());
    drawn_notice_count_ = layout.count;
    if (!layout.count) return;
    auto* dl = ImGui::GetForegroundDrawList();
    const float card_width = static_cast<float>(layout.width);
    const float card_height = static_cast<float>(layout.height);
    const float gap = static_cast<float>(layout.gap);
    const auto count = layout.count;
    const float x = origin.x + layout.x;
    const float y = origin.y + layout.y;
    const auto color = [](ImU32 c, float opacity) {
        return (c & 0x00ffffffu) | (static_cast<ImU32>(((c >> 24) & 255u) * opacity) << 24);
    };
    for (std::size_t i = 0; i < count; ++i) {
        const auto& item = items[items.size() - count + i];
        const float alpha = Notifications::opacity(item, now, notice_animations_);
        const float top = y + i * (card_height + gap);
        ImU32 tone = IM_COL32(198, 53, 224, 255);
        const char* title = "AURORA";
        switch (item.tone) {
        case NoticeTone::Success: tone = Green; title = "AURORA / SUCCESS"; break;
        case NoticeTone::Warning: tone = IM_COL32(255, 190, 85, 255); title = "AURORA / WARNING"; break;
        case NoticeTone::Error: tone = IM_COL32(255, 104, 138, 255); title = "AURORA / ERROR"; break;
        case NoticeTone::Info: break;
        }
        dl->AddRectFilled({x, top}, {x + card_width, top + card_height}, color(IM_COL32(24,20,33,244), alpha), 7.f);
        dl->AddRect({x, top}, {x + card_width, top + card_height}, color(Edge, alpha), 7.f);
        dl->AddRectFilled({x + 5, top + 9}, {x + 9, top + card_height - 9}, color(tone, alpha), 2.f);
        dl->AddText(ImGui::GetFont(), 15.f, {x + 17, top + 8}, color(tone, alpha), title);
        const ImVec4 clip{x + 17, top + 29, x + card_width - 12, top + card_height - 8};
        dl->AddText(ImGui::GetFont(), 17.f, {x + 17, top + 29}, color(White, alpha), item.message.c_str(), nullptr, card_width - 29.f, &clip);
        const float progress = Notifications::progress(item, now);
        if (progress > 0) dl->AddRectFilled({x + 3, top + card_height - 4}, {x + 3 + (card_width - 6) * progress, top + card_height - 2}, color(tone, alpha), 1.f);
    }
}

#include "ui/pages/overview.inc"
#include "ui/pages/enhanced_editors.inc"
#include "games/gta_vi/ui/pages/banking.inc"
#include "ui/pages/player.inc"
#include "ui/pages/vehicles.inc"
#include "ui/pages/auto_drive.inc"
#include "games/gta_vi/ui/pages/garage.inc"
void Dashboard::navigate(const ui::Destination& dest) {
    page_=dest.page;
    const bool vi=game_ && game_->identity().target==GameTarget::GtaVI;
    if(const int view=ui::sandbox_destination_view(dest,vi);view>=0){page_=14;sandbox_tab_=view;return;}
    if(const int view=ui::teleport_destination_view(dest,vi);view>=0){
        page_=1;player_group_=0;player_tab_=2;teleport_view_=view;return;
    }
    if(dest.page==1) {
        if(dest.group>=0) player_group_=dest.group;
        if(dest.tab>=0) player_tab_=dest.tab;
        if(dest.group==0 && dest.tab==2)teleport_view_=ui::TeleportCoordinates;
    } else if(dest.page==2) {
        if(dest.group>=0) vehicle_group_=dest.group;
        if(game_ && is_gta_v(game_->identity().target) && dest.label=="Vehicles / Auto Drive")v_vehicle_tab_=4;
        if(dest.tab>=0) vehicle_tab_=dest.tab;
    } else if(dest.page==4 && dest.tab>=0) lua_tab_=dest.tab;
    else if(dest.page==10 && dest.tab>=0) reference_tab_=dest.tab;

}
std::string_view Dashboard::current_destination(bool vi) const {
    const bool rdr2 = game_ && game_->identity().target == GameTarget::Rdr2;
    if(vi && page_==1 && player_group_==0 && player_tab_==2) {
        if(teleport_view_==ui::TeleportLocations)return "Locations";
        if(teleport_view_==ui::TeleportBookmarks)return "Locations / Saved";
        return "Player / Teleport";
    }
    std::string_view label;
    for(const auto& dest:ui::destinations) {
        if(dest.page!=page_ || !ui::matches(dest,"",vi,scripts_!=nullptr,rdr2)) continue;
        if(dest.page==1 && ((dest.group>=0 && dest.group!=player_group_) || (dest.tab>=0 && dest.tab!=player_tab_))) continue;
        if(dest.page==2 && dest.label=="Vehicles / Auto Drive" && game_ && is_gta_v(game_->identity().target)){if(v_vehicle_tab_!=4)continue;}
        else if(dest.page==2 && ((dest.group>=0 && dest.group!=vehicle_group_) || (dest.tab>=0 && dest.tab!=vehicle_tab_))) continue;
        if(dest.page==14 && dest.tab>=0 && dest.tab!=sandbox_tab_)continue;
        if(dest.page==4 && dest.tab>=0 && dest.tab!=lua_tab_) continue;
        if(dest.page==10 && dest.tab>=0 && dest.tab!=reference_tab_) continue;

        label=dest.label;
    }
    return label;
}
#include "ui/pages/favourites.inc"

#include "ui/pages/locations.inc"
#include "games/gta_vi/ui/pages/reference_catalogue.inc"
#include "games/gta_vi/ui/pages/asset_catalogue.inc"
#include "games/gta_vi/ui/pages/appearance_profiles.inc"
#include "ui/pages/world.inc"
#include "ui/pages/black_hole.inc"
#include "ui/pages/diagnostics.inc"

#include "ui/pages/stats.inc"
#include "ui/pages/scripts.inc"
#include "ui/pages/settings.inc"

void Dashboard::draw_tuning_library(const GameSnapshot& s) {
    section("Saved live tuning", "Read and save indexed mods, custom tyres, colours, extras, plate style, tint, livery and supported toggles. Restore on a matching vehicle model.");
    const auto edition=game_->identity().target==GameTarget::GtaVLegacy?"legacy-tuning.cfg":"enhanced-tuning.cfg";
    const auto path=assets_.parent_path()/edition;
    if(!tuning_read_attempted_){tuning_read_attempted_=true;tuning_loaded_=v_vehicle::load_profiles(path,tuning_catalog_);}
    if(!tuning_loaded_){note("Cannot load tuning library; existing file preserved.");return;}
    ImGui::BeginDisabled(!s.vehicle_valid||!s.vehicle_controls||s.mod_restore_remaining!=0);
    if(ImGui::Button("Read current vehicle tuning",{-1,0}))tuning_status_=game_->request_vehicle_action({VehicleKind::InspectMods})?"Read queued":"Read refused";
    ImGui::EndDisabled();
    ImGui::InputText("Build name",tuning_name_,sizeof(tuning_name_));
    ImGui::BeginDisabled(!s.mods.valid||s.mod_restore_remaining!=0);
    if(ImGui::Button("Save captured tuning",{-1,0})){
        auto next=tuning_catalog_;auto profile=s.mods;profile.vehicle=0;
        if(next.put("Local",tuning_name_,profile)&&v_vehicle::save_profiles(path,next)){tuning_catalog_=std::move(next);tuning_status_="Captured tuning saved";}else tuning_status_="Save refused or failed";
    }
    ImGui::EndDisabled();
    if(ImGui::BeginCombo("Saved tuning","Select a build")){for(const auto& e:tuning_catalog_.list()){if(ImGui::Selectable(e.name.c_str()))std::snprintf(tuning_name_,sizeof(tuning_name_),"%s",e.name.c_str());}ImGui::EndCombo();}
    const auto* entry=tuning_catalog_.find("Local",tuning_name_);
    ImGui::BeginDisabled(!entry||!s.spawn_available||s.spawn_busy||s.in_vehicle);
    if(ImGui::Button("Spawn saved vehicle model",{-1,0})&&entry){VehicleAction a{VehicleKind::Spawn};a.model=entry->value.model;a.ground=ground_spawn_;tuning_status_=game_->request_vehicle_action(a)?"Model spawn queued; enter vehicle before restoring":"Spawn refused";}
    ImGui::EndDisabled();
    ImGui::BeginDisabled(!entry||!s.vehicle_valid||!s.vehicle_controls||s.mod_restore_remaining!=0||(entry&&entry->value.model!=s.vehicle_model));
    if(ImGui::Button("Restore captured tuning",{-1,0})&&entry)tuning_status_=game_->request_mod_restore(entry->value)?"Restoration queued":"Restoration refused";
    ImGui::EndDisabled();
    if(s.mod_restore_remaining){ImGui::Text("Remaining tuning operations: %u",s.mod_restore_remaining);if(ImGui::Button("Cancel restoration",{-1,0}))game_->cancel_mod_restore();}
    if(*tuning_status_)note(tuning_status_);
    note("Capture is a partial tuning profile, not a complete vehicle clone. Paint, plates, extras, geometry, and livery -1 restoration are not included. Restoration is incremental and stops on the first failed readback; earlier changes remain.");
}
void Dashboard::draw_object_scene(const GameSnapshot& s) {
    section("Object arrangements", "Draft a scene using world-axis offsets from a captured anchor. Place individual objects in Story Mode.");
    const auto path=assets_.parent_path()/(game_->identity().target==GameTarget::GtaVLegacy?"legacy-object-scene.cfg":"enhanced-object-scene.cfg");
    if(ImGui::Button("Load arrangement")){
        std::error_code ec;const auto size=std::filesystem::file_size(path,ec);
        std::ifstream in(path);in.imbue(std::locale::classic());
        const bool ok=!ec&&size<=16384&&in&&object_scene_.load(in);if(ok)object_selected_=-1;
        object_scene_status_=ok?"Arrangement loaded":"Load failed; current draft retained";
    }
    ImGui::SameLine();if(ImGui::Button("Save arrangement")){
        auto tmp=path;tmp+=".tmp";std::ofstream out(tmp,std::ios::trunc);bool ok=out&&object_scene_.save(out);out.close();std::error_code ec;
        if(ok&&out)std::filesystem::rename(tmp,path,ec);else ok=false;
        if(!ok||ec){std::error_code ignored;std::filesystem::remove(tmp,ignored);}
        object_scene_status_=ok&&!ec?"Arrangement saved":"Save failed; previous file retained";
    }
    ImGui::BeginDisabled(!s.player_valid||!s.writes_enabled);
    if(ImGui::Button("Capture player as anchor")){object_anchor_={s.x,s.y,s.z};object_anchor_valid_=true;}
    ImGui::EndDisabled();if(object_anchor_valid_)ImGui::Text("Anchor: %.1f, %.1f, %.1f",object_anchor_[0],object_anchor_[1],object_anchor_[2]);
    ImGui::InputText("Object model name or 0x hash",object_model_,sizeof(object_model_));
    ImGui::SliderFloat3("XYZ offset",object_draft_.offset.data(),-60.f,60.f,"%.2f");
    auto draft=object_draft_;const auto model=std::string_view(object_model_);draft.model=0;
    if(model.starts_with("0x")||model.starts_with("0X")){auto r=std::from_chars(model.data()+2,model.data()+model.size(),draft.model,16);if(r.ec!=std::errc{}||r.ptr!=model.data()+model.size())draft.model=0;}
    else if(v_vehicle::valid_model_name(model))draft.model=v_vehicle::model_hash(model);
    if(ImGui::Button("Add object to draft"))object_scene_status_=object_scene_.add(draft)?"Object added to draft":"Invalid model or arrangement full";
    ImGui::SameLine();if(ImGui::Button("Update selected draft"))object_scene_status_=object_scene_.replace(size_t(object_selected_),draft)?"Draft updated":"Select a row and valid model";
    for(size_t i=0;i<object_scene_.objects.size();++i){auto& o=object_scene_.objects[i];char label[128];std::snprintf(label,sizeof(label),"%zu: %08X at %.1f, %.1f, %.1f",i+1,o.model,o.offset[0],o.offset[1],o.offset[2]);if(ImGui::Selectable(label,object_selected_==int(i))){object_selected_=int(i);object_draft_=o;std::snprintf(object_model_,sizeof(object_model_),"0x%08X",o.model);}}
    bool selected=object_selected_>=0&&size_t(object_selected_)<object_scene_.objects.size();
    ImGui::BeginDisabled(!selected);if(ImGui::Button("Remove selected draft")){object_scene_.erase(size_t(object_selected_));object_selected_=-1;selected=false;}ImGui::EndDisabled();
    VehicleAction request{};if(selected&&object_anchor_valid_)request=object_scene::placement(object_scene_.objects[size_t(object_selected_)],object_anchor_);
    ImGui::BeginDisabled(!selected||!object_anchor_valid_||s.spawn_busy||!v_vehicle::spawn_valid(request,s));
    if(ImGui::Button("Place selected object",{-1,0}))object_scene_status_=game_->request_vehicle_action(request)?"Placement queued; see vehicle action result":"Placement refused";
    ImGui::EndDisabled();note("Place one object at a time, 4–80 m from the player. Saved offsets are drafts; removal or editing does not modify existing world objects. Actual prop origin may differ from requested position.");
    ImGui::TextWrapped("%s | %s",object_scene_status_,s.vehicle_status);
}
void Dashboard::draw_entity_hash_spawner(const GameSnapshot& s,int fixed_type) {
    section("Spawn nearby");
    const int old_type=entity_type_;
    if(fixed_type==1){int type=entity_type_==3?1:0;ImGui::Combo("Model type",&type,"Ped\0Animal\0");entity_type_=type?3:1;}
    else if(fixed_type>=0)entity_type_=fixed_type;
    else ImGui::Combo("Model type",&entity_type_,"Vehicle\0Ped\0Object\0Animal\0");
    if(old_type!=entity_type_){entity_model_[0]=0;entity_search_[0]=0;}
    if(!entity_catalog_read_){entity_catalog_read_=true;const auto root=assets_.parent_path();const bool p=entity_catalog_.load(root/"PedList.ini",false),o=entity_catalog_.load(root/"ObjectList.ini",true);entity_catalog_ok_=p&&o;}
    if(!entity_catalog_ok_)note("Reference import failed; starter catalogue retained.");
    if(entity_type_!=0){
        const auto& rows=entity_type_==1?entity_catalog_.peds:entity_type_==2?entity_catalog_.objects:entity_catalog_.animals;
        ImGui::InputTextWithHint("##entity_search","Search model names",entity_search_,sizeof(entity_search_));
        const auto q=v_vehicle::fold_model(entity_search_);std::vector<const std::string*> matches;
        for(const auto& row:rows)if(row.find(q)!=std::string::npos)matches.push_back(&row);
        ImGui::TextDisabled("%zu / %zu reference models",matches.size(),rows.size());
        if(ImGui::BeginChild("entity_catalogue",{0,170},true)){
            ImGuiListClipper clip;clip.Begin(static_cast<int>(matches.size()));while(clip.Step())for(int i=clip.DisplayStart;i<clip.DisplayEnd;++i){const auto& row=*matches[i];if(ImGui::Selectable(row.c_str(),row==entity_model_))std::snprintf(entity_model_,sizeof(entity_model_),"%s",row.c_str());}
        }ImGui::EndChild();
    }
    ImGui::InputTextWithHint("##entity_model","Model name or 0x hash",entity_model_,sizeof(entity_model_));
    const std::string_view input(entity_model_);uint32_t model=0;
    if(input.size()>2&&input.substr(0,2)=="0x"){auto r=std::from_chars(input.data()+2,input.data()+input.size(),model,16);if(r.ec!=std::errc{}||r.ptr!=input.data()+input.size())model=0;}
    else if(!input.empty()&&std::all_of(input.begin(),input.end(),[](unsigned char c){return std::isalnum(c)||c=='_';}))model=v_vehicle::model_hash(input);
    ImGui::BeginDisabled(!model||!s.spawn_available||s.spawn_busy||s.in_vehicle);
    if(ImGui::Button("Spawn model nearby",{-1,0})){VehicleAction a{(entity_type_==1||entity_type_==3)?VehicleKind::SpawnPed:entity_type_==2?VehicleKind::SpawnObject:VehicleKind::Spawn};a.model=model;a.ground=ground_spawn_;vehicle_request_status_=game_->request_vehicle_action(a)?"Entity spawn queued":"Entity spawn refused";}
    ImGui::EndDisabled();
    note("Experimental GTA V Story Mode spawning. Reference names are not availability guarantees. Add PedList.ini / ObjectList.ini beside the Aurora settings to extend the starter lists. Vehicle and prop model names must match the active edition.");
}

void Dashboard::draw_unavailable() {
    ImGui::TextDisabled("This workspace is intentionally empty.");
    ImGui::Spacing();
    ImGui::TextUnformatted("No inherited menu entries. No game backend connected.");
}

}

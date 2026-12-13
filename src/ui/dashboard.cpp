#define AURORA_GAME_VERSION "0.6.1"
#include "ui/dashboard.hpp"
#include "games/gta_v_enhanced/features/live_controls.hpp"
#include "games/gta_v_enhanced/features/player/activity_catalog.hpp"
#include "ui/capability_report.hpp"
#include "ui/vi_vehicle_controls.hpp"
#include "ui/vi_maintenance.hpp"
#include "ui/composition_layout.hpp"
#include "ui/notification_layout.hpp"
#include "core/vehicle_catalog.hpp"
#include "core/stat_catalog.hpp"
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
#include "games/gta_vi/features/weapons/display_names.hpp"
#include <cstdio>
#include <exception>
#include <cstring>
namespace aurora {
namespace {
constexpr ImU32 Bg = IM_COL32(17, 12, 26, 255), Side = IM_COL32(20, 13, 32, 255),
                Card = IM_COL32(34, 24, 48, 255), Edge = IM_COL32(83, 51, 110, 255),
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
    dl->AddRectFilledMultiColor(pos, {pos.x + width, pos.y + height}, IM_COL32(63, 25, 91, 255), Card, Card,
                                IM_COL32(63, 25, 91, 255));
    dl->AddRect(pos, {pos.x + width, pos.y + height}, Edge, 3);
    dl->AddRectFilled({pos.x, pos.y + 3}, {pos.x + 3, pos.y + height - 3}, accent, 2);
    dl->AddText({pos.x + 11, pos.y + 6}, ImGui::GetColorU32(ImGuiCol_Text), title);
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
    return ready ? "Game state: ready" : "Game state: unready";
}
void game_state_line(const char* diagnostic, bool ready) {
    ImGui::TextColored(ImGui::ColorConvertU32ToFloat4(ready ? Green : Muted), "%s", game_state_label(ready));
    if (diagnostic && *diagnostic) ImGui::TextWrapped("%s", diagnostic);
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
    const ImVec2 center{a.x + 150.f, a.y + 105.f};
    const float radius = 78.f;
    dl->AddRectFilled(a, b, IM_COL32(12, 9, 19, 232), 12.f);
    dl->AddRect(a, b, IM_COL32(105, 67, 132, 220), 12.f, 0, 1.2f);
    dl->AddRectFilled({a.x + 14.f, a.y + 13.f}, {a.x + 17.f, b.y - 13.f}, Accent, 1.5f);
    text(dl, a.x + 27.f, a.y + 12.f, Muted, "AURORA", 11.f);
    text(dl, a.x + 27.f, a.y + 27.f, White, speedometer_.stale ? "SPEED / HOLD" : "SPEED", 13.f);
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
    text(dl, a.x + 31.f, a.y + 124.f, Muted, "0", 9.f);
    char range[16]{};
    std::snprintf(range, sizeof(range), "%.0f", limit);
    const ImVec2 range_size = ImGui::GetFont()->CalcTextSizeA(9.f, FLT_MAX, 0.f, range);
    dl->AddText(ImGui::GetFont(), 9.f, {a.x + r.w - 31.f - range_size.x, a.y + 124.f}, Muted, range);
    if (game_->identity().target == GameTarget::GtaVI) {
        char journey[80]{};
        std::snprintf(journey, sizeof(journey), "PEAK %.0f %s   /   %.2f KM",
            ui::display_speed(journey_.peak_mps, prefs_.speed_unit), unit, journey_.distance_m / 1000.0);
        text(dl, a.x + 188.f, a.y + 16.f, Muted, journey, 9.f);
    }
}
void Dashboard::draw_visual_hud(ImVec2 screen) {
    if (!graphics_.composition() || !game_ || game_->identity().target != GameTarget::GtaVI || prefs_.hud_clean) return;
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
void Dashboard::draw() {
    script_hud_bounds_={};
    visual_regions_={};
    frame_history_.push(ImGui::GetIO().DeltaTime);
    const bool vi_game=game_ && game_->identity().target==GameTarget::GtaVI;
    const auto hud_sample = game_ ? game_->snapshot() : GameSnapshot{};
    if (vi_game) journey_.observe(hud_sample,ImGui::GetIO().DeltaTime);
    const bool speed_enabled = game_ && prefs_.speedometer && graphics_.composition() && !(vi_game && prefs_.hud_clean);
    if (game_) game_->set_speedometer_sampling(speed_enabled);
    const auto speed_sample = vi_game && speed_enabled ? game_->speedometer_snapshot() : hud_sample;
    const auto target = game_ ? game_->identity().target : GameTarget::Unknown;
    if (vi_game && !speed_enabled) speed_telemetry_.reset();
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
    if (!visible_ || page_ != 3 || !vi_game) weather_cycle_=false;
    if (!visible_ && in_game_) {
        if (vi_game && prefs_.hud_clean) return;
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
    style.FrameBorderSize = 1;
    style.TabRounding = 6;
    style.IndentSpacing = 16;
    style.WindowBorderSize = 0;
    style.WindowPadding = {0, 0};
    style.ItemSpacing = {8, 6};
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
    if (const auto* nav = ui::nav_page(page_); !nav || !ui::nav_visible(*nav, vi)) page_ = 0;
    ImGui::SetNextWindowPos(position, ImGuiCond_Always);
    ImGui::SetNextWindowSize({w, h}, ImGuiCond_Always);
    ImGui::Begin("Aurora###native", nullptr,
                 ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings |
                     Fixed);
    auto p = ImGui::GetWindowPos();
    auto d = ImGui::GetWindowDrawList();

    d->AddRectFilledMultiColor({p.x + 2, p.y + 59}, {p.x + w - 2, p.y + h - 2}, Bg, Bg,
                               IM_COL32(39, 17, 60, 255), IM_COL32(39, 17, 60, 255));
    d->AddRect({p.x + 1, p.y + 1}, {p.x + w - 1, p.y + h - 1}, accent, 12, 0, 1.4f);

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
        if (!ui::nav_visible(nav, vi)) continue;
        const int i = nav.id;
        if (nav.group != previous_group) {
            if (previous_group >= 0) ImGui::Separator();
            if (expanded_nav) {
                ImGui::PushID(100+nav.group);
                std::string label = std::string(prefs_.collapsed_groups[nav.group]?"+ ":"- ")+ui::nav_groups[nav.group];
                if (ImGui::SmallButton(label.c_str())) {prefs_.collapsed_groups[nav.group]=!prefs_.collapsed_groups[nav.group];store_preferences();}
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
        if (atlas_ && nav.icon >= 0) {
            int n = nav.icon;
            float u = (n % 5) / 5.0f, v = (n / 5) / 4.0f;
            const float x = a.x + (expanded_nav ? 7.f : (row_w - icon) * .5f), y = a.y + (nav_h - icon) * .5f;
            glowing_icon(dl, atlas_, {x, y}, icon, {u, v}, {u + 0.2f, v + 0.25f}, page_ == i);
        } else {
            const float width = ImGui::GetFont()->CalcTextSizeA(13,1000,0,nav.short_label).x;
            text(dl,a.x + (expanded_nav ? 7.f : (row_w-width)*.5f), a.y+(nav_h-13)*.5f, Muted, nav.short_label, 13);
        }
        if (expanded_nav) text(dl,a.x+39.f,a.y+(nav_h-15.f)*.5f,page_==i?White:Muted,nav.label,15);
        dl->PopClipRect();
        if (ImGui::IsItemFocused()) dl->AddRect(a,{a.x+row_w,a.y+nav_h},accent,6);
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("%s", nav.label);
        if (hit) page_ = i;
        ImGui::PopID();
    }
    ImGui::EndChild();
    ImGui::SetCursorPos({w - 51, 12});
    if (ImGui::Button("X###hide", {34, 34}))
        visible_ = false;
    if (ImGui::IsItemHovered())
        ImGui::SetTooltip("Hide dashboard (F7)");
    d->AddRectFilled({p.x + cx, p.y + 68}, {p.x + right, p.y + 105}, Side, 6);
    d->AddRect({p.x + cx, p.y + 68}, {p.x + right, p.y + 105}, Edge, 6);
    const float jump_width = std::min(112.f, std::max(40.f, cw * .28f));
    ImGui::SetCursorPos({right - jump_width - 5.f, 72.f});
    const bool focused = ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows) && !ImGui::GetIO().WantTextInput && !ImGui::IsAnyItemActive() && !ImGui::IsPopupOpen(nullptr,ImGuiPopupFlags_AnyPopupId);
    if (focused && ImGui::GetIO().KeyCtrl && !ImGui::GetIO().KeyAlt && !ImGui::GetIO().KeyShift) {
        constexpr ImGuiKey keys[]{ImGuiKey_1,ImGuiKey_2,ImGuiKey_3,ImGuiKey_4};
        for(int slot=0;slot<4;++slot) if(ImGui::IsKeyPressed(keys[slot],false)) {
            if(const auto* dest=ui::destination(prefs_.shortcuts[slot]); dest && ui::matches(*dest,"",vi,scripts_!=nullptr)) navigate(*dest);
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
            if (!ui::matches(dest,navigation_search_,vi,scripts_!=nullptr)) return;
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
    const std::string crumb = std::string("Aurora / ") + ui::nav_page(page_)->label;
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

    // Live GTA V controls: Enhanced, or Legacy once its native backend is attached (BackendKind::Native).
    const bool gta_v_live = game_ && page_ >= 1 && page_ <= 3 &&
                            (identity.target == GameTarget::GtaVEnhanced ||
                             (identity.target == GameTarget::GtaVLegacy && identity.backend == BackendKind::Native));
    const char* const edition = identity.target == GameTarget::GtaVLegacy ? "Legacy" : "Enhanced";
    if (gta_v_live) {
        const auto s = game_->snapshot();
        char section_title[48];
        game_state_line(s.status, s.player_valid);
        const auto player = [&](PlayerAction a) { player_request_status_ = game_->request_player_action(a) ? "Request queued" : "Request rejected"; };
        const auto vehicle = [&](VehicleAction a) { vehicle_request_status_ = game_->request_vehicle_action(a) ? "Request queued" : "Request rejected"; };
        if (!s.player_valid) note("Waiting for an explicitly enabled and validated offline story-mode sample.");
        if (page_ == 1) {
            std::snprintf(section_title, sizeof(section_title), "Player / %s", edition); section(section_title);
            if (s.player_valid) {
                ImGui::Text("Health: %d / %d | Wanted: %d", s.health, s.max_health, s.wanted);
                ImGui::Text("Position: %.2f, %.2f, %.2f", s.x,s.y,s.z);
                ImGui::Text("Heading: %.1f", s.heading);
            }
            ImGui::BeginDisabled(!s.writes_enabled);
            if (ImGui::Button("Restore health", {-1,0})) player({ActionKind::Heal});
            if (ImGui::Button("Clear wanted", {-1,0})) player({ActionKind::ClearWanted});
            bool god=s.god_requested, visible=s.visible;
            if (ImGui::Checkbox("Invincible", &god)) player({ActionKind::God,god});
            if (ImGui::Checkbox("Visible", &visible)) player({ActionKind::Visible,visible});
            ImGui::EndDisabled();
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
            ImGui::TextWrapped("%s | %s", player_request_status_, s.action_status);
            { char text[112]; std::snprintf(text, sizeof(text), "Wardrobe, weapons, teleport and other player modifiers have no live %s implementation.", edition); note(text); }
        } else if (page_ == 2) {
            std::snprintf(section_title, sizeof(section_title), "Current vehicle / %s", edition); section(section_title);
            if (s.vehicle_valid) {
                ImGui::Text("Model: %08llX", static_cast<unsigned long long>(s.vehicle_model));
                ImGui::Text("Speed: %.1f km/h", s.vehicle_speed*3.6f);
                ImGui::Text("Engine: %.1f | Body: %.1f", s.engine_health,s.body_health);
            }
            ImGui::BeginDisabled(!s.vehicle_valid || !s.vehicle_controls);
            if (ImGui::Button("Repair", {-1,0})) vehicle({VehicleKind::Repair});
            if (ImGui::Button("Wash", {-1,0})) vehicle({VehicleKind::Wash});
            ImGui::SliderInt("Dirt target (%)", &enhanced_dirt_percent_, 0, 100);
            if (ImGui::Button("Apply dirt level", {-1,0})) {
                if (auto a=enhanced::features::dirt_action(s, enhanced_dirt_percent_)) vehicle(*a);
            }
            ImGui::EndDisabled();
            ImGui::TextWrapped("%s | %s", vehicle_request_status_, s.vehicle_status);
            note("Driver-only changes. Spawning, ownership and tuning are unavailable.");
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
            if (ImGui::Button("Morning (07:00)", {-1,0})) { world_hour_=7; world_minute_=0; apply_clock(); }
            if (ImGui::Button("Noon (12:00)", {-1,0})) { world_hour_=12; world_minute_=0; apply_clock(); }
            if (ImGui::Button("Sunset (19:00)", {-1,0})) { world_hour_=19; world_minute_=0; apply_clock(); }
            if (ImGui::Button("Midnight (00:00)", {-1,0})) { world_hour_=0; world_minute_=0; apply_clock(); }
            ImGui::EndDisabled();
            ImGui::TextWrapped("%s | %s", player_request_status_, s.action_status);
            note("Weather, time scale and clock holds are unavailable.");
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
    case 12:
        draw_favourites(vi);
        break;
    case 11:
        draw_visuals();
        break;
    case 8: case 9: case 10:
        draw_reference_catalogue();
        break;
    default:
        draw_unavailable();
        break;
    }
    if (!visible_ || page_ != 3 || !vi) weather_cycle_=false;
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
        const char* state = game_state_label(snapshot.player_valid);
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
            if (result == "wanted cap zero verified")
                queue.push("Never Wanted: zero cap verified", NoticeTone::Success);
            else if (result == "wanted cap zero verified; residual wanted score remains")
                queue.push(result, NoticeTone::Warning);
            else if (result == "previous wanted cap restored or released")
                queue.push("Never Wanted disabled; cap restored or released", NoticeTone::Info);
            else if (result == "wanted score zero; police reports cancelled")
                queue.push("Wanted score zero; police reports cancelled", NoticeTone::Success);
            else if (result.starts_with("wanted score zero;") || result.starts_with("wanted clear returned;"))
                queue.push(result, NoticeTone::Warning);
            else
                queue.push("Player action returned; effect unverified", NoticeTone::Warning);
        }
        if (s.action_failed > player_failed_) queue.push("Player action rejected or faulted", NoticeTone::Error);
        if (s.vehicle_completed > vehicle_done_) {
            const std::string_view result = s.vehicle_status;
            if (result.starts_with("vehicle spawned;")) {
                const auto tone = result.find("not confirmed") != std::string_view::npos ||
                                  result.find("failed") != std::string_view::npos
                    ? NoticeTone::Warning : NoticeTone::Success;
                queue.push(result, tone);
            } else if (result == "ownership flags sent; sale eligibility unverified") {
                queue.push("Ownership flags sent; check sale eligibility", NoticeTone::Info);
            } else {
                queue.push("Vehicle action returned; check effect");
            }
        }
        if (s.vehicle_failed > vehicle_failed_) queue.push("Vehicle action rejected or faulted", NoticeTone::Error);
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
#include "ui/pages/player.inc"
#include "ui/pages/vehicles.inc"
#include "ui/pages/garage.inc"
void Dashboard::navigate(const ui::Destination& dest) {
    page_=dest.page;
    if(dest.page==1) {
        if(dest.group>=0) player_group_=dest.group;
        if(dest.tab>=0) player_tab_=dest.tab;
    } else if(dest.page==2) {
        if(dest.group>=0) vehicle_group_=dest.group;
        if(dest.tab>=0) vehicle_tab_=dest.tab;
    } else if(dest.page==4 && dest.tab>=0) lua_tab_=dest.tab;
    else if(dest.page==10 && dest.tab>=0) reference_tab_=dest.tab;
    else if(dest.page==8) location_tab_=dest.tab==1?1:0;
}
std::string_view Dashboard::current_destination(bool vi) const {
    std::string_view label;
    for(const auto& dest:ui::destinations) {
        if(dest.page!=page_ || !ui::matches(dest,"",vi,scripts_!=nullptr)) continue;
        if(dest.page==1 && ((dest.group>=0 && dest.group!=player_group_) || (dest.tab>=0 && dest.tab!=player_tab_))) continue;
        if(dest.page==2 && ((dest.group>=0 && dest.group!=vehicle_group_) || (dest.tab>=0 && dest.tab!=vehicle_tab_))) continue;
        if(dest.page==4 && dest.tab>=0 && dest.tab!=lua_tab_) continue;
        if(dest.page==10 && dest.tab>=0 && dest.tab!=reference_tab_) continue;
        if(dest.page==8 && dest.tab>=0 && dest.tab!=location_tab_) continue;
        label=dest.label;
    }
    return label;
}
#include "ui/pages/favourites.inc"

#include "ui/pages/locations.inc"
#include "ui/pages/reference_catalogue.inc"
#include "ui/pages/world.inc"
#include "ui/pages/diagnostics.inc"

#include "ui/pages/stats.inc"
#include "ui/pages/scripts.inc"
#include "ui/pages/settings.inc"

void Dashboard::draw_unavailable() {
    ImGui::TextDisabled("This workspace is intentionally empty.");
    ImGui::Spacing();
    ImGui::TextUnformatted("No inherited menu entries. No game backend connected.");
}

}

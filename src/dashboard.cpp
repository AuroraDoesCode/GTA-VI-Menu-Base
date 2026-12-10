#define AURORA_GAME_VERSION "0.6.1"
#include "dashboard.hpp"
#include "composition_layout.hpp"
#include "notification_layout.hpp"
#include "vehicle_catalog.hpp"
#include "stat_catalog.hpp"
#include "natives/stat_actions.hpp"
#include "natives/vehicle_actions.hpp"
#include "natives/player_actions.hpp"
#include <algorithm>
#include <iterator>
#include <cmath>
#include <cfloat>
#include "dashboard_layout.hpp"
#include "games/gta_vi/features/weapons/balanced_loadout.hpp"
#include "games/gta_vi/features/weapons/reference_catalogue.hpp"
#include <cstdio>
#include <exception>
#include <cstring>
namespace aurora {
namespace {
constexpr ImU32 Bg = IM_COL32(17, 12, 26, 255), Side = IM_COL32(20, 13, 32, 255),
                Card = IM_COL32(37, 22, 54, 255), Edge = IM_COL32(121, 55, 161, 255),
                White = IM_COL32(245, 241, 255, 255), Muted = IM_COL32(177, 170, 199, 255),
                Green = IM_COL32(118, 225, 176, 255);
constexpr const char* Pages[] = {"Overview",      "Player",   "Vehicles", "World",
                                 "Lua & scripts", "Settings", "Stats",    "Diagnostics"};
constexpr int Icons[] = {0, 2, 3, 9, 17, 18, 13, 19};
constexpr ImGuiWindowFlags Fixed = ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse;
std::string name(const std::filesystem::path& p) {
    auto s = p.u8string();
    return {s.begin(), s.end()};
}
void line(ImDrawList* d, ImVec2 a, ImVec2 b, ImU32 c = Edge) {
    // Snap one-pixel separators to pixel centres for stable alignment.
    d->AddLine({std::floor(a.x) + .5f, std::floor(a.y) + .5f},
               {std::floor(b.x) + .5f, std::floor(b.y) + .5f}, c);
}
void text(ImDrawList* d, float x, float y, ImU32 c, const char* t, float size = 18) {
    d->AddText(ImGui::GetFont(), size, ImVec2(x, y), c, t);
}
// Layer translucent copies behind crisp artwork, rather than blurring the text.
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
    // Accent and text share a common inset; no overlapping strokes.
    d->AddRectFilled({left, p.y + inset}, {left + 3, end.y - inset}, accent, 1.5f);
    d->PushClipRect({left + 9, p.y}, {end.x - inset, end.y}, true);
    text(d, left + 11, p.y + 13, Muted, title, 15);
    text(d, left + 11, p.y + 35, White, value, 23);
    text(d, left + 11, p.y + 62, Muted, note, 15);
    d->PopClipRect();
}
// Render-only helpers: no game access or writes.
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
    // Full-width hit target and switch, with a label outside the button.
    const float width = ImGui::GetContentRegionAvail().x,
                height = std::max(ImGui::GetFrameHeight() + 10, 39.f);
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
    d->AddText({a.x + 12, a.y + 5}, fg, label);
    if (description)
        text(d, a.x + 12, a.y + 23, muted, description, 14);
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
    const float width = ImGui::GetContentRegionAvail().x, gap = 10.f,
                half = std::max(1.f, (width - gap) * 0.5f);
    auto p = ImGui::GetCursorScreenPos();
    auto* d = ImGui::GetWindowDrawList();
    const auto draw = [&](ImVec2 q, const char* label, const char* value) {
        d->AddRectFilled(q, {q.x + half, q.y + 54}, Card, 7);
        d->AddRect(q, {q.x + half, q.y + 54}, Edge, 7);
        d->PushClipRect({q.x + 10, q.y}, {q.x + half - 8, q.y + 54}, true);
        text(d, q.x + 12, q.y + 7, Muted, label, 14);
        text(d, q.x + 12, q.y + 24, accent, value, 20);
        d->PopClipRect();
    };
    draw(p, a, av);
    draw({p.x + half + gap, p.y}, b, bv);
    ImGui::Dummy({width, 54});
}
void tab_row(const char* id, const char* const* labels, int count, int& active) {
    ImGui::PushID(id);
    const float gap = ImGui::GetStyle().ItemSpacing.x;
    const float w = std::max(1.f, (ImGui::GetContentRegionAvail().x - gap * (count - 1)) / count);
    for (int i = 0; i < count; ++i) {
        if (i)
            ImGui::SameLine();
        ImGui::PushID(i);
        if (active == i)
            ImGui::PushStyleColor(ImGuiCol_Button, ImGui::GetStyleColorVec4(ImGuiCol_CheckMark));
        const bool pressed = ImGui::Button(labels[i], {w, 32});
        if (active == i)
            ImGui::PopStyleColor();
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
        // Independent ImGui windows, constrained to the existing interactive composition region.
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
} // namespace
Dashboard::Dashboard(Dx12& graphics, Scripts* scripts, std::filesystem::path assets, bool in_game,
                     GamePort* game)
    : graphics_(graphics), assets_(std::move(assets)), scripts_(scripts), game_(game), in_game_(in_game) {
    visible_ = !in_game_;
    prefs_ = load_preferences(assets_.parent_path() / "preferences.cfg");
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
void Dashboard::draw_speedometer(ImVec2 screen) {
    if (!prefs_.speedometer || !graphics_.composition() || !game_) return;
    const auto s = game_->snapshot();
    if (!s.vehicle_valid) return;
    const auto r = speedometer_layout(static_cast<int>(screen.x), static_cast<int>(screen.y));
    if (!r.w || !r.h) return;
    speedometer_drawn_ = true;
    auto* dl = ImGui::GetForegroundDrawList();
    const ImVec2 a{float(r.x),float(r.y)}, b{float(r.x+r.w),float(r.y+r.h)};
    dl->AddRectFilled(a,b,Card,8);
    dl->AddRect(a,b,Edge,8);
    char speed[48]{};
    std::snprintf(speed,sizeof(speed),"%.0f KM/H  /  %.0f MPH",s.vehicle_speed*3.6f,s.vehicle_speed*2.236936f);
    text(dl,a.x+12,a.y+8,Muted,"AURORA / SPEED",14);
    text(dl,a.x+12,a.y+28,White,speed,20);
}
void Dashboard::draw_script_hud() {
    if(scripts_) { HudPort port(graphics_,assets_,script_hud_bounds_); scripts_->draw_hud(port); }
}
void Dashboard::draw_script_windows() {
    if(scripts_&&visible_) { Port port(graphics_,assets_); scripts_->draw_windows(port); }
}
void Dashboard::draw() {
    script_hud_bounds_={};
    drawn_notice_count_ = 0;
    speedometer_drawn_ = false;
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
    if (!visible_ && in_game_) {
        const auto screen = ImGui::GetIO().DisplaySize;
        if (graphics_.composition() && notices_enabled_ && prefs_.closed_notices)
            draw_notifications({0.f,0.f},screen.x,screen.y);
        draw_speedometer(screen);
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
    const ImU32 selected = purple_ ? IM_COL32(80, 36, 116, 255) : IM_COL32(24, 61, 72, 255);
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
    style.ItemSpacing = {8, 4};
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
    float side = std::min(86.0f, w * 0.17f);
    ImVec2 position = {screen.x - w - 24, std::max(24.0f, (screen.y - h) * 0.5f)};
    if (graphics_.composition()) {
        const auto layout = composition_layout(static_cast<int>(screen.x), static_cast<int>(screen.y));
        position = {static_cast<float>(layout.x), static_cast<float>(layout.y)};
        w = static_cast<float>(layout.w);
        h = static_cast<float>(layout.h);
    }
    ImGui::SetNextWindowPos(position, ImGuiCond_Always);
    ImGui::SetNextWindowSize({w, h}, ImGuiCond_Always);
    ImGui::Begin("Aurora###native", nullptr,
                 ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings |
                     Fixed);
    auto p = ImGui::GetWindowPos();
    auto d = ImGui::GetWindowDrawList();
    // R107-inspired shell: full-width masthead, compact icon rail, breadcrumb and footer.
    d->AddRectFilledMultiColor({p.x + 2, p.y + 59}, {p.x + w - 2, p.y + h - 2}, Bg, Bg,
                               IM_COL32(39, 17, 60, 255), IM_COL32(39, 17, 60, 255));
    d->AddRect({p.x + 1, p.y + 1}, {p.x + w - 1, p.y + h - 1}, accent, 12, 0, 1.4f);
    // Shared shell edges keep the breadcrumb, masthead and footer aligned.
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
    const float nav_h = std::clamp((h - 112.f) / 8.f, 38.f, 56.f);
    for (int i : {0, 1, 6, 2, 3, 4, 7, 5}) {
        ImGui::PushID(i);
        const float row_w = ImGui::GetContentRegionAvail().x;
        auto a = ImGui::GetCursorScreenPos();
        bool hit = ImGui::InvisibleButton("nav", {row_w, nav_h});
        auto* dl = ImGui::GetWindowDrawList();
        if (page_ == i || ImGui::IsItemHovered()) {
            dl->AddRectFilled(a, {a.x + row_w, a.y + nav_h}, page_ == i ? accent : selected, 8);
            if (page_ == i)
                dl->AddRect(a, {a.x + row_w, a.y + nav_h}, pink, 8);
        }
        const float icon = std::max(1.f, std::min(30.f, std::min(row_w - 4, nav_h - 8)));
        if (atlas_) {
            int n = Icons[i];
            float u = (n % 5) / 5.0f, v = (n / 5) / 4.0f;
            const float x = a.x + (row_w - icon) * .5f, y = a.y + (nav_h - icon) * .5f;
            glowing_icon(dl, atlas_, {x, y}, icon, {u, v}, {u + 0.2f, v + 0.25f}, page_ == i);
        } else {
            char fallback[] = {Pages[i][0], 0};
            glowing_text(dl, a.x + (row_w - 12) * .5f, a.y + (nav_h - 20) * .5f, White, fallback, 20);
        }
        if (ImGui::IsItemHovered())
            ImGui::SetTooltip("%s", Pages[i]);
        if (hit)
            page_ = i;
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
    std::string crumb = std::string("Aurora / ") + Pages[page_];
    text(d, p.x + cx + 14, p.y + 76, White, crumb.c_str(), 22);
    const char* renderer =
        graphics_.composition() ? "IMGUI RENDER" : (in_game_ ? "NATIVE RENDER" : "FOUNDATION");
    const float rw = font->CalcTextSizeA(14, 1000, 0, renderer).x;
    text(d, p.x + right - 14 - rw, p.y + 80, accent, renderer, 14);
    ImGui::SetCursorPos({cx, shell.content_top});
    ImGui::PushID(page_);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, {8, 8});
    ImGui::BeginChild("content", {cw, shell.content_height}, ImGuiChildFlags_AlwaysUseWindowPadding,
                      ImGuiWindowFlags_NoBackground);
    ImGui::PopStyleVar();
    // Edition-specific workspaces must not expose VI catalogs or unsupported actions.
    const auto identity = game_ ? game_->identity() : GameIdentity{};
    if (game_ && uses_gta_v_gameplay_workspace(identity.target, page_)) {
        const auto s = game_->snapshot();
        const bool legacy = identity.target == GameTarget::GtaVLegacy;
        status_line(s.status, s.player_valid);
        const auto player = [&](PlayerAction a) { player_request_status_ = game_->request_player_action(a) ? "Request queued" : "Request rejected"; };
        const auto vehicle = [&](VehicleAction a) { vehicle_request_status_ = game_->request_vehicle_action(a) ? "Request queued" : "Request rejected"; };
        if (identity.backend == BackendKind::Preview)
            note("Gameplay backend unavailable; controls remain disabled.");
        if (!s.player_valid) note("Waiting for an explicitly enabled and validated offline story-mode sample.");
        if (page_ == 1) {
            section(legacy ? "Player / Legacy" : "Player / Enhanced");
            if (s.player_valid) {
                ImGui::Text("Health: %d / %d | Wanted: %d", s.health, s.max_health, s.wanted);
                ImGui::Text("Position: %.2f, %.2f, %.2f", s.x,s.y,s.z);
                ImGui::Text("Heading: %.1f", s.heading);
            } else {
                ImGui::TextDisabled("Health: -- / -- | Wanted: --");
                ImGui::TextDisabled("Position: --, --, --");
                ImGui::TextDisabled("Heading: --");
            }
            ImGui::BeginDisabled(!s.writes_enabled);
            if (ImGui::Button("Restore health", {-1,0})) player({ActionKind::Heal});
            if (ImGui::Button("Clear wanted", {-1,0})) player({ActionKind::ClearWanted});
            bool god=s.god_requested, visible=s.visible;
            if (ImGui::Checkbox("Invincible", &god)) player({ActionKind::God,god});
            if (ImGui::Checkbox("Visible", &visible)) player({ActionKind::Visible,visible});
            ImGui::EndDisabled();
            ImGui::TextWrapped("%s | %s", player_request_status_, s.action_status);
            note("Weapons, teleport and other player modifiers are not enabled in this revision.");
        } else if (page_ == 2) {
            section(legacy ? "Current vehicle / Legacy" : "Current vehicle / Enhanced");
            if (s.vehicle_valid) {
                ImGui::Text("Model: %08llX", static_cast<unsigned long long>(s.vehicle_model));
                ImGui::Text("Speed: %.1f km/h", s.vehicle_speed*3.6f);
                ImGui::Text("Engine: %.1f | Body: %.1f", s.engine_health,s.body_health);
            } else {
                ImGui::TextDisabled("Model: --");
                ImGui::TextDisabled("Speed: -- km/h");
                ImGui::TextDisabled("Engine: -- | Body: --");
            }
            ImGui::BeginDisabled(!s.vehicle_valid || !s.vehicle_controls);
            if (ImGui::Button("Repair", {-1,0})) vehicle({VehicleKind::Repair});
            if (ImGui::Button("Wash", {-1,0})) vehicle({VehicleKind::Wash});
            ImGui::EndDisabled();
            ImGui::TextWrapped("%s | %s", vehicle_request_status_, s.vehicle_status);
            note("Driver-only changes. Spawning, ownership and tuning are unavailable.");
        } else {
            section(legacy ? "World / Legacy" : "World / Enhanced");
            if (s.clock_valid) ImGui::Text("Clock: %02d:%02d", s.clock_hour,s.clock_minute);
            else ImGui::TextDisabled("Clock: --:--");
            ImGui::BeginDisabled(!s.writes_enabled || !s.clock_valid);
            ImGui::SliderInt("Hour", &world_hour_,0,23);
            ImGui::SliderInt("Minute", &world_minute_,0,59);
            if (ImGui::Button("Apply time", {-1,0})) player({ActionKind::SetClock,false,float(world_hour_),float(world_minute_)});
            ImGui::EndDisabled();
            ImGui::TextWrapped("%s | %s", player_request_status_, s.action_status);
            note("Weather, time scale and clock holds are unavailable.");
        }
    } else if (game_ && identity.target == GameTarget::GtaVLegacy && page_ == 6) {
        const auto s = game_->snapshot();
        status_line(s.status, s.player_valid);
        section("Stats / Legacy");
        ImGui::TextDisabled("Edition-specific stat catalog unavailable.");
        note("No GTA VI stat entries are displayed in Legacy.");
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
    default:
        draw_unavailable();
        break;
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
        const char* state = identity.backend == BackendKind::Preview ? "UI / SDK preview" : (snapshot.player_valid ? "Native bridge ready" : "Waiting for game");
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
        queue.push("Native bridge ready", NoticeTone::Success);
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

void Dashboard::draw_overview(ImU32 accent) {
    auto a = ImGui::GetCursorScreenPos();
    float width = ImGui::GetContentRegionAvail().x, gap = 16, card_w = std::max(1.0f, (width - gap) * 0.5f);
    float ch = 92;
    const auto sec =
        std::chrono::duration_cast<std::chrono::seconds>(std::chrono::steady_clock::now() - start_).count();
    char elapsed[40], running[32];
    std::snprintf(elapsed, sizeof(elapsed), "%02lld:%02lld:%02lld", static_cast<long long>(sec / 3600),
                  static_cast<long long>(sec / 60 % 60), static_cast<long long>(sec % 60));
    std::snprintf(running, sizeof(running), "%zu loaded", scripts_ ? scripts_->running_count() : 0);
    auto* dl = ImGui::GetWindowDrawList();
    card(dl, a, {card_w, ch}, "LUA RUNTIME", scripts_ ? "READY" : "DISABLED",
         scripts_ ? "Embedded Lua 5.4" : "Menu-only test", scripts_ ? Green : Muted);
    card(dl, {a.x + card_w + gap, a.y}, {card_w, ch}, "RENDERER", "DIRECTX 12",
         graphics_.composition() ? "ImGui render" : "Native GPU rendering", accent);
    card(dl, {a.x, a.y + ch + gap}, {card_w, ch}, "SESSION UPTIME", elapsed,
         in_game_ ? "Game overlay" : "Standalone preview", accent);
    card(dl, {a.x + card_w + gap, a.y + ch + gap}, {card_w, ch}, "SCRIPTS", running,
         "Load from Lua & scripts", accent);
    ImGui::Dummy({width, ch * 2 + gap});
    ImGui::Spacing();
    if (game_) {
        auto s = game_->snapshot();
        section("Game backend");
        const auto identity = game_->identity();
        ImGui::Text("%s / %s", game_display_name(identity.target), backend_name(identity.backend));
        status_line(s.status, s.player_valid);
        if (identity.backend != BackendKind::Preview)
            ImGui::TextDisabled("Natives Registered (discovered): %llu   Ambiguous: %llu",
                    static_cast<unsigned long long>(s.native_count),
                    static_cast<unsigned long long>(s.ambiguous_count));
    } else
        ImGui::TextDisabled("No game backend connected.");
}

void Dashboard::draw_player(const GameSnapshot& s, ImU32 accent) {
    status_line(s.status, s.player_valid && s.writes_enabled);
    char hp[32] = "--", wanted[24] = "--";
    if (s.player_valid)
        std::snprintf(hp, sizeof(hp), "%d", s.health);
    if (s.extras_valid) {
        std::snprintf(hp, sizeof(hp), "%d / %d", s.health, s.max_health);
        std::snprintf(wanted, sizeof(wanted), "%d", s.wanted);
    }
    metric_pair("HEALTH", hp, "WANTED LEVEL", wanted, accent);
    {
        const char* groups[] = {"General", "Weapons"};
        tab_row("player_group", groups, 2, player_group_);
        if (player_group_ == 0) {
            const char* tabs[] = {"Status", "Protection", "Teleport", "Abilities"};
            tab_row("player_tab", tabs, 4, player_tab_);
        }
        if (player_group_ == 0 && player_tab_ == 0) {
            panels(
                "player_summary",
                [&] {
                    section("Character status");
                    if (s.player_valid) {
                        ImGui::Text("Health: %d", s.health);
                        ImGui::Text("Heading: %.1f deg", s.heading);
                        ImGui::Text("Position: %.2f, %.2f, %.2f", s.x, s.y, s.z);
                        ImGui::Text("Vehicle: %s", s.in_vehicle ? "In vehicle" : "On foot");
                    } else
                        note("Waiting for a validated character sample.");
                },
                [&] {
                    section("Quick access");
                    if (ImGui::Button("Basic controls", {-1, 0}))
                        player_tab_ = 1;
                    if (ImGui::Button("Teleport & bookmarks", {-1, 0}))
                        player_tab_ = 2;
                    if (ImGui::Button("Weapons", {-1, 0}))
                        player_group_ = 1;
                    if (ImGui::Button("Native diagnostics", {-1, 0}))
                        page_ = 7;
                });
        } else if (player_group_ == 0 && player_tab_ == 1) {
            auto submit = [&](PlayerAction a) {
                player_request_status_ =
                    game_->request_player_action(a) ? "Request queued" : "Request rejected";
                if (std::string_view(player_request_status_) == "Request rejected") notices().push("Player request refused", NoticeTone::Warning);
            };
            const bool ready = s.player_valid && s.writes_enabled;
            panels(
                "basic_panels",
                [&] {
                    section("Protection & visibility");
                    toggle_row("god", "God mode", "Requested invincibility", s.god_requested, ready,
                               [&](bool v) { submit({ActionKind::God, v}); });
                    toggle_row("visible", "Player visible", "Show or hide the player", s.visible,
                               ready && s.extras_valid, [&](bool v) { submit({ActionKind::Visible, v}); });
                    toggle_row("never", "Never wanted", "Prevent escalation using the wanted cap",
                               s.never_wanted, ready && s.wanted_cap_available,
                               [&](bool v) { submit({ActionKind::NeverWanted, v}); });
                },
                [&] {
                    section("Quick actions");
                    toggle_row("auto_heal", "Auto heal", "Current character; once per second if injured", s.auto_heal, ready,
                               [&](bool v) { submit({ActionKind::AutoHeal, v}); });
                    ImGui::BeginDisabled(!ready);
                    if (ImGui::Button("Restore health", {-1, 0}))
                        submit({ActionKind::Heal});
                    ImGui::BeginDisabled(!native::extra_available(s.player_extra_mask, ActionKind::CleanPlayer));
                    if (ImGui::Button("Clean & dry player", {-1, 0})) submit({ActionKind::CleanPlayer});
                    ImGui::EndDisabled();
                    ImGui::BeginDisabled(!native::extra_available(s.player_extra_mask, ActionKind::RestoreVitals));
                    if (ImGui::Button("Restore health & vitals", {-1, 0}))
                        submit({ActionKind::RestoreVitals});
                    ImGui::EndDisabled();
                    if (ImGui::Button("Clear wanted & reports", {-1, 0}))
                        submit({ActionKind::ClearWanted});
                    ImGui::EndDisabled();
                    if (s.wanted_cap_available)
                        ImGui::TextDisabled("Maximum wanted level: %d", s.wanted_cap);
                    else
                        note("Wanted cap unavailable.");
                    if (s.wanted_score_available)
                        ImGui::TextDisabled("Wanted score: %d", s.wanted_score);
                    else
                        note("Wanted score unavailable.");
                    note("Regional bounty / vehicle heat reset not verified.");
                });
        } else if (player_group_ == 0 && player_tab_ == 3) {
            const bool ready = s.player_valid && s.writes_enabled;
            auto submit = [&](PlayerAction a) {
                player_request_status_ =
                    game_->request_player_action(a) ? "Request queued" : "Request rejected";
                if (std::string_view(player_request_status_) == "Request rejected") notices().push("Player request refused", NoticeTone::Warning);
            };
            auto available = [&](ActionKind k) {
                return ready && native::extra_available(s.player_extra_mask, k);
            };
            panels(
                "preference_panels",
                [&] {
                    section("Ragdoll", "One-shot setting; restore before missions.");
                    ImGui::BeginDisabled(!ready || !s.ragdoll_available);
                    pair_buttons(
                        "ragdoll", "Block ragdoll", "Allow ragdoll",
                        [&] { submit({ActionKind::Ragdoll, false}); },
                        [&] { submit({ActionKind::Ragdoll, true}); });
                    ImGui::EndDisabled();
                    section("Health adjustment");
                    ImGui::BeginDisabled(!ready);
                    stepper("health_pct", "Health percentage", health_percent_, 1, 100, 5, "%.0f%%");
                    if (ImGui::Button("Set health percentage", {-1, 0}))
                        submit({ActionKind::HealthPercent, false, health_percent_});
                    ImGui::EndDisabled();
                },
                [&] {
                    section("Movement & protection");
                    ImGui::BeginDisabled(!available(ActionKind::FreezePlayer) || s.in_vehicle);
                    pair_buttons("freeze_player", "Freeze player", "Unfreeze player",
                        [&] { submit({ActionKind::FreezePlayer, true}); },
                        [&] { submit({ActionKind::FreezePlayer, false}); });
                    ImGui::EndDisabled();
                    ImGui::BeginDisabled(!available(ActionKind::Seatbelt));
                    pair_buttons(
                        "seatbelt", "Enable seatbelt", "Reset seatbelt",
                        [&] { submit({ActionKind::Seatbelt, true}); },
                        [&] { submit({ActionKind::Seatbelt, false}); });
                    ImGui::EndDisabled();
                    ImGui::BeginDisabled(!available(ActionKind::Heading) || s.in_vehicle);
                    stepper("heading", "Heading", heading_, 0, 360, 15, "%.0f deg");
                    if (ImGui::Button("Apply heading", {-1, 0}))
                        submit({ActionKind::Heading, false, heading_});
                    ImGui::EndDisabled();
                });
        } else if (player_group_ == 1) {
            auto submit = [&](PlayerAction a) {
                player_request_status_ =
                    game_->request_player_action(a) ? "Request queued" : "Request rejected";
                if (std::string_view(player_request_status_) == "Request rejected") notices().push("Player request refused", NoticeTone::Warning);
            };
            auto available = [&](ActionKind k) {
                return s.writes_enabled && native::extra_available(s.player_extra_mask, k);
            };
            panels(
                "weapon_panels",
                [&] {
                    section("Ammo");
                    toggle_row("infinite_ammo", "Unlimited ammo / no reload",
                               "No reload on current character", s.infinite_ammo_requested,
                               available(ActionKind::InfiniteAmmo),
                               [&](bool v) { submit({ActionKind::InfiniteAmmo, v}); });
                    ImGui::BeginDisabled(!available(ActionKind::RefillAmmo));
                    if (ImGui::Button("Refill current weapon", {-1, 0}))
                        submit({ActionKind::RefillAmmo});
                    ImGui::EndDisabled();
                },
                [&] {
                    section("Weapon collections");
                    ImGui::BeginDisabled(!available(ActionKind::GiveWeaponSet));
                    const char* names[] = {"Basic", "Gunslinger", "Heavy", "Stealth"};
                    ImGui::SetNextItemWidth(-1);
                    ImGui::Combo("##weapon_set", &weapon_set_, names, 4);
                    if (ImGui::Button("Request selected set", {-1, 0}))
                        submit({ActionKind::GiveWeaponSet, false, static_cast<float>(weapon_set_)});
                    if (ImGui::Button("Request all weapon sets", {-1, 0}))
                        submit({ActionKind::GiveAllWeapons});
                    ImGui::EndDisabled();
                    note("Four reference cheat collections. Actual inventory coverage is not verified.");
                    if (game_->identity().target == GameTarget::GtaVI &&
                        ImGui::CollapsingHeader("Balanced wheel planner")) {
                        namespace wheel = aurora::vi::weapons;
                        note("Bundled reference labels; not verified against the running game. Preview only.");
                        ImGui::Checkbox("Use bundled catalogue", &wheel_reference_enabled_);
                        std::vector<wheel::Entry> catalogue;
                        if (wheel_reference_enabled_) catalogue = wheel::reference_catalogue();
                        for (std::size_t i = 0; i < wheel::classes.size(); ++i) {
                            wheel::merge_display_entries(catalogue,
                                wheel::parse_display_names(wheel_preview_names_[i], i));
                        }
                        ImGui::SetNextItemWidth(-1);
                        ImGui::InputTextWithHint("##wheel_search", "Search display names", wheel_search_, sizeof(wheel_search_));
                        ImGui::SetNextItemWidth(-1);
                        const char* category_label = wheel_browser_category_ < 0 ? "All categories" :
                            wheel::classes[static_cast<std::size_t>(wheel_browser_category_)].data();
                        if (ImGui::BeginCombo("##wheel_browser_category", category_label)) {
                            if (ImGui::Selectable("All categories", wheel_browser_category_ < 0)) wheel_browser_category_ = -1;
                            for (int i = 0; i < static_cast<int>(wheel::classes.size()); ++i) {
                                if (ImGui::Selectable(wheel::classes[i].data(), wheel_browser_category_ == i))
                                    wheel_browser_category_ = i;
                            }
                            ImGui::EndCombo();
                        }
                        const auto visible = wheel::filter_catalogue(catalogue, wheel_browser_category_, wheel_search_);
                        ImGui::Text("Browser: %zu / %zu labels", visible.size(), catalogue.size());
                        if (ImGui::BeginChild("##wheel_browser", ImVec2(0, 132), true)) {
                            for (const auto& entry : visible)
                                ImGui::TextWrapped("%s: %s", wheel::classes[entry.category].data(), entry.name.c_str());
                        }
                        ImGui::EndChild();
                        if (ImGui::TreeNode("Custom display names")) {
                            ImGui::SetNextItemWidth(-1);
                            if (ImGui::BeginCombo("##wheel_category", wheel::classes[wheel_preview_category_].data())) {
                                for (int i = 0; i < static_cast<int>(wheel::classes.size()); ++i) {
                                    if (ImGui::Selectable(wheel::classes[i].data(), wheel_preview_category_ == i))
                                        wheel_preview_category_ = i;
                                }
                                ImGui::EndCombo();
                            }
                            ImGui::InputTextMultiline("##wheel_names", wheel_preview_names_[wheel_preview_category_],
                                                      sizeof(wheel_preview_names_[0]), {-1, 75});
                            if (ImGui::Button("Clear custom labels", {-1, 0}))
                                std::memset(wheel_preview_names_, 0, sizeof(wheel_preview_names_));
                            ImGui::TreePop();
                        }
                        ImGui::Checkbox("Balance filtered results", &wheel_balance_filtered_);
                        const auto preview = wheel::balanced_preview(wheel_balance_filtered_ ? visible : catalogue);
                        ImGui::Text("Preview: %zu / %zu", preview.size(), wheel::default_limit);
                        for (const auto& entry : preview)
                            ImGui::TextWrapped("%s: %s", wheel::classes[entry.category].data(), entry.name.c_str());
                        if (preview.empty()) note("No matching display names.");
                    }
                });
        } else if (player_group_ == 0 && player_tab_ == 2) {
            panels(
                "teleport_panels",
                [&] {
                    section("Move to coordinates",
                            "Offline only. Stand on foot in a safe area before teleporting.");
                    if (s.player_valid)
                        ImGui::Text("Current: %.2f, %.2f, %.2f", s.x, s.y, s.z);
                    ImGui::BeginDisabled(!s.player_valid || !s.writes_enabled);
                    ImGui::SetNextItemWidth(-1);
                    ImGui::InputFloat3("##coordinates", teleport_, "%.2f");
                    if (ImGui::Button("Use current position", {-1, 0})) {
                        teleport_[0] = s.x;
                        teleport_[1] = s.y;
                        teleport_[2] = s.z;
                    }
                    ImGui::BeginDisabled(s.in_vehicle);
                    if (ImGui::Button("Teleport to coordinates", {-1, 0}))
                        player_request_status_ =
                            game_->request_player_action(
                                {ActionKind::Teleport, false, teleport_[0], teleport_[1], teleport_[2]})
                                ? "Request queued"
                                : "Request rejected";
                    ImGui::BeginDisabled(!s.undo_teleport);
                    if (ImGui::Button("Undo last teleport", {-1,0}))
                        player_request_status_ = game_->request_player_action({ActionKind::UndoTeleport}) ? "Return request queued" : "Request rejected";
                    ImGui::EndDisabled();
                    ImGui::EndDisabled();
                    ImGui::EndDisabled();
                    if (s.in_vehicle)
                        note("Exit the vehicle to teleport.");
                },
                [&] {
                    section("Saved location");
                    ImGui::BeginDisabled(!s.player_valid);
                    if (ImGui::Button("Save current location", {-1, 0})) {
                        bookmark_[0] = s.x;
                        bookmark_[1] = s.y;
                        bookmark_[2] = s.z;
                        bookmark_valid_ = true;
                        store_preferences();
                    }
                    ImGui::EndDisabled();
                    ImGui::BeginDisabled(!bookmark_valid_ || !s.player_valid || !s.writes_enabled ||
                                         s.in_vehicle);
                    if (ImGui::Button("Return to saved location", {-1, 0}))
                        player_request_status_ =
                            game_->request_player_action(
                                {ActionKind::Teleport, false, bookmark_[0], bookmark_[1], bookmark_[2]})
                                ? "Request queued"
                                : "Request rejected";
                    ImGui::EndDisabled();
                    if (bookmark_valid_ && ImGui::Button("Forget saved location", {-1, 0})) {
                        bookmark_valid_ = false; store_preferences();
                    }
                    if (bookmark_valid_)
                        ImGui::TextDisabled("Saved: %.2f, %.2f, %.2f", bookmark_[0], bookmark_[1],
                                            bookmark_[2]);
                });
        }
    }
    section("Action status");
    ImGui::TextWrapped("%s%s%s", player_request_status_, *player_request_status_ ? " | " : "",
                       s.action_status);
    ImGui::TextDisabled("Completed: %llu | Rejected: %llu",
                        static_cast<unsigned long long>(s.action_completed),
                        static_cast<unsigned long long>(s.action_failed));
    if (!s.writes_enabled)
        note("Player controls become available after native validation and a live sample.");
}

void Dashboard::draw_vehicles(const GameSnapshot& s, ImU32 accent) {
    auto submit = [&](VehicleAction a) {
        vehicle_request_status_ =
            game_->request_vehicle_action(a) ? "Vehicle request queued" : "Vehicle request rejected";
        if (std::string_view(vehicle_request_status_) == "Vehicle request rejected") notices().push("Vehicle request refused", NoticeTone::Warning);
    };
    const char* ready_status = s.vehicle_controls && s.player_valid
        ? (s.vehicle_valid ? "Current vehicle available" : (vehicle_group_ == 0 ? "On foot | Select a vehicle to spawn" : "On foot | Enter a vehicle to modify it"))
        : s.vehicle_status;
    status_line(ready_status, s.vehicle_controls);
    char speed[32] = "--", model[96] = "--";
    if (s.player_valid && !s.in_vehicle) {
        std::snprintf(speed,sizeof(speed),"On foot");
        std::snprintf(model,sizeof(model),"No vehicle");
    }
    if (s.vehicle_valid) {
        std::snprintf(speed, sizeof(speed), "%.1f km/h", s.vehicle_speed * 3.6f);
        const auto* current = find_vehicle_model(s.vehicle_model);
        if (current) std::snprintf(model, sizeof(model), "%s", current->name);
        else std::snprintf(model, sizeof(model), "%016llX", static_cast<unsigned long long>(s.vehicle_model));
    }
    metric_pair("CURRENT SPEED", speed, "CURRENT MODEL", model, accent);
    {
        const char* groups[] = {"Spawner", "Current vehicle", "Tuning"};
        tab_row("vehicle_group", groups, 3, vehicle_group_);
        if (vehicle_group_ == 1) {
            const char* tabs[] = {"Health & protection", "Doors, lights & engine"};
            tab_row("vehicle_tabs", tabs, 2, vehicle_tab_);
        }
        if (vehicle_group_ == 0) {
            const auto spawn_key = native::parse_model(vehicle_model_);
            const char* selected_name = nullptr;
            for (const auto& m : vehicle_catalog)
                if (m.key == spawn_key) {
                    selected_name = m.name;
                    break;
                }
            panels(
                "spawner_panels",
                [&] {
                    section("Spawn vehicle");
                    ImGui::TextWrapped("Selected: %s",
                                       selected_name
                                           ? selected_name
                                           : (spawn_key ? vehicle_model_ : "Choose a vehicle from the catalog"));
                    if (selected_name) {
                        const auto* model = find_vehicle_model(spawn_key);
                        if (model) ImGui::TextDisabled("Class: %s", vehicle_class_name(model->category));
                    }
                    ImGui::BeginDisabled(!find_vehicle_model(spawn_key));
                    const bool favourite = has_model(favourite_models_, spawn_key);
                    if (ImGui::Button(favourite ? "Remove favourite" : "Add to favourites", {-1, 0})) {
                        toggle_favourite(favourite_models_, spawn_key);
                        store_preferences();
                    }
                    ImGui::EndDisabled();
                    ImGui::BeginDisabled(!last_spawned_model_);
                    if (ImGui::Button("Select last spawned", {-1, 0}))
                        std::snprintf(vehicle_model_, sizeof(vehicle_model_), "%016llX",
                                      static_cast<unsigned long long>(last_spawned_model_));
                    ImGui::EndDisabled();
                    ImGui::Checkbox("Enter driver seat", &warp_spawn_);
                    ImGui::Checkbox("Settle onto ground", &ground_spawn_);
                    ImGui::TextDisabled("Ownership flags applied automatically when available.");
                    ImGui::BeginDisabled(!s.spawn_available || s.spawn_busy || s.in_vehicle || !spawn_key);
                    if (ImGui::Button("Spawn selected vehicle", {-1, 36}))
                        submit({VehicleKind::Spawn, warp_spawn_, 0, spawn_key, ground_spawn_});
                    ImGui::EndDisabled();
                    if (s.spawn_busy)
                        note("Spawn pending; duplicate requests blocked.");
                    else if (s.in_vehicle)
                        note("Exit your vehicle before spawning.");
                    else
                        note("Spawn about 8 m ahead; keep the area clear.");
                    ImGui::BeginDisabled(!s.spawn_available || s.spawn_busy || s.in_vehicle || !last_spawned_model_);
                    if (ImGui::Button("Respawn last vehicle", {-1, 0}))
                        submit({VehicleKind::Spawn, warp_spawn_, 0, last_spawned_model_, ground_spawn_});
                    ImGui::EndDisabled();
                    if (ImGui::CollapsingHeader("Advanced model key")) {
                        ImGui::SetNextItemWidth(-1);
                        ImGui::InputTextWithHint("##model_key", "64-bit hexadecimal model key",
                                                 vehicle_model_, sizeof(vehicle_model_));
                        ImGui::BeginDisabled(!s.vehicle_valid);
                        if (ImGui::Button("Copy current vehicle model", {-1, 0}))
                            std::snprintf(vehicle_model_, sizeof(vehicle_model_), "%016llX",
                                          static_cast<unsigned long long>(s.vehicle_model));
                        ImGui::EndDisabled();
                        if (s.spawned_model)
                            ImGui::Text("Last verified spawn: %016llX",
                                        static_cast<unsigned long long>(s.spawned_model));
                    }
                },
                [&] {
                    section("Vehicle catalog");
                    // Classes come from the reference catalog, not inferred from names.
                    const char* groups[vehicle_filter_count] = {"All classes", "Favourites", "Recent spawns"};
                    for (std::size_t i = 0; i < std::size(vehicle_class_names); ++i)
                        groups[i + 3] = vehicle_class_names[i];
                    ImGui::SetNextItemWidth(-1);
                    ImGui::Combo("##vehicle_class", &vehicle_group_filter_, groups, vehicle_filter_count);
                    ImGui::SetNextItemWidth(-1);
                    if (ImGui::InputTextWithHint("##model_search", "Search by name or model key",
                                                 vehicle_filter_.InputBuf,
                                                 IM_ARRAYSIZE(vehicle_filter_.InputBuf)))
                        vehicle_filter_.Build();
                    auto matches = [&](const VehicleModel& m, const char* k) {
                        const std::string searchable = std::string(m.name) + " " + k;
                        return vehicle_in_filter(m, vehicle_group_filter_, favourite_models_, recent_models_) &&
                               vehicle_filter_.PassFilter(searchable.c_str());
                    };
                    int count = 0;
                    for (const auto& m : vehicle_catalog) {
                        char k[24];
                        std::snprintf(k, sizeof(k), "%016llX", static_cast<unsigned long long>(m.key));
                        if (matches(m, k))
                            ++count;
                    }
                    ImGui::TextDisabled("%s | %d matching vehicles", groups[vehicle_group_filter_], count);
                    if (ImGui::BeginChild("vehicle_models", {0, std::clamp(ImGui::GetContentRegionAvail().y - 76.f, 130.f, 260.f)}, ImGuiChildFlags_Borders)) {
                        if (!count) note("No matching vehicles.");
                        int i = 0;
                        for (const auto& m : vehicle_catalog) {
                            ++i;
                            char k[24];
                            std::snprintf(k, sizeof(k), "%016llX", static_cast<unsigned long long>(m.key));
                            if (!matches(m, k))
                                continue;
                            ImGui::PushID(i);
                            const std::string label = std::string(m.name) +
                                (has_model(favourite_models_, m.key) ? "  [Favourite]" : "");
                            if (ImGui::Selectable(label.c_str(), spawn_key == m.key, ImGuiSelectableFlags_None,
                                                  {0, 24}))
                                std::snprintf(vehicle_model_, sizeof(vehicle_model_), "%s", k);
                            if (ImGui::IsItemHovered())
                                ImGui::SetTooltip("%s | %s", vehicle_class_name(m.category), k);
                            ImGui::PopID();
                        }
                    }
                    ImGui::EndChild();
                });
        } else if (vehicle_group_ == 1 && vehicle_tab_ == 0) {
            panels(
                "maintenance_panels",
                [&] {
                    section("Health & repair");
                    if (s.vehicle_valid)
                        ImGui::Text("Engine: %.2f | Body: %.2f (native units)", s.engine_health,
                                    s.body_health);
                    else
                        note("Enter a vehicle to modify it.");
                    ImGui::BeginDisabled(!s.vehicle_valid || !s.vehicle_controls);
                    pair_buttons(
                        "repair", "Repair vehicle", "Wash vehicle", [&] { submit({VehicleKind::Repair}); },
                        [&] { submit({VehicleKind::Wash}); });
                    toggle_row("auto_repair", "Auto repair", "Current vehicle only; once per second", s.auto_repair,
                               s.vehicle_valid && s.vehicle_controls,
                               [&](bool v) { submit({VehicleKind::AutoRepair, v}); });
                    pair_buttons(
                        "body", "Set on wheels", "Close doors", [&] { submit({VehicleKind::Ground}); },
                        [&] { submit({VehicleKind::CloseDoors}); });
                    ImGui::EndDisabled();
                },
                [&] {
                    section("Vehicle protection");
                    ImGui::BeginDisabled(!s.vehicle_valid || !s.vehicle_controls);
                    pair_buttons(
                        "protection", "Enable protection", "Disable protection",
                        [&] { submit({VehicleKind::Protection, true}); },
                        [&] { submit({VehicleKind::Protection, false}); });
                    toggle_row("auto_protect", "Auto protection", "Refresh current vehicle protection once per second", s.auto_protection,
                               s.vehicle_valid && s.vehicle_controls, [&](bool v) { submit({VehicleKind::AutoProtection,v}); });
                    ImGui::EndDisabled();
                    section("Ownership");
                    ImGui::BeginDisabled(!s.vehicle_valid || !s.vehicle_ownership_available);
                    if (ImGui::Button("Take ownership", {-1, 0}))
                        submit({VehicleKind::MarkOwned});
                    ImGui::EndDisabled();
                    note("Marks this vehicle as owned and not stolen. Sale eligibility is not verified.");
                });
        } else if (vehicle_group_ == 1 && vehicle_tab_ == 1) {
            const bool ready = s.vehicle_valid && s.vehicle_controls;
            panels(
                "utility_panels",
                [&] {
                    section("Engine & lighting");
                    ImGui::BeginDisabled(!ready);
                    pair_buttons(
                        "engine", "Engine on", "Engine off", [&] { submit({VehicleKind::Engine, true}); },
                        [&] { submit({VehicleKind::Engine, false}); });
                    ImGui::SetNextItemWidth(-1);
                    ImGui::Combo("##lights", &vehicle_lights_, "Normal\0Off\0On\0Mode 3\0");
                    if (ImGui::Button("Apply lights", {-1, 0}))
                        submit({VehicleKind::Lights, false, static_cast<float>(vehicle_lights_)});
                    ImGui::EndDisabled();
                    ImGui::BeginDisabled(!ready || !s.vehicle_engine_restore_available);
                    if (ImGui::Button("Restore engine health", {-1, 0}))
                        submit({VehicleKind::RestoreEngine});
                    ImGui::EndDisabled();
                },
                [&] {
                    section("Door locks");
                    ImGui::BeginDisabled(!ready || !s.vehicle_lock_available);
                    pair_buttons("locks", "Lock vehicle", "Unlock vehicle",
                        [&] { submit({VehicleKind::DoorLock, true}); },
                        [&] { submit({VehicleKind::DoorLock, false}); });
                    ImGui::EndDisabled();
                    section("Doors");
                    ImGui::BeginDisabled(!ready || !s.vehicle_doors_available);
                    ImGui::SetNextItemWidth(-1);
                    ImGui::Combo("##door", &vehicle_door_,
                                 "Front left (0)\0Front right (1)\0Rear left (2)\0Rear right (3)\0Hood "
                                 "(4)\0Trunk (5)\0");
                    pair_buttons(
                        "door", "Open selected door", "Close selected door",
                        [&] { submit({VehicleKind::Door, true, static_cast<float>(vehicle_door_)}); },
                        [&] { submit({VehicleKind::Door, false, static_cast<float>(vehicle_door_)}); });
                    ImGui::EndDisabled();
                    ImGui::BeginDisabled(!ready);
                    section("Appearance");
                    stepper("dirt", "Dirt level", dirt_, 0, 1, .1f, "%.2f");
                    if (ImGui::Button("Apply dirt level", {-1, 0}))
                        submit({VehicleKind::Dirt, false, dirt_});
                    ImGui::EndDisabled();
                    note("Door indices and dirt range are reference-derived; not all vehicles support every "
                         "door.");
                });
        } else if (vehicle_group_ == 2) {
            panels(
                "performance_panels",
                [&] {
                    section("Engine & speed");
                    if (!s.vehicle_valid)
                        note("Enter a vehicle to modify it.");
                    ImGui::BeginDisabled(!s.vehicle_valid || !s.vehicle_controls);
                    if (ImGui::Button("Max performance", {-1, 0})) {
                        if (game_->request_vehicle_action({VehicleKind::MaxPerformance})) {
                            vehicle_power_ = 5.f;
                            vehicle_top_ = 40.f;
                            vehicle_request_status_ = "Request queued";
                        } else vehicle_request_status_ = "Request rejected";
                    }
                    note("Repair, 5x power, +40% top speed and protection.");
                    if (s.vehicle_valid) {
                        ImGui::Text("Speed: %.1f km/h / %.1f mph", s.vehicle_speed * 3.6f, s.vehicle_speed * 2.236936f);
                    }
                    stepper("speed", "Forward speed (m/s)", vehicle_speed_, 0, 80, 5, "%.1f");
                    pair_buttons(
                        "speed", "Apply speed", "Instant stop",
                        [&] { submit({VehicleKind::Speed, false, vehicle_speed_}); },
                        [&] { submit({VehicleKind::Speed, false, 0}); });
                    stepper("power", "Engine power multiplier", vehicle_power_, 1, 5, .25f, "%.1fx");
                    pair_buttons(
                        "power", "Apply power", "Reset power",
                        [&] { submit({VehicleKind::Power, false, vehicle_power_}); },
                        [&] {
                            vehicle_power_ = 1;
                            submit({VehicleKind::Power, false, 1});
                        });
                    stepper("top", "Top speed increase (%)", vehicle_top_, 0, 100, 5, "%.0f");
                    pair_buttons(
                        "top", "Apply top speed", "Reset top speed",
                        [&] { submit({VehicleKind::TopSpeed, false, vehicle_top_}); },
                        [&] {
                            vehicle_top_ = 0;
                            submit({VehicleKind::TopSpeed, false, 0});
                        });
                    ImGui::EndDisabled();
                },
                [&] {
                    section("Physics & control");
                    ImGui::BeginDisabled(!s.vehicle_valid || !s.vehicle_controls);
                    pair_buttons(
                        "gravity", "Gravity on", "Gravity off", [&] { submit({VehicleKind::Gravity, true}); },
                        [&] { submit({VehicleKind::Gravity, false}); });
                    pair_buttons(
                        "brake", "Handbrake on", "Handbrake off",
                        [&] { submit({VehicleKind::Handbrake, true}); },
                        [&] { submit({VehicleKind::Handbrake, false}); });
                    ImGui::EndDisabled();
                    note("One-shot controls; restore changes before leaving the vehicle.");
                });
        }
    }
    section("Action status");
    ImGui::TextWrapped("%s%s%s", vehicle_request_status_, *vehicle_request_status_ ? " | " : "",
                       s.vehicle_status);
    ImGui::TextDisabled("Completed: %llu | Failed: %llu",
                        static_cast<unsigned long long>(s.vehicle_completed),
                        static_cast<unsigned long long>(s.vehicle_failed));
    if (!s.vehicle_controls)
        note("Vehicle controls become available after native validation.");
}

void Dashboard::draw_world(const GameSnapshot& s, ImU32 accent) {
    status_line(s.status, s.player_valid);
    const auto available = [&](ActionKind kind) {
        return s.writes_enabled && native::extra_available(s.player_extra_mask, kind);
    };
    const auto submit = [&](PlayerAction action) {
        player_request_status_ = game_->request_player_action(action) ? "Request queued" : "Request rejected";
        if (std::string_view(player_request_status_) == "Request rejected")
            notices().push("World request refused", NoticeTone::Warning);
    };
    char clock[24] = "--:--", speed[24]{};
    if (s.clock_valid) std::snprintf(clock, sizeof(clock), "%02d:%02d", s.clock_hour, s.clock_minute);
    std::snprintf(speed, sizeof(speed), "%.2fx", world_speed_);
    metric_pair("GAME CLOCK", clock, "SELECTED SPEED", speed, accent);
    panels("world_panels", [&] {
        section("Time of day");
        ImGui::BeginDisabled(!available(ActionKind::SetClock));
        ImGui::SetNextItemWidth(-1);
        ImGui::SliderInt("##hour", &world_hour_, 0, 23, "Hour: %02d");
        ImGui::SetNextItemWidth(-1);
        ImGui::SliderInt("##minute", &world_minute_, 0, 59, "Minute: %02d");
        if (ImGui::Button("Apply time", {-1, 0}))
            submit({ActionKind::SetClock, false, float(world_hour_), float(world_minute_)});
        const auto preset = [&](int hour) {
            world_hour_ = hour; world_minute_ = 0;
            submit({ActionKind::SetClock, false, float(hour), 0.f});
        };
        pair_buttons("time_presets1", "Morning", "Noon", [&] { preset(7); }, [&] { preset(12); });
        pair_buttons("time_presets2", "Sunset", "Midnight", [&] { preset(19); }, [&] { preset(0); });
        ImGui::EndDisabled();
        ImGui::BeginDisabled(!available(ActionKind::PauseClock));
        pair_buttons("clock_pause", "Freeze clock", "Resume clock", [&] { submit({ActionKind::PauseClock, true}); },
                     [&] { submit({ActionKind::PauseClock, false}); });
        ImGui::EndDisabled();
        section("Game speed");
        ImGui::BeginDisabled(!available(ActionKind::TimeScale));
        stepper("game_speed", "Time scale", world_speed_, .1f, 1.f, .05f, "%.2fx");
        pair_buttons("game_speed_apply", "Apply speed", "Normal speed", [&] { submit({ActionKind::TimeScale, false, world_speed_}); },
                     [&] { world_speed_ = 1.f; submit({ActionKind::TimeScale, false, 1.f}); });
        ImGui::EndDisabled();
        toggle_row("hold_speed", "Maintain speed", "Reapply selected scale once per second; off resets to 1x", s.hold_speed,
                   available(ActionKind::HoldSpeed), [&](bool v) { submit({ActionKind::HoldSpeed,v,world_speed_}); });
        note("Apply speed is one-shot; maintaining speed may interfere with missions.");
    }, [&] {
        section("Weather");
        ImGui::BeginDisabled(!available(ActionKind::SetWeather));
        ImGui::SetNextItemWidth(-1);
        ImGui::Combo("##weather", &world_weather_, native::weather_labels, static_cast<int>(std::size(native::weather_labels)));
        if (ImGui::Button("Apply weather", {-1, 0}))
            submit({ActionKind::SetWeather, false, float(world_weather_)});
        ImGui::EndDisabled();
        ImGui::BeginDisabled(!available(ActionKind::ResetWeather));
        if (ImGui::Button("Return weather to game", {-1, 0})) submit({ActionKind::ResetWeather});
        ImGui::EndDisabled();
        toggle_row("hold_weather", "Maintain weather", "Reapply selected preset once per second; off returns control", s.hold_weather,
                   available(ActionKind::HoldWeather), [&](bool v) { submit({ActionKind::HoldWeather,v,float(world_weather_)}); });
        section("Rain intensity");
        ImGui::BeginDisabled(!available(ActionKind::SetRain));
        stepper("rain", "Rain intensity", world_rain_, 0.f, 1.f, .25f, "%.2f");
        pair_buttons("rain_apply", "Apply rain", "Rain off", [&] { submit({ActionKind::SetRain, false, world_rain_}); },
                     [&] { world_rain_ = 0.f; submit({ActionKind::SetRain, false, 0.f}); });
        ImGui::EndDisabled();
        note("Offline sandbox. Resume clock, reset speed and hand weather back before missions.");
    });
    section("Action status");
    ImGui::TextWrapped("%s%s%s", player_request_status_, *player_request_status_ ? " | " : "", s.action_status);
    if (!s.writes_enabled) note("Waiting for validated game script callback.");
}

void Dashboard::draw_diagnostics() {
    const auto s = game_->snapshot();
    status_line(s.status, s.player_valid);
    panels(
        "diagnostic_panels",
        [&] {
            section("Native player snapshot");
            if (s.player_valid) {
                ImGui::Text("Ped: %016llX:%016llX", static_cast<unsigned long long>(s.ped_high),
                            static_cast<unsigned long long>(s.ped_low));
                ImGui::Text("Model: %08X", s.model);
                ImGui::Text("Heading: %.2f", s.heading);
                ImGui::Text("Position: %.2f, %.2f, %.2f", s.x, s.y, s.z);
                ImGui::Text("Sample age: %llu ms", static_cast<unsigned long long>(s.sample_age_ms));
                ImGui::Text("In vehicle: %s", s.in_vehicle ? "Yes" : "No");
            } else
                note("No validated sample. Enter offline gameplay and check the log.");
            if (s.extras_valid)
                ImGui::Text("Visibility: %s", s.visible ? "Visible" : "Hidden");
        },
        [&] {
            section("Native bridge");
            ImGui::Text("Handlers: %llu", static_cast<unsigned long long>(s.native_count));
            ImGui::Text("Ambiguous: %llu", static_cast<unsigned long long>(s.ambiguous_count));
            if (s.player_valid) {
                ImGui::Text("Game frame: %d", s.frame);
                ImGui::Text("Script thread: %d", s.script_thread);
                ImGui::Text("Game timer: %d ms", s.timer_ms);
            }
            section("Action status");
            ImGui::TextWrapped("%s", s.action_status);
            ImGui::TextWrapped("%s", s.vehicle_status);
        });
}

void Dashboard::draw_stats() {
    const auto snapshot = game_->stats_snapshot();
    status_line(snapshot.status, snapshot.available);
    note("Solo story mode only. Back up your save before editing.");

    auto clear_selection = [&] {
        selected_stat_ = {};
        stat_confirm_ = false;
    };
    auto send = [&](const StatRequest& request) {
        const bool queued = game_->request_stat(request);
        stat_request_status_ = queued ? "Request queued" : "Request refused; check native status";
        if (!queued)
            notices().push("Stat request refused", NoticeTone::Warning);
    };
    std::uint32_t base = 0;
    bool good = native::stat_hash(stat_base_, base) && base != 0;
    constexpr const char* categories[] = {"All categories", "Fitness", "Relationship", "Criminal", "Other"};
    constexpr const char* category_keys[] = {"", "fitness", "relationship", "criminal", "other"};
    ImGui::BeginDisabled(snapshot.busy);
    panels("stat_workspace", [&] {
        section("Stat library");
        ImGui::SetNextItemWidth(-1);
        ImGui::Combo("##statcategory", &stat_category_, categories, 5);
        ImGui::SetNextItemWidth(-1);
        if (ImGui::InputTextWithHint("##statsearch", "Search name or hash...", stat_filter_.InputBuf,
                                     sizeof(stat_filter_.InputBuf)))
            stat_filter_.Build();
        // ImGuiTextFilter retains its comma-separated include/exclude syntax.
        unsigned matches = 0;
        const char* selected_name = nullptr;
        for (const auto& item : stat_catalog) {
            if (good && item.hash == base)
                selected_name = item.name;
        }
        const float list_height = std::clamp(ImGui::GetContentRegionAvail().y * .47f, 105.f, 250.f);
        if (ImGui::BeginListBox("##statcatalog", {-1, list_height})) {
            for (const auto& item : stat_catalog) {
                if (stat_category_ && std::string_view(item.category) != category_keys[stat_category_])
                    continue;
                char label[180]{};
                std::snprintf(label, sizeof(label), "%s  [%s]  %08X", item.name, item.category, item.hash);
                if (!stat_filter_.PassFilter(label))
                    continue;
                ++matches;
                ImGui::PushID(static_cast<int>(item.hash));
                if (ImGui::Selectable(item.name, good && base == item.hash)) {
                    std::snprintf(stat_base_, sizeof(stat_base_), "%08X", item.hash);
                    base = item.hash;
                    good = true;
                    selected_name = item.name;
                    clear_selection();
                }
                if (ImGui::IsItemHovered())
                    ImGui::SetTooltip("%s | %08X", item.category, item.hash);
                ImGui::PopID();
            }
            if (!matches)
                note("No matching stats");
            ImGui::EndListBox();
        }
        ImGui::TextDisabled("%u matching names", matches);
        section("Selected stat");
        ImGui::TextWrapped("%s", selected_name ? selected_name : (good ? "Custom stat" : "No stat selected"));
        ImGui::TextDisabled("Base hash (hexadecimal)");
        ImGui::SetNextItemWidth(-1);
        if (ImGui::InputTextWithHint("##statbase", "Enter base hash", stat_base_, sizeof(stat_base_))) {
            good = native::stat_hash(stat_base_, base) && base != 0;
            clear_selection();
        }
        ImGui::BeginDisabled(!snapshot.available || !good);
        if (ImGui::Button("Find live scopes", {-1, 0})) {
            clear_selection();
            send({StatOperation::Find, {base, 0, 0}});
        }
        ImGui::EndDisabled();
    }, [&] {
        section("Live scope");
        const bool scopes_ready = good && snapshot.base == base;
        if (scopes_ready) {
            ImGui::Text("Matching IDs: %u%s", snapshot.count, snapshot.partial ? " (partial scan)" : "");
            if (snapshot.count && ImGui::BeginListBox("##scopes", {-1, 100})) {
                for (unsigned i = 0; i < snapshot.count && i < snapshot.matches.size(); ++i) {
                    const auto id = snapshot.matches[i];
                    int slot = -1;
                    for (int j = 0; j < 5; ++j)
                        if (id.prefix && id.prefix == snapshot.prefixes[j]) {
                            slot = j;
                            break;
                        }
                    char label[100]{};
                    if (slot >= 0)
                        std::snprintf(label, sizeof(label), "P%d | %08X / %08X", slot, id.perm, id.prefix);
                    else
                        std::snprintf(label, sizeof(label), "%s | %08X / %08X",
                                      id.prefix ? "Other" : "Unprefixed", id.perm, id.prefix);
                    ImGui::PushID(static_cast<int>(i));
                    if (ImGui::Selectable(label, selected_stat_ == id)) {
                        selected_stat_ = id;
                        stat_confirm_ = false;
                    }
                    if (ImGui::IsItemHovered())
                        ImGui::SetTooltip("Permission: %08X\nPrefix: %08X", id.perm, id.prefix);
                    ImGui::PopID();
                }
                ImGui::EndListBox();
            }
            if (!snapshot.count)
                note("No matching live scope in the returned results.");
        } else {
            note("Select a stat and find its live scopes first.");
        }
        const bool chosen = scopes_ready && selected_stat_.base == base &&
                            native::stat_member(snapshot, selected_stat_);
        section("Value editor");
        constexpr const char* types[] = {"Integer", "Float", "Boolean"};
        int type = static_cast<int>(stat_type_);
        ImGui::TextDisabled("Value type (must be verified)");
        ImGui::SetNextItemWidth(-1);
        if (ImGui::Combo("##stattype", &type, types, 3)) {
            stat_type_ = static_cast<StatType>(type);
            stat_confirm_ = false;
        }
        ImGui::BeginDisabled(!snapshot.available || !chosen);
        if (ImGui::Button("Read current value", {-1, 0})) {
            stat_confirm_ = false;
            send({StatOperation::Read, selected_stat_, stat_type_});
        }
        ImGui::EndDisabled();
        const bool valid = chosen && snapshot.valid && snapshot.id == selected_stat_ && snapshot.type == stat_type_;
        if (!valid) {
            note("Read the selected scope and type before editing.");
            return;
        }
        if (stat_loaded_token_ != snapshot.token) {
            stat_loaded_token_ = snapshot.token;
            stat_edit_ = snapshot.value;
            stat_confirm_ = false;
        }
        char current[64]{};
        if (stat_type_ == StatType::Integer)
            std::snprintf(current, sizeof(current), "%d", snapshot.value.integer);
        else if (stat_type_ == StatType::Float)
            std::snprintf(current, sizeof(current), "%.6g", snapshot.value.decimal);
        else
            std::snprintf(current, sizeof(current), "%s", snapshot.value.boolean ? "True" : "False");
        ImGui::TextDisabled("Current value");
        ImGui::TextUnformatted(current);
        ImGui::TextDisabled("New value");
        ImGui::SetNextItemWidth(-1);
        bool edited = false;
        if (stat_type_ == StatType::Integer)
            edited = ImGui::InputScalar("##statint", ImGuiDataType_S32, &stat_edit_.integer);
        else if (stat_type_ == StatType::Float)
            edited = ImGui::InputFloat("##statfloat", &stat_edit_.decimal);
        else
            edited = ImGui::Checkbox("Enabled##statbool", &stat_edit_.boolean);
        if (edited)
            stat_confirm_ = false;
        if (ImGui::Button("Reset edit", {-1, 0})) {
            stat_edit_ = snapshot.value;
            stat_confirm_ = false;
        }
        ImGui::Checkbox("Scope and type verified (solo only)", &stat_confirm_);
        ImGui::BeginDisabled(!snapshot.available || !stat_confirm_ ||
                             !native::stat_value_valid(stat_type_, stat_edit_));
        if (ImGui::Button("Apply & verify", {-1, 0})) {
            send({StatOperation::Write, selected_stat_, stat_type_, stat_edit_, snapshot.token});
            stat_confirm_ = false;
        }
        ImGui::EndDisabled();
    });
    ImGui::EndDisabled();
    if (*stat_request_status_)
        note(stat_request_status_);
}

void Dashboard::draw_scripts() {
    if (!scripts_) {
        note("Lua disabled in menu-only diagnostic mode.");
        return;
    }
    constexpr const char* tabs[] = {"Library", "Console"};
    const auto entries = scripts_->entries();
    char total[24]{}, running[24]{};
    std::snprintf(total, sizeof(total), "%zu", entries.size());
    std::snprintf(running, sizeof(running), "%zu", scripts_->running_count());
    metric_pair("SCRIPTS FOUND", total, "RUNNING", running, ImGui::GetColorU32(ImGuiCol_CheckMark));
    tab_row("lua_tabs", tabs, 2, lua_tab_);
    if (lua_tab_ == 1) {
        section("Runtime console");
        const auto& logs = scripts_->logs();
        ImGui::TextDisabled("%zu log entries", logs.size());
        pair_buttons("console_actions", "Copy log", "Clear log", [&] {
            std::string output;
            for (const auto& entry : logs) {
                output += entry;
                output += '\n';
            }
            ImGui::SetClipboardText(output.c_str());
        }, [&] { scripts_->clear_logs(); });
        ImGui::Checkbox("Follow latest output", &lua_follow_log_);
        const float height = std::max(100.f, ImGui::GetContentRegionAvail().y - 8.f);
        if (ImGui::BeginChild("lua_console", {0, height}, ImGuiChildFlags_Borders)) {
            if (logs.empty())
                note("No runtime output yet.");
            for (const auto& entry : logs)
                ImGui::TextWrapped("%s", entry.c_str());
            if (lua_follow_log_ && (logs.size() != lua_log_count_ ||
                                    (!logs.empty() && logs.back() != lua_last_log_)))
                ImGui::SetScrollHereY(1.f);
        }
        ImGui::EndChild();
        lua_log_count_ = logs.size();
        lua_last_log_ = logs.empty() ? std::string{} : logs.back();
        return;
    }
    note("Local Lua 5.4 scripts. Only loaded or explicitly opted-in startup scripts execute.");
    panels("lua_workspace", [&] {
        section("Script library");
        ImGui::SetNextItemWidth(-1);
        if (ImGui::InputTextWithHint("##luasearch", "Search scripts by filename", lua_filter_.InputBuf,
                                     sizeof(lua_filter_.InputBuf)))
            lua_filter_.Build();
        ImGui::Checkbox("Running only", &lua_running_only_);
        const float height = std::clamp(ImGui::GetContentRegionAvail().y * .65f, 120.f, 310.f);
        if (ImGui::BeginListBox("##luafiles", {-1, height})) {
            unsigned shown = 0;
            for (const auto& entry : entries) {
                const auto filename = name(entry.file);
                if ((lua_running_only_ && !entry.running) || !lua_filter_.PassFilter(filename.c_str()))
                    continue;
                ++shown;
                ImGui::PushID(filename.c_str());
                const auto label = filename + (entry.running ? "  [Running]" : "  [Available]") + "###script";
                if (entry.running) ImGui::PushStyleColor(ImGuiCol_Text, ImGui::ColorConvertU32ToFloat4(Green));
                if (ImGui::Selectable(label.c_str(), selected_ == entry.file))
                    selected_ = entry.file;
                if (entry.running) ImGui::PopStyleColor();
                if (ImGui::IsItemHovered())
                    ImGui::SetTooltip("%s | %s", filename.c_str(), entry.status.c_str());
                ImGui::PopID();
            }
            if (!shown)
                note(entries.empty() ? "No .lua files in scripts/." : "No matching scripts.");
            ImGui::EndListBox();
        }
    }, [&] {
        section("Selected script");
        const auto entry = std::find_if(entries.begin(), entries.end(), [&](const auto& item) {
            return item.file == selected_;
        });
        if (entry == entries.end()) {
            if (selected_.empty()) {
                note("Select a script from the library to manage it.");
            } else {
                ImGui::TextWrapped("%s", name(selected_).c_str());
                note("The file is no longer in the library. Stop it if it is still running.");
                if (ImGui::Button("Unload selected script", {-1, 0})) {
                    scripts_->unload(selected_);
                    selected_.clear();
                }
            }
            return;
        }
        ImGui::TextWrapped("%s", name(selected_).c_str());
        bool running_now = entry->running;
        ImGui::TextColored(ImGui::ColorConvertU32ToFloat4(running_now ? Green : Muted), "%s",
                           running_now ? "RUNNING" : "AVAILABLE / NOT RUNNING");
        if (running_now) ImGui::TextDisabled("%zu tasks | %.1f KiB Lua memory", entry->tasks, entry->memory_bytes / 1024.0);
        const auto file = name(selected_);
        auto it = std::find(prefs_.autoload.begin(), prefs_.autoload.end(), file);
        bool startup = it != prefs_.autoload.end();
        ImGui::BeginDisabled(!startup && (prefs_.autoload.size() >= 8 || !valid_script_filename(file)));
        if (ImGui::Checkbox("Load on next startup", &startup)) {
            if (startup) prefs_.autoload.push_back(file);
            else prefs_.autoload.erase(it);
            store_preferences();
        }
        ImGui::EndDisabled();
        ImGui::BeginDisabled(running_now);
        if (ImGui::Button("Load script", {-1, 0}))
            running_now = scripts_->load(selected_);
        ImGui::EndDisabled();
        ImGui::BeginDisabled(!running_now);
        pair_buttons("script_actions", "Unload", "Reload", [&] {
            scripts_->unload(selected_);
            running_now = false;
        }, [&] {
            if (running_now) {
                scripts_->unload(selected_);
                running_now = scripts_->load(selected_);
            }
        });
        ImGui::EndDisabled();
        section("Script controls");
        if (!running_now) {
            note("Load the script to display its controls. Runtime errors appear in Console.");
            return;
        }
        Port port(graphics_, assets_);
        ImGui::PushID("script_controls");
        const auto selected_id = selected_.u8string();
        ImGui::PushID(reinterpret_cast<const char*>(selected_id.c_str()));
        scripts_->draw(selected_, port);
        ImGui::PopID();
        ImGui::PopID();
    });
}

void Dashboard::draw_settings() {
    section("Appearance");
    if (ImGui::Checkbox("Purple accent", &purple_)) store_preferences();
    if (ImGui::Checkbox("Custom accent", &prefs_.custom_accent)) store_preferences();
    if (prefs_.custom_accent) {
        if (ImGui::ColorEdit3("Accent colour",prefs_.accent.data(),ImGuiColorEditFlags_NoInputs)) store_preferences();
    }
    ImGui::SliderFloat("Glow intensity", &prefs_.glow, 0.f, 2.f, "%.2fx");
    if (ImGui::IsItemDeactivatedAfterEdit()) store_preferences();
    section("HUD");
    if (ImGui::Checkbox("Speedometer", &prefs_.speedometer)) store_preferences();
    section("Notifications");
    if (ImGui::Checkbox("Show notifications", &notices_enabled_)) store_preferences();
    if (ImGui::Checkbox("Animate notifications", &notice_animations_)) store_preferences();
    if (ImGui::Checkbox("Show when menu is closed", &prefs_.closed_notices)) store_preferences();
    ImGui::BeginDisabled(!notices_enabled_);
    if (ImGui::Button("Preview info")) notices().push("Aurora notification preview", NoticeTone::Info, true);
    ImGui::SameLine();
    if (ImGui::Button("Success")) notices().push("Operation completed", NoticeTone::Success, true);
    ImGui::SameLine();
    if (ImGui::Button("Warning")) notices().push("Check the current game state", NoticeTone::Warning, true);
    ImGui::SameLine();
    if (ImGui::Button("Error")) notices().push("Example error notification", NoticeTone::Error, true);
    ImGui::EndDisabled();
    if (ImGui::Button("Clear notifications")) notices().clear();
    section("Local assets");
    ImGui::TextDisabled("Replace assets/sidebar.png to customise navigation icons.");
    if (!asset_error_.empty())
        ImGui::TextWrapped("Asset: %s", asset_error_.c_str());
    if (atlas_)
        ImGui::Image(atlas_, {320, 256});
}

void Dashboard::draw_unavailable() {
    ImGui::TextDisabled("This workspace is intentionally empty.");
    ImGui::Spacing();
    ImGui::TextUnformatted("No inherited menu entries. No game backend connected.");
}

} // namespace aurora
// namespace aurora

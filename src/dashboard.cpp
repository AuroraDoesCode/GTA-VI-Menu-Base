#if defined(AURORA_INDEPENDENT_DLL)
#define AURORA_GAME_VERSION "0.4.14"
#else
#define AURORA_GAME_VERSION "0.3.1"
#endif
#include "dashboard.hpp"
#include "composition_layout.hpp"
#include "vehicle_catalog.hpp"
#include "stat_catalog.hpp"
#include "natives/stat_actions.hpp"
#include "natives/vehicle_actions.hpp"
#include "natives/player_actions.hpp"
#include <algorithm>
#include <iterator>
#include <cstdio>
#include <exception>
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
    d->AddLine(a, b, c);
}
void text(ImDrawList* d, float x, float y, ImU32 c, const char* t, float size = 18) {
    d->AddText(ImGui::GetFont(), size, ImVec2(x, y), c, t);
}
// Layer translucent copies behind crisp artwork, rather than blurring the text.
ImU32 glow_color(ImU32 color, unsigned alpha) {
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
    d->AddRectFilled(p, {p.x + size.x, p.y + size.y}, Card, 8);
    d->AddRect(p, {p.x + size.x, p.y + size.y}, Edge, 8);
    d->AddRectFilled({p.x + 12, p.y + 10}, {p.x + 15, p.y + size.y - 10}, accent, 2);
    d->PushClipRect({p.x + 12, p.y}, {p.x + size.x - 12, p.y + size.y}, true);
    text(d, p.x + 18, p.y + 16, Muted, title, 16);
    text(d, p.x + 18, p.y + 47, White, value, 24);
    text(d, p.x + 18, p.y + 81, Muted, note, 16);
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
    if (ImGui::BeginTable(id, 2, ImGuiTableFlags_SizingStretchSame | ImGuiTableFlags_BordersInnerV)) {
        ImGui::TableNextColumn();
        left();
        ImGui::TableNextColumn();
        right();
        ImGui::EndTable();
    }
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
int catalog_group(const char* name) {
    char ch = name[0];
    if (ch >= 'a' && ch <= 'z')
        ch = static_cast<char>(ch - 'a' + 'A');
    if (ch < 'A' || ch > 'Z')
        return 5;
    return 1 + std::min(3, (ch - 'A') / 7);
}
class Port final : public UiPort {
    Dx12& graphics_;
    const std::filesystem::path& assets_;
    int id_ = 0;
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
    void text(const char* s) override {
        ImGui::TextUnformatted(s);
    }
    bool button(const char* s) override {
        Id id(id_++);
        return ImGui::Button(s);
    }
    bool checkbox(const char* s, bool v) override {
        Id id(id_++);
        ImGui::Checkbox(s, &v);
        return v;
    }
    float slider(const char* s, float v, float lo, float hi) override {
        Id id(id_++);
        ImGui::SliderFloat(s, &v, lo, hi, "%.2f");
        return v;
    }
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
} // namespace
Dashboard::Dashboard(Dx12& graphics, Scripts* scripts, std::filesystem::path assets, bool in_game,
                     GamePort* game)
    : graphics_(graphics), assets_(std::move(assets)), scripts_(scripts), game_(game), in_game_(in_game) {
    visible_ = !in_game_;
    try {
        atlas_ = graphics_.image(assets_, L"sidebar.png");
    } catch (const std::exception& e) {
        asset_error_ = e.what();
    }
}
void Dashboard::draw() {
    if (scripts_)
        scripts_->tick();
    poll_notifications();
    if (ImGui::IsKeyPressed(ImGuiKey_F7, false))
        visible_ = !visible_;
    if (!visible_ && in_game_)
        return;
    if (!visible_) {
        ImGui::SetNextWindowPos({24, 24}, ImGuiCond_Always);
        ImGui::SetNextWindowSize({300, 90}, ImGuiCond_Always);
        ImGui::Begin("Aurora hidden", nullptr,
                     ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoSavedSettings);
        ImGui::TextUnformatted("AuroraVI is running");
        if (ImGui::Button("Open Aurora [F7]"))
            visible_ = true;
        ImGui::End();
        return;
    }
    const ImU32 accent = purple_ ? IM_COL32(198, 53, 224, 255) : IM_COL32(44, 202, 215, 255);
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
    ImGui::Begin("AuroraVI###native", nullptr,
                 ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings |
                     Fixed);
    auto p = ImGui::GetWindowPos();
    auto d = ImGui::GetWindowDrawList();
    // R107-inspired shell: full-width masthead, compact icon rail, breadcrumb and footer.
    d->AddRectFilledMultiColor({p.x + 2, p.y + 59}, {p.x + w - 2, p.y + h - 2}, Bg, Bg,
                               IM_COL32(39, 17, 60, 255), IM_COL32(39, 17, 60, 255));
    d->AddRect({p.x + 1, p.y + 1}, {p.x + w - 1, p.y + h - 1}, accent, 12, 0, 1.4f);
    // Shared shell edges keep the breadcrumb, masthead and footer aligned.
    const float cx = side + 16.f, right = w - 16.f;
    const float cw = std::max(1.f, right - cx);
    const float header_y = 57.f, footer_y = h - 40.f;
    const ImU32 pink = IM_COL32(245, 169, 184, 255), blue = IM_COL32(91, 206, 250, 255);
    auto* font = ImGui::GetFont();
    const float brand_size = 33;
    const float aurora_w = font->CalcTextSizeA(brand_size, 1000, 0, "Aurora").x;
    const float vi_w = font->CalcTextSizeA(brand_size, 1000, 0, "VI").x;
    const float bx = p.x + (w - aurora_w - vi_w) * .5f;
    glowing_text(d, bx, p.y + 11, pink, "Aurora", brand_size);
    glowing_text(d, bx + aurora_w, p.y + 11, blue, "VI", brand_size);
    for (int i = 0; i < 3; ++i)
        glowing_slash(d, {p.x + 20 + i * 10.f, p.y + 35}, {p.x + 33 + i * 10.f, p.y + 15},
                      i == 0 ? pink : i == 1 ? White : blue);
    line(d, {p.x + cx, p.y + header_y}, {p.x + right, p.y + header_y}, Edge);
    d->AddRectFilled({p.x + 8, p.y + 62}, {p.x + side - 7, p.y + h - 14}, Side, 8);
    line(d, {p.x + side, p.y + header_y}, {p.x + side, p.y + h - 14});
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
    std::string crumb = std::string("AuroraVI / ") + Pages[page_];
    text(d, p.x + cx + 14, p.y + 76, White, crumb.c_str(), 22);
    const char* renderer =
        graphics_.composition() ? "IMGUI RENDER" : (in_game_ ? "NATIVE RENDER" : "FOUNDATION");
    const float rw = font->CalcTextSizeA(14, 1000, 0, renderer).x;
    text(d, p.x + w - 30 - rw, p.y + 80, accent, renderer, 14);
    ImGui::SetCursorPos({cx, 114});
    ImGui::PushID(page_);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, {8, 8});
    ImGui::BeginChild("content", {cw, std::max(40.0f, h - 160)}, ImGuiChildFlags_AlwaysUseWindowPadding,
                      ImGuiWindowFlags_NoBackground);
    ImGui::PopStyleVar();
    // Each page consumes a snapshot; only explicit UI actions submit requests.
    switch (page_) {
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
    ImGui::End();
    if (notices_enabled_ && visible_) draw_notifications(p, w, h);
}

void Dashboard::poll_notifications() {
    auto& queue = notices();
    queue.expire();
    if (!game_) return;
    const auto s = game_->snapshot();
    const auto stats = game_->stats_snapshot();
    if (s.player_valid && !native_ready_notified_) {
        queue.push("Native bridge ready", NoticeTone::Success);
        native_ready_notified_ = true;
    }
    if (counters_initialized_) {
        if (s.action_completed > player_done_) {
            const std::string_view result = s.action_status;
            if (result == "wanted cap zero verified")
                queue.push("Never Wanted: zero cap verified", NoticeTone::Success);
            else if (result == "previous wanted cap restored or released")
                queue.push("Never Wanted disabled; cap restored or released", NoticeTone::Info);
            else
                queue.push("Player action returned; check readback");
        }
        if (s.action_failed > player_failed_) queue.push("Player action rejected or faulted", NoticeTone::Error);
        if (s.vehicle_completed > vehicle_done_) {
            const std::string_view result = s.vehicle_status;
            if (result.starts_with("vehicle spawned;")) {
                const auto tone = result.find("not confirmed") != std::string_view::npos ||
                                  result.find("failed") != std::string_view::npos
                    ? NoticeTone::Warning : NoticeTone::Success;
                queue.push(result, tone);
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
    if (items.empty() || width < 280.f || height < 240.f) return;
    auto* dl = ImGui::GetForegroundDrawList();
    const float card_width = std::min(420.f, width - 112.f);
    const float card_height = 84.f, gap = 9.f;
    const auto fit = static_cast<std::size_t>(std::max(1.f, (height - 155.f) / (card_height + gap)));
    const auto count = std::min(items.size(), fit);
    const float x = origin.x + width - card_width - 20.f;
    const float y = origin.y + height - 48.f - count * (card_height + gap);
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
    float ch = 112;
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
        ImGui::TextWrapped("Native bridge: %s", s.status);
        ImGui::Text("Unique candidates: %llu   Ambiguous: %llu",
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
            const char* tabs[] = {"Status", "Basic", "Utilities", "Preferences"};
            tab_row("player_tab", tabs, 4, player_tab_);
        } else {
            int arsenal = 0;
            const char* tabs[] = {"Arsenal"};
            tab_row("player_weapon_tab", tabs, 1, arsenal);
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
                    ImGui::BeginDisabled(!ready);
                    if (ImGui::Button("Restore health", {-1, 0}))
                        submit({ActionKind::Heal});
                    if (ImGui::Button("Clear wanted level", {-1, 0}))
                        submit({ActionKind::ClearWanted});
                    ImGui::EndDisabled();
                    if (s.wanted_cap_available)
                        ImGui::TextDisabled("Maximum wanted level: %d", s.wanted_cap);
                    else
                        note("Wanted cap unavailable.");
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
                    if (ImGui::Button("Give selected set", {-1, 0}))
                        submit({ActionKind::GiveWeaponSet, false, static_cast<float>(weapon_set_)});
                    if (ImGui::Button("Give all weapon sets", {-1, 0}))
                        submit({ActionKind::GiveAllWeapons});
                    ImGui::EndDisabled();
                    note("Four reference cheat collections. Actual inventory coverage is not verified.");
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
                    ImGui::EndDisabled();
                    ImGui::EndDisabled();
                    if (s.in_vehicle)
                        note("Exit the vehicle to teleport.");
                },
                [&] {
                    section("Session bookmark");
                    ImGui::BeginDisabled(!s.player_valid);
                    if (ImGui::Button("Save current location", {-1, 0})) {
                        bookmark_[0] = s.x;
                        bookmark_[1] = s.y;
                        bookmark_[2] = s.z;
                        bookmark_valid_ = true;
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
        note("Player API unavailable; check native status and optional startup overrides.");
}

void Dashboard::draw_vehicles(const GameSnapshot& s, ImU32 accent) {
    auto submit = [&](VehicleAction a) {
        vehicle_request_status_ =
            game_->request_vehicle_action(a) ? "Vehicle request queued" : "Vehicle request rejected";
        if (std::string_view(vehicle_request_status_) == "Vehicle request rejected") notices().push("Vehicle request refused", NoticeTone::Warning);
    };
    status_line(s.vehicle_status, s.vehicle_controls);
    char speed[32] = "--", model[24] = "--";
    if (s.vehicle_valid) {
        std::snprintf(speed, sizeof(speed), "%.1f km/h", s.vehicle_speed * 3.6f);
        std::snprintf(model, sizeof(model), "%016llX", static_cast<unsigned long long>(s.vehicle_model));
    }
    metric_pair("CURRENT SPEED", speed, "CURRENT MODEL", model, accent);
    {
        const char* groups[] = {"Spawner", "Current vehicle", "Tuning"};
        tab_row("vehicle_group", groups, 3, vehicle_group_);
        if (vehicle_group_ == 1) {
            const char* tabs[] = {"Maintenance", "Utility"};
            tab_row("vehicle_tabs", tabs, 2, vehicle_tab_);
        } else {
            int only = 0;
            const char* tabs[] = {vehicle_group_ == 0 ? "Catalog" : "Performance"};
            tab_row("vehicle_single_tab", tabs, 1, only);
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
                                           : (spawn_key ? vehicle_model_ : "Choose a vehicle below"));
                    ImGui::Checkbox("Enter driver seat", &warp_spawn_);
                    ImGui::Checkbox("Settle onto ground", &ground_spawn_);
                    ImGui::BeginDisabled(!s.spawn_available || s.spawn_busy || s.in_vehicle || !spawn_key);
                    if (ImGui::Button("Spawn selected vehicle", {-1, 36}))
                        submit({VehicleKind::Spawn, warp_spawn_, 0, spawn_key, ground_spawn_});
                    ImGui::EndDisabled();
                    if (s.spawn_busy)
                        note("Spawn pending; duplicate requests blocked.");
                    else if (s.in_vehicle)
                        note("Exit your vehicle before spawning.");
                    else
                        note("Spawn in a clear area; about 8 m ahead.");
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
                    const char* groups[] = {"All names", "A-G", "H-N", "O-U", "V-Z", "Other"};
                    ImGui::SetNextItemWidth(-1);
                    ImGui::Combo("##name_group", &vehicle_group_filter_, groups, 6);
                    ImGui::SetNextItemWidth(-1);
                    ImGui::InputTextWithHint("##model_search", "Search by name or model key",
                                             vehicle_filter_.InputBuf,
                                             IM_ARRAYSIZE(vehicle_filter_.InputBuf));
                    vehicle_filter_.Build();
                    auto matches = [&](const VehicleModel& m, const char* k) {
                        return (!vehicle_group_filter_ || catalog_group(m.name) == vehicle_group_filter_) &&
                               (vehicle_filter_.PassFilter(m.name) || vehicle_filter_.PassFilter(k));
                    };
                    int count = 0;
                    for (const auto& m : vehicle_catalog) {
                        char k[24];
                        std::snprintf(k, sizeof(k), "%016llX", static_cast<unsigned long long>(m.key));
                        if (matches(m, k))
                            ++count;
                    }
                    ImGui::TextDisabled("%d / 327 matching models", count);
                    if (ImGui::BeginChild("vehicle_models", {0, 220}, ImGuiChildFlags_Borders)) {
                        int i = 0;
                        for (const auto& m : vehicle_catalog) {
                            ++i;
                            char k[24];
                            std::snprintf(k, sizeof(k), "%016llX", static_cast<unsigned long long>(m.key));
                            if (!matches(m, k))
                                continue;
                            ImGui::PushID(i);
                            if (ImGui::Selectable(m.name, spawn_key == m.key, ImGuiSelectableFlags_None,
                                                  {0, 24}))
                                std::snprintf(vehicle_model_, sizeof(vehicle_model_), "%s", k);
                            ImGui::PopID();
                        }
                    }
                    ImGui::EndChild();
                });
        } else if (vehicle_group_ == 1 && vehicle_tab_ == 0) {
            panels(
                "maintenance_panels",
                [&] {
                    section("Condition & protection");
                    if (s.vehicle_valid)
                        ImGui::Text("Engine: %.2f | Body: %.2f (native units)", s.engine_health,
                                    s.body_health);
                    else
                        note("Enter a vehicle to modify it.");
                    ImGui::BeginDisabled(!s.vehicle_valid || !s.vehicle_controls);
                    pair_buttons(
                        "repair", "Repair vehicle", "Wash vehicle", [&] { submit({VehicleKind::Repair}); },
                        [&] { submit({VehicleKind::Wash}); });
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
                    ImGui::EndDisabled();
                });
        } else if (vehicle_group_ == 1 && vehicle_tab_ == 1) {
            const bool ready = s.vehicle_valid && s.vehicle_controls;
            panels(
                "utility_panels",
                [&] {
                    section("Engine & lights");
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
                    section("Doors & dirt");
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
                    section("Driving & handling");
                    if (!s.vehicle_valid)
                        note("Enter a vehicle to modify it.");
                    ImGui::BeginDisabled(!s.vehicle_valid || !s.vehicle_controls);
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
                    section("Driving utilities");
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
        note("Vehicle API unavailable; check native status and optional startup overrides.");
}

void Dashboard::draw_world(const GameSnapshot& s, ImU32 accent) {
    status_line(s.status, s.player_valid);
    section("Game session");
    if (s.player_valid) {
        char frame[24], thread[24];
        std::snprintf(frame, sizeof(frame), "%d", s.frame);
        std::snprintf(thread, sizeof(thread), "%d", s.script_thread);
        metric_pair("GAME FRAME", frame, "SCRIPT THREAD", thread, accent);
        ImGui::Text("Game timer: %d ms", s.timer_ms);
        ImGui::TextDisabled("Sample age: %llu ms", static_cast<unsigned long long>(s.sample_age_ms));
    } else
        note("No validated game sample yet.");
    section("Native bridge");
    ImGui::Text("Handlers: %llu | Ambiguous: %llu", static_cast<unsigned long long>(s.native_count),
                static_cast<unsigned long long>(s.ambiguous_count));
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
    const auto ss = game_->stats_snapshot();
    status_line(ss.status, ss.available);
    section("Story mode stats",
            "Experimental editor. Back up your save. Changes may persist through normal autosave.");
    std::uint32_t base = 0;
    const bool parsed = native::stat_hash(stat_base_, base) && base != 0;
    ImGui::BeginDisabled(ss.busy);
    ImGui::SetNextItemWidth(-1);
    stat_filter_.Draw("##statsearch", -1);
    if (!stat_filter_.IsActive())
        note("Search stat names or category above");
    if (ImGui::BeginListBox("##statcatalog", {-1, 100})) {
        for (const auto& item : stat_catalog) {
            char label[180]{};
            std::snprintf(label, sizeof(label), "%s  [%s]  %08X", item.name, item.category, item.hash);
            if (!stat_filter_.PassFilter(label))
                continue;
            ImGui::PushID(static_cast<int>(item.hash));
            if (ImGui::Selectable(label, parsed && base == item.hash)) {
                std::snprintf(stat_base_, sizeof(stat_base_), "%08X", item.hash);
                selected_stat_ = {};
                stat_confirm_ = false;
            }
            ImGui::PopID();
        }
        ImGui::EndListBox();
    }
    ImGui::SetNextItemWidth(-1);
    if (ImGui::InputTextWithHint("##statbase", "Base stat hash (hex)", stat_base_, sizeof(stat_base_))) {
        selected_stat_ = {};
        stat_confirm_ = false;
    }
    std::uint32_t input_base = 0;
    bool good = native::stat_hash(stat_base_, input_base) && input_base != 0;
    auto send = [&](StatRequest req) {
        stat_request_status_ =
            game_->request_stat(req) ? "Request queued" : "Request refused; check native status";
        if (std::string_view(stat_request_status_) != "Request queued") notices().push("Stat request refused", NoticeTone::Warning);
    };
    ImGui::BeginDisabled(!ss.available || !good);
    if (ImGui::Button("Find live scopes", {-1, 0})) {
        selected_stat_ = {};
        stat_confirm_ = false;
        send({StatOperation::Find, {input_base, 0, 0}});
    }
    ImGui::EndDisabled();
    if (good && ss.base == input_base) {
        ImGui::Text("Matching IDs: %u%s", ss.count, ss.partial ? " (partial scan)" : "");
        if (ss.count && ImGui::BeginListBox("##scopes", {-1, 75})) {
            for (unsigned i = 0; i < ss.count && i < ss.matches.size(); ++i) {
                auto id = ss.matches[i];
                char label[100]{};
                int slot = -1;
                for (int j = 0; j < 5; ++j)
                    if (id.prefix && id.prefix == ss.prefixes[j]) {
                        slot = j;
                        break;
                    }
                if (slot >= 0)
                    std::snprintf(label, sizeof(label), "P%d | Perm %08X   Prefix %08X", slot, id.perm,
                                  id.prefix);
                else
                    std::snprintf(label, sizeof(label), "%s | Perm %08X   Prefix %08X",
                                  id.prefix ? "Other scope" : "Unprefixed", id.perm, id.prefix);
                ImGui::PushID(static_cast<int>(i));
                if (ImGui::Selectable(label, selected_stat_ == id)) {
                    selected_stat_ = id;
                    stat_confirm_ = false;
                }
                ImGui::PopID();
            }
            ImGui::EndListBox();
        }
    }
    section("Read and edit", "Select the actual stat type. Do not guess the profile or type.");
    const char* types[] = {"Integer", "Float", "Boolean"};
    int type = static_cast<int>(stat_type_);
    ImGui::SetNextItemWidth(-1);
    if (ImGui::Combo("##stattype", &type, types, 3)) {
        stat_type_ = static_cast<StatType>(type);
        stat_confirm_ = false;
    }
    const bool chosen = good && selected_stat_.base == input_base && ss.base == input_base &&
                        native::stat_member(ss, selected_stat_);
    ImGui::BeginDisabled(!ss.available || !chosen);
    if (ImGui::Button("Read current value", {-1, 0})) {
        stat_confirm_ = false;
        send({StatOperation::Read, selected_stat_, stat_type_});
    }
    ImGui::EndDisabled();
    const bool valid = chosen && ss.valid && ss.id == selected_stat_ && ss.type == stat_type_;
    if (valid) {
        if (stat_loaded_token_ != ss.token) {
            stat_loaded_token_ = ss.token;
            stat_edit_ = ss.value;
            stat_confirm_ = false;
        }
        if (stat_type_ == StatType::Integer) {
            ImGui::Text("Current: %d", ss.value.integer);
            ImGui::SetNextItemWidth(-1);
            ImGui::InputScalar("##statint", ImGuiDataType_S32, &stat_edit_.integer);
        } else if (stat_type_ == StatType::Float) {
            ImGui::Text("Current: %.6g", ss.value.decimal);
            ImGui::SetNextItemWidth(-1);
            ImGui::InputFloat("##statfloat", &stat_edit_.decimal);
        } else {
            ImGui::Text("Current: %s", ss.value.boolean ? "True" : "False");
            ImGui::Checkbox("New value", &stat_edit_.boolean);
        }
        ImGui::Checkbox("I verified the scope and type (solo only)", &stat_confirm_);
        ImGui::BeginDisabled(!ss.available || !stat_confirm_ ||
                             !native::stat_value_valid(stat_type_, stat_edit_));
        if (ImGui::Button("Apply & verify", {-1, 0})) {
            send({StatOperation::Write, selected_stat_, stat_type_, stat_edit_, ss.token});
            stat_confirm_ = false;
        }
        ImGui::EndDisabled();
    }
    ImGui::EndDisabled();
    note(stat_request_status_);
}

void Dashboard::draw_scripts() {
    if (!scripts_) {
        ImGui::TextDisabled("Lua disabled in menu-only diagnostic mode.");
        return;
    }
    section("Local scripts", "Only scripts you explicitly load will run.");
    auto entries = scripts_->entries();
    for (auto& e : entries) {
        auto n = name(e.file);
        ImGui::PushID(n.c_str());
        auto label = n + "  [" + e.status + "]###script";
        if (ImGui::Selectable(label.c_str(), selected_ == e.file, ImGuiSelectableFlags_None, {0, 28}))
            selected_ = e.file;
        ImGui::PopID();
    }
    if (entries.empty())
        ImGui::TextDisabled("No .lua files in scripts/.");
    if (!selected_.empty()) {
        ImGui::Text("Selected: %s", name(selected_).c_str());
        if (ImGui::Button("Load"))
            scripts_->load(selected_);
        ImGui::SameLine();
        if (ImGui::Button("Unload"))
            scripts_->unload(selected_);
        ImGui::SameLine();
        if (ImGui::Button("Reload")) {
            scripts_->unload(selected_);
            scripts_->load(selected_);
        }
        ImGui::Separator();
        Port port(graphics_, assets_);
        ImGui::PushID("script_controls");
        scripts_->draw(selected_, port);
        ImGui::PopID();
    }
    ImGui::Spacing();
    ImGui::Separator();
    ImGui::TextUnformatted("Runtime log");
    if (ImGui::Button("Clear log"))
        scripts_->clear_logs();
    for (auto& s : scripts_->logs())
        ImGui::TextWrapped("%s", s.c_str());
}

void Dashboard::draw_settings() {
    section("Appearance");
    ImGui::Checkbox("Purple accent", &purple_);
    section("Notifications");
    ImGui::Checkbox("Show notifications", &notices_enabled_);
    ImGui::Checkbox("Animate notifications", &notice_animations_);
    ImGui::BeginDisabled(!notices_enabled_);
    if (ImGui::Button("Preview info")) notices().push("AuroraVI notification preview", NoticeTone::Info, true);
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

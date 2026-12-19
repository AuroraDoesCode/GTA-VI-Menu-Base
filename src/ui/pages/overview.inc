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
        if (identity.target == GameTarget::Rdr2) {
            ImGui::TextUnformatted(graphics_.composition() ? "UI mode: independent composition" : "UI mode: standalone preview");
            ImGui::TextWrapped("%s", s.status);
            if (identity.backend == BackendKind::Preview) ImGui::TextDisabled("Gameplay adapter not installed; generic Lua UI scripts can be loaded manually.");
        } else game_state_line(s.status, s.player_valid);
        if (identity.target == GameTarget::Rdr2 && identity.backend != BackendKind::Preview)
            ImGui::TextDisabled("Native handlers resolved: %llu", static_cast<unsigned long long>(s.native_count));
        else if (identity.backend != BackendKind::Preview)
            ImGui::TextDisabled("Natives Registered (discovered): %llu   Ambiguous: %llu",
                    static_cast<unsigned long long>(s.native_count),
                    static_cast<unsigned long long>(s.ambiguous_count));
    } else
        ImGui::TextDisabled("No game backend connected.");
}

void Dashboard::draw_settings() {
    section("Appearance");
    if(ImGui::BeginCombo("Accent presets","Choose a preset")) {
        constexpr const char* names[]{"Aurora purple","Ocean cyan","Rose","Mint","Amber"};
        constexpr std::array<float,3> colours[]{{.78f,.21f,.88f},{.17f,.79f,.84f},{.94f,.42f,.61f},{.36f,.85f,.66f},{.95f,.69f,.24f}};
        for(int i=0;i<5;++i) if(ImGui::Selectable(names[i])) {prefs_.custom_accent=true;prefs_.accent=colours[i];store_preferences();}
        ImGui::EndCombo();
    }
    if (ImGui::Checkbox("Purple accent", &purple_)) store_preferences();
    if (ImGui::Checkbox("Controller menu navigation", &prefs_.gamepad_navigation)) store_preferences();
    if(prefs_.gamepad_navigation && !(ImGui::GetIO().BackendFlags & ImGuiBackendFlags_HasGamepad)) note("No controller reported by the ImGui input backend.");
    if (ImGui::Checkbox("Custom accent", &prefs_.custom_accent)) store_preferences();
    if (prefs_.custom_accent) {
        if (ImGui::ColorEdit3("Accent colour",prefs_.accent.data(),ImGuiColorEditFlags_NoInputs)) store_preferences();
    }
    ImGui::SliderFloat("Glow intensity", &prefs_.glow, 0.f, 2.f, "%.2fx");
    if (ImGui::IsItemDeactivatedAfterEdit()) store_preferences();
    section("HUD");
    if (ImGui::Checkbox("Show F7 hint when menu is closed", &prefs_.closed_menu_hint)) store_preferences();
    if ((!game_ || game_->identity().target != GameTarget::Rdr2) && ImGui::Checkbox("Speedometer", &prefs_.speedometer)) store_preferences();
    if (ImGui::Checkbox("Show FPS counter", &prefs_.hud_performance)) store_preferences();
    ImGui::TextDisabled("Displays Aurora overlay FPS and frame time, not game FPS.");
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
    ImGui::TextDisabled("Font Awesome Free solid icons; sidebar.png is a fallback atlas.");
    if (!asset_error_.empty())
        ImGui::TextWrapped("Asset: %s", asset_error_.c_str());
    if (atlas_)
        ImGui::Image(atlas_, {320, 256});
    if (session_stop_.available()) {
        section("Session");
        const char* blocker = ui::session_stop_blocker(game_);
        ImGui::BeginDisabled(blocker != nullptr);
        if (ImGui::Button("Stop Aurora", {-1.f, 0.f})) ImGui::OpenPopup("Stop Aurora?");
        ImGui::EndDisabled();
        if (blocker) ImGui::TextWrapped("%s", blocker);
        ImGui::TextDisabled("Stops Aurora for this game session; the DLL remains loaded.");
        if (ImGui::BeginPopupModal("Stop Aurora?", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
            ImGui::TextWrapped("This closes the menu and HUD, unloads Lua scripts and disables gameplay processing. Restart the game to load Aurora again.");
            ImGui::TextWrapped("Restore normal time, weather and any active gameplay overrides first. Existing changes may persist until the game restarts.");
            const char* reason = ui::session_stop_blocker(game_);
            if (reason) ImGui::TextWrapped("%s", reason);
            ImGui::BeginDisabled(reason != nullptr);
            if (ImGui::Button("Stop for this session")) {
                if (session_stop_.request(game_)) ImGui::CloseCurrentPopup();
            }
            ImGui::EndDisabled();
            ImGui::SameLine();
            if (ImGui::Button("Cancel")) ImGui::CloseCurrentPopup();
            ImGui::EndPopup();
        }
    }

}

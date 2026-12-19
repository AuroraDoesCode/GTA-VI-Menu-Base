void Dashboard::draw_journey() {
    section("Journey statistics","Estimated from available speed samples, not the game's odometer.");
    if (ImGui::Combo("Speed units", &prefs_.speed_unit, ui::speed_units, 3)) store_preferences();
    char distance[40]{}, duration[40]{}, peak[40]{}, average[40]{};
    std::snprintf(distance,sizeof(distance),"%.2f km",journey_.distance_m/1000.0);
    std::snprintf(duration,sizeof(duration),"%.0f s",journey_.seconds);
    std::snprintf(peak,sizeof(peak),"%.1f %s",ui::display_speed(journey_.peak_mps,prefs_.speed_unit),ui::speed_units[prefs_.speed_unit]);
    std::snprintf(average,sizeof(average),"%.1f %s",ui::display_speed(journey_.average_mps(),prefs_.speed_unit),ui::speed_units[prefs_.speed_unit]);
    const auto accent = ImGui::GetColorU32(ImGuiCol_CheckMark);
    metric_pair("Distance",distance,"Sampled time",duration,accent);
    metric_pair("Peak speed",peak,"Average speed",average,accent);
    ImGui::TextDisabled("%s",journey_.tracking ? "Recording valid samples" : "Paused: no recent vehicle sample");
    if (ImGui::Button("Reset journey",{-1,0})) journey_.reset();
    note("A different vehicle starts a new journey. Missing samples and long frame gaps are skipped.");
}
void Dashboard::draw_visuals() {
    section("Overlay HUD", "Widgets appear while the menu is closed. Independent composition renderer only.");
    if (!graphics_.composition()) note("Switch to the composition renderer to see these widgets.");
    toggle_row("recording", "Clean recording mode", "Hide HUD and notifications when the menu is closed.", prefs_.hud_clean, true, [&](bool value){prefs_.hud_clean=value;store_preferences();});
    note("F7 still opens the menu.");
    if (ImGui::Checkbox("Menu opening hint",&prefs_.closed_menu_hint)) store_preferences();
    const bool rdr2 = game_ && game_->identity().target == GameTarget::Rdr2;
    if (!rdr2 && ImGui::Checkbox("Speedometer",&prefs_.speedometer)) store_preferences();
    if (ImGui::Checkbox("Player information",&prefs_.hud_player)) store_preferences();
    if (ImGui::Checkbox("FPS / overlay performance monitor",&prefs_.hud_performance)) store_preferences();
    if (frame_history_.count) {
        ImGui::Text("Overlay: %.0f FPS / %.2f ms",frame_history_.fps(),frame_history_.average_ms());
        ImGui::PlotLines("##overlay_frames",frame_history_.samples.data(),int(frame_history_.count),
            frame_history_.count==frame_history_.samples.size()?int(frame_history_.next):0,"Frame interval (ms)",0.f,100.f,ImVec2(0,70));
        note("Measures the overlay frame interval, not the game's render FPS.");
    }
    section("Custom crosshair");
    if (ImGui::Checkbox("Show crosshair",&prefs_.hud_crosshair)) store_preferences();
    if (ImGui::Combo("Style",&prefs_.crosshair_style,"Cross\0Dot\0Ring\0")) store_preferences();
    ImGui::SliderFloat("Size",&prefs_.crosshair_size,3.f,20.f,"%.0f px");
    if (ImGui::IsItemDeactivatedAfterEdit()) store_preferences();
    ImGui::SliderFloat("Opacity",&prefs_.crosshair_opacity,.1f,1.f,"%.2f");
    if (ImGui::IsItemDeactivatedAfterEdit()) store_preferences();
    if (ImGui::ColorEdit3("Crosshair colour",prefs_.crosshair_color.data())) store_preferences();
    if (!rdr2) draw_journey();
}

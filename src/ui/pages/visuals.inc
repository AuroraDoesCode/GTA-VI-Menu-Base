void Dashboard::draw_journey() {
    section("Journey statistics","Estimated from available speed samples, not the game's odometer.");
    if (ImGui::Combo("Speed units", &prefs_.speed_unit, ui::speed_units, 3)) store_preferences();
    ImGui::Text("Distance: %.2f km",journey_.distance_m/1000.0);
    ImGui::Text("Sampled time: %.0f seconds",journey_.seconds);
    ImGui::Text("Peak speed: %.1f %s",ui::display_speed(journey_.peak_mps,prefs_.speed_unit),ui::speed_units[prefs_.speed_unit]);
    ImGui::Text("Average speed: %.1f %s",ui::display_speed(journey_.average_mps(),prefs_.speed_unit),ui::speed_units[prefs_.speed_unit]);
    ImGui::TextDisabled("%s",journey_.tracking ? "Recording valid samples" : "Paused: no recent vehicle sample");
    if (ImGui::Button("Reset journey",{-1,0})) journey_.reset();
    note("A different vehicle starts a new journey. Missing samples and long frame gaps are skipped.");
}
void Dashboard::draw_visuals() {
    section("Overlay HUD", "Widgets appear while the menu is closed. Independent composition renderer only.");
    if (!graphics_.composition()) note("Switch to the composition renderer to see these widgets.");
    if (ImGui::Checkbox("Clean recording mode",&prefs_.hud_clean)) store_preferences();
    note("Hides all Aurora HUD elements, notifications and the F7 hint while closed. F7 still opens the menu.");
    if (ImGui::Checkbox("Menu opening hint",&prefs_.closed_menu_hint)) store_preferences();
    if (ImGui::Checkbox("Speedometer",&prefs_.speedometer)) store_preferences();
    if (ImGui::Combo("Speed units", &prefs_.speed_unit, ui::speed_units, 3)) store_preferences();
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
}

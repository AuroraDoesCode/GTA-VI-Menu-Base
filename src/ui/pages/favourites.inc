void Dashboard::draw_favourites(bool vi, bool rdr2) {
    section("Pinned destinations","Pin pages or sub-tabs for quick access. Shortcuts only navigate the menu.");
    const auto show=[&](const std::vector<std::string>& entries) {
        for(const auto& label:entries) {
            if(const auto* dest=ui::destination(label); dest && ui::matches(*dest,"",vi,scripts_!=nullptr,rdr2)) {
                if(ImGui::Selectable(label.c_str())) navigate(*dest);
            }
        }
    };
    if(prefs_.pinned_pages.empty()) note("No pinned destinations yet.");
    ImGui::PushID("pinned_destinations");show(prefs_.pinned_pages);ImGui::PopID();
    section("Recent destinations");
    ImGui::PushID("recent_destinations");show(prefs_.recent_pages);ImGui::PopID();
    if(ImGui::Button("Clear recent history")) {prefs_.recent_pages.clear();store_preferences();}
    section("Manage pins");
    if(ImGui::BeginChild("pin_list",{0,170},ImGuiChildFlags_Borders)) {
        for(const auto& d:ui::destinations) {
            if(d.page==12 || !ui::matches(d,"",vi,scripts_!=nullptr,rdr2)) continue;
            bool pinned=std::find(prefs_.pinned_pages.begin(),prefs_.pinned_pages.end(),d.label)!=prefs_.pinned_pages.end();
            if(ImGui::Checkbox(d.label.data(),&pinned)) {pin_page(prefs_.pinned_pages,d.label);store_preferences();}
        }
    }
    ImGui::EndChild();
    section("Navigation shortcuts","Ctrl+1 through Ctrl+4 work while the menu has keyboard focus; Ctrl+K opens search.");
    for(int slot=0;slot<4;++slot) {
        ImGui::PushID(slot);
        ImGui::Text("Ctrl+%d",slot+1); ImGui::SameLine();
        ImGui::SetNextItemWidth(-1);
        if(ImGui::BeginCombo("##shortcut",prefs_.shortcuts[slot].empty()?"Unassigned":prefs_.shortcuts[slot].c_str())) {
            if(ImGui::Selectable("Unassigned")) {prefs_.shortcuts[slot].clear();store_preferences();}
            for(const auto& d:ui::destinations) if(ui::matches(d,"",vi,scripts_!=nullptr,rdr2)) {
                if(ImGui::Selectable(d.label.data(),prefs_.shortcuts[slot]==d.label)) {prefs_.shortcuts[slot]=d.label;store_preferences();}
            }
            ImGui::EndCombo();
        }
        ImGui::PopID();
    }
}

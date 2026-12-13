void Dashboard::draw_reference_catalogue() {
    using namespace aurora::vi::reference;
    if(page_==8) {
        ImGui::RadioButton("Catalogue",&location_tab_,0); ImGui::SameLine();
        ImGui::RadioButton("Saved locations",&location_tab_,1);
        if(location_tab_==1) {draw_saved_locations();return;}
    }
    if (page_ == 10) {
        ImGui::RadioButton("Characters", &reference_tab_, 0);
        ImGui::SameLine();
        ImGui::RadioButton("Animations", &reference_tab_, 1);
    }
    const bool animations_page = page_ == 10 && reference_tab_ == 1;
    const auto rows = catalogue(page_, reference_tab_);
    const int key = page_ * 2 + (page_ == 10 ? reference_tab_ : 0);
    bool changed = key != reference_key_;
    if (changed) {
        reference_key_ = key;
        reference_query_[0] = '\0';
        reference_category_ = 0;
        reference_selected_ = -1;
        reference_categories_ = categories(rows);
    }
    section(ui::nav_page(page_)->label, page_ == 8 ? "Approximate map positions. Verify X, Y and altitude before teleporting." :
        page_ == 10 && reference_tab_ == 1 ? "Play verified scenario-hash entries on your current character, or enter a scenario hash manually." :
        "Reference catalogue. Select an entry to inspect its available information.");
    if (page_ == 9) note("GTA VI reference labels only. Item IDs and live outfit application are not verified; GTA V variation indices are not interchangeable.");
    ImGui::SetNextItemWidth(-1.f);
    changed |= ImGui::InputTextWithHint("##reference_search", "Search names, categories and details", reference_query_, sizeof(reference_query_));
    ImGui::SetNextItemWidth(-1.f);
    if (ImGui::BeginCombo("##reference_category", reference_category_ == 0 ? "All categories" : reference_categories_[reference_category_-1].data())) {
        if (ImGui::Selectable("All categories", reference_category_ == 0)) { reference_category_ = 0; changed = true; }
        for (std::size_t i = 0; i < reference_categories_.size(); ++i) {
            if (ImGui::Selectable(reference_categories_[i].data(), reference_category_ == i+1)) { reference_category_ = i+1; changed = true; }
        }
        ImGui::EndCombo();
    }
    if (animations_page) changed |= ImGui::Checkbox("Playable scenarios only", &reference_playable_only_);
    if (changed) {
        reference_matches_ = filter(rows, reference_query_, reference_category_ ? reference_categories_[reference_category_-1] : std::string_view{}, animations_page && reference_playable_only_);
        reference_selected_ = -1;
        reference_position_confirmed_ = false;
    }
    const bool animation_target = animations_page && game_ && game_->identity().target == GameTarget::GtaVI;
    const auto animation_sample = animation_target ? game_->snapshot() : GameSnapshot{};
    const bool animation_character = animation_target && animation_sample.player_valid && !animation_sample.in_vehicle && animation_sample.writes_enabled;
    const bool can_play = animation_character && animation_sample.scenario_playback_available;
    const bool can_stop = animation_character && animation_sample.animation_stop_available;
    if (animations_page) {
        if (!animation_target) note("Scenario playback is GTA VI only.");
        else if (!animation_sample.player_valid) note("Waiting for player data.");
        else if (animation_sample.in_vehicle) note("Exit the vehicle to play or stop scenarios.");
        else if (!animation_sample.writes_enabled) note("Player actions are unavailable.");
        else if (!can_play) note("Scenario playback is not available on this backend.");
        ImGui::SetNextItemWidth(-1.f);
        ImGui::InputTextWithHint("##reference_scenario_hash", "Scenario hash (hex)", reference_scenario_hash_, sizeof(reference_scenario_hash_));
        std::uint32_t manual_hash = 0;
        const std::string_view manual_text(reference_scenario_hash_);
        const auto parsed = std::from_chars(manual_text.data(), manual_text.data() + manual_text.size(), manual_hash, 16);
        const bool manual_valid = manual_text.size() == 8 && parsed.ec == std::errc{} && parsed.ptr == manual_text.data() + manual_text.size() && manual_hash != 0;
        ImGui::BeginDisabled(!manual_valid || !can_play);
        if (ImGui::Button("Play entered scenario")) {
            reference_animation_status_ = game_->request_animation_action({AnimationActionKind::PlayScenario, manual_hash}) ?
                "Scenario request queued" : "Scenario request could not be queued";
        }
        ImGui::EndDisabled();
        ImGui::SameLine();
        ImGui::BeginDisabled(!can_stop);
        if (ImGui::Button("Stop current ped task")) {
            reference_animation_status_ = game_->request_animation_action({AnimationActionKind::Stop, 0}) ?
                "Stop request queued" : "Stop request could not be queued";
        }
        ImGui::EndDisabled();
        if (*reference_animation_status_) note(reference_animation_status_);
        if (animation_target && animation_sample.action_status && *animation_sample.action_status) note(animation_sample.action_status);
    }
    ImGui::Text("%zu / %zu entries",reference_matches_.size(),rows.size());
    if (ImGui::BeginChild("reference_results", {0, std::max(100.f,ImGui::GetContentRegionAvail().y-(page_ == 8 ? 235.f : 110.f))}, ImGuiChildFlags_Borders)) {
        if (changed) ImGui::SetScrollY(0.f);
        ImGuiListClipper clipper;
        clipper.Begin(static_cast<int>(reference_matches_.size()));
        while (clipper.Step()) for (int i=clipper.DisplayStart; i<clipper.DisplayEnd; ++i) {
            const auto index = reference_matches_[i];
            const auto& row = rows[index];
            ImGui::PushID(static_cast<int>(index));
            std::string label(row.name);
            if (!row.detail.empty()) { label += "  -  "; label += row.detail; }
            if (animations_page && !scenario_hash(row)) label += " [Reference only]";
            if (ImGui::Selectable(label.c_str(), reference_selected_ == static_cast<int>(index)) && reference_selected_ != static_cast<int>(index)) {
                reference_selected_ = static_cast<int>(index);
                reference_position_confirmed_ = false;
                if (page_ == 8) {
                    reference_position_[0] = location_positions[index].x;
                    reference_position_[1] = location_positions[index].y;
                    reference_position_[2] = 0.f;
                }
            }
            if (ImGui::IsItemHovered()) ImGui::SetTooltip("%s | %s | %s",row.name.data(),row.category.data(),row.detail.data());
            ImGui::PopID();
        }
        if (reference_matches_.empty()) note("No matching entries.");
    }
    ImGui::EndChild();
    if (reference_selected_ >= 0 && static_cast<std::size_t>(reference_selected_) < rows.size()) {
        const auto& row = rows[reference_selected_];
        ImGui::TextWrapped("%s | %s",row.name.data(),row.category.data());
        if (!row.detail.empty()) note(row.detail.data());
        if (ImGui::Button("Copy name")) ImGui::SetClipboardText(row.name.data());
        if (animations_page) {
            const auto hash = scenario_hash(row);
            if (hash) {
                ImGui::Text("Scenario hash: %08X", hash);
                ImGui::BeginDisabled(!can_play);
                if (ImGui::Button("Play selected scenario", {-1, 0})) {
                    reference_animation_status_ = game_->request_animation_action({AnimationActionKind::PlayScenario, hash}) ?
                        "Scenario request queued" : "Scenario request could not be queued";
                }
                ImGui::EndDisabled();
            } else note("Reference only: no verified playback identifier.");
        }
        if (page_ == 8) {
            note("Map X/Y are approximate; Z=0 is a placeholder, not a ground height.");
            ImGui::SetNextItemWidth(-1);
            if (ImGui::InputFloat3("##reference_position", reference_position_, "%.2f")) reference_position_confirmed_ = false;
            ImGui::Checkbox("I have verified all three coordinates", &reference_position_confirmed_);
            ImGui::BeginDisabled(!game_ || game_->identity().target != GameTarget::GtaVI ||
                                 !coordinates_confirmed(reference_position_, reference_position_confirmed_));
            if (ImGui::Button("Open teleport with these coordinates", {-1,0})) {
                std::copy(std::begin(reference_position_), std::end(reference_position_), teleport_);
                page_ = 1; player_group_ = 0; player_tab_ = 2;
                reference_position_confirmed_ = false;
            }
            if(ImGui::Button("Create bookmark from these coordinates",{-1,0})) {
                location_edit_=-1; location_favourite_=false;location_verified_=true;
                std::copy(std::begin(reference_position_),std::end(reference_position_),location_draft_.begin());
                std::snprintf(location_name_,sizeof(location_name_),"%s",row.name.data());
                location_tab_=1;
            }
            ImGui::EndDisabled();
        }
    } else note("Select an entry to inspect its label and details.");
}

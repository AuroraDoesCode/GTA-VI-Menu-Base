void Dashboard::draw_reference_catalogue(int catalogue_page) {
    const int view = catalogue_page < 0 ? page_ : catalogue_page;
    using namespace aurora::vi::reference;
    if(view==9){draw_vi_live_wardrobe();return;}
    const bool animations_page = view == 15;
    if(view==10){draw_ped_catalogue();return;}
    const auto rows = catalogue(view, animations_page ? 1 : 0);
    const int key = view;
    bool changed = key != reference_key_;
    if (changed) {
        reference_key_ = key;
        reference_query_[0] = '\0';
        reference_category_ = 0;
        reference_selected_ = -1;
        reference_categories_ = categories(rows);
    }
    section(view == 8 ? "Location browser" : ui::nav_page(view)->label, view == 8 ? "Approximate map positions; ground teleport resolves altitude." :
        animations_page ? "Play verified scenario-hash entries on your current character, or enter a scenario hash manually." :
        "Reference catalogue. Select an entry to inspect its available information.");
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
        const auto category = reference_category_ ? reference_categories_[reference_category_-1] : std::string_view{};
        reference_matches_ = filter(rows, reference_query_, category, animations_page && reference_playable_only_);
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
    if (ImGui::BeginChild("reference_results", {0, std::max(100.f,ImGui::GetContentRegionAvail().y-(view == 8 ? 190.f : 110.f))}, ImGuiChildFlags_Borders)) {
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
                if (view == 8) {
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
        if (view == 8) {
            const bool vi_target=game_ && game_->identity().target==GameTarget::GtaVI;
            const auto sample=vi_target?game_->snapshot():GameSnapshot{};
            ImGui::SetNextItemWidth(-1.f);
            if(ImGui::InputFloat2("##reference_xy",reference_position_,"%.2f"))reference_position_confirmed_=false;
            ImGui::BeginDisabled(!vi_target||!sample.player_valid||!sample.writes_enabled||!sample.teleport_ground_available||sample.teleport_busy||
                !std::isfinite(reference_position_[0])||!std::isfinite(reference_position_[1]));
            if(ImGui::Button("Teleport to ground at X / Y",{-1,0})) {
                const bool accepted=game_->request_player_action({ActionKind::TeleportGround,false,reference_position_[0],reference_position_[1],0.f});
                notices().push(accepted?"Ground teleport queued":"Ground teleport rejected",accepted?NoticeTone::Info:NoticeTone::Warning);
            }
            ImGui::EndDisabled();
            if(vi_target&&sample.action_status&&*sample.action_status)note(sample.action_status);
            if(ImGui::CollapsingHeader("Exact XYZ / bookmark")) {
                note("Enter a verified altitude; the catalogue does not supply Z.");
                if(ImGui::InputFloat("Altitude (Z)",&reference_position_[2],0.f,0.f,"%.2f"))reference_position_confirmed_=false;
                ImGui::Checkbox("Verify XYZ", &reference_position_confirmed_);
                ImGui::BeginDisabled(!vi_target||!coordinates_confirmed(reference_position_,reference_position_confirmed_));
                if(ImGui::Button("Open exact teleport",{-1,0})) {
                    std::copy(std::begin(reference_position_),std::end(reference_position_),teleport_);
                    page_=1;player_group_=0;player_tab_=2;teleport_view_=ui::TeleportCoordinates;
                    reference_position_confirmed_=false;
                }
                if(ImGui::Button("Create bookmark",{-1,0})) {
                    location_edit_=-1;location_favourite_=false;location_verified_=true;
                    std::copy(std::begin(reference_position_),std::end(reference_position_),location_draft_.begin());
                    std::snprintf(location_name_,sizeof(location_name_),"%s",row.name.data());
                    page_=1;player_group_=0;player_tab_=2;teleport_view_=ui::TeleportBookmarks;
                }
                ImGui::EndDisabled();
            }
        }
    } else note("Select an entry to inspect its label and details.");
}

void Dashboard::draw_ped_catalogue() {
    namespace pc=vi::ped_catalogue;
    const auto& rows=pc::rows();
    static const auto categories=pc::categories();
    const bool vi_target=game_&&game_->identity().target==GameTarget::GtaVI;
    const auto sample=vi_target?game_->snapshot():GameSnapshot{};
    const bool player_ready=sample.player_valid && sample.health>0 && sample.sample_age_ms<=500;
    const bool can_spawn=vi_target && player_ready && sample.writes_enabled && sample.ped_spawn_available &&
        !sample.spawn_busy && !sample.teleport_busy && !sample.in_vehicle;
    const char* status=!player_ready?"Waiting for player":sample.in_vehicle?"Exit vehicle to spawn":
        (sample.spawn_busy||sample.teleport_busy)?"Operation in progress":can_spawn?"Ready":
        sample.ped_spawned_count>=32?"Tracked ped limit reached":"Spawning unavailable";
    char count[32];std::snprintf(count,sizeof(count),"%u / 32",sample.ped_spawned_count);
    metric_pair("PED SPAWNER",status,"TRACKED SPAWNED PEDS",count,ImGui::GetColorU32(ImGuiCol_CheckMark));
    const bool wide=ImGui::GetContentRegionAvail().x>=620.f;
    const float list_height=wide?std::max(180.f,ImGui::GetContentRegionAvail().y-125.f):210.f;
    panels("ped_browser_panels",[&]{
        section("Model browser");
        ImGui::SetNextItemWidth(-1.f);
        ped_dirty_|=ImGui::InputTextWithHint("##ped_search","Search name, model or hash",ped_query_,sizeof(ped_query_));
        ImGui::SetNextItemWidth(-1.f);
        if(ImGui::BeginCombo("##ped_category",ped_category_?categories[ped_category_-1].data():"All categories")) {
            if(ImGui::Selectable("All categories",ped_category_==0)){ped_category_=0;ped_dirty_=true;}
            for(std::size_t i=0;i<categories.size();++i)if(ImGui::Selectable(categories[i].data(),ped_category_==i+1)){ped_category_=i+1;ped_dirty_=true;}
            ImGui::EndCombo();
        }
        const bool changed=ped_dirty_;
        if(changed){
            ped_matches_=pc::search(ped_query_,ped_category_?categories[ped_category_-1]:std::string_view{});
            if(ped_selected_>=0 && std::find(ped_matches_.begin(),ped_matches_.end(),static_cast<std::size_t>(ped_selected_))==ped_matches_.end())ped_selected_=-1;
            ped_dirty_=false;
        }
        ImGui::TextDisabled("%zu / %zu models",ped_matches_.size(),rows.size());
        if(ImGui::BeginChild("##merged_peds",{0,list_height},ImGuiChildFlags_Borders)){
            if(changed)ImGui::SetScrollY(0.f);
            ImGuiListClipper clipper;clipper.Begin(static_cast<int>(ped_matches_.size()));
            while(clipper.Step())for(int i=clipper.DisplayStart;i<clipper.DisplayEnd;++i){
                const auto index=ped_matches_[i];const auto& row=rows[index];
                ImGui::PushID(static_cast<int>(index));
                const auto label=std::string(row.name())+" / "+std::string(row.category());
                if(ImGui::Selectable(label.c_str(),ped_selected_==static_cast<int>(index)))ped_selected_=static_cast<int>(index);
                if(ImGui::IsItemHovered())ImGui::SetTooltip("%s | %s",row.name().data(),row.category().data());
                ImGui::PopID();
            }
            if(ped_matches_.empty())note("No matching models.");
        }ImGui::EndChild();
    },[&]{
        section("Selected model");
        const bool has_selection=ped_selected_>=0 && static_cast<std::size_t>(ped_selected_)<rows.size();
        if(has_selection){
            const auto& row=rows[static_cast<std::size_t>(ped_selected_)];
            const auto key=vi::catalogue_search::hex_key(row.key);
            ImGui::TextWrapped("%s",row.name().data());
            note(row.category().data());
            ImGui::Text("Key: %s",key.data());
            if(ImGui::Button("Copy key"))ImGui::SetClipboardText(key.data());
            ImGui::SameLine();if(ImGui::Button("Copy name"))ImGui::SetClipboardText(row.name().data());
        }else note("Choose a model from the browser.");
        ImGui::BeginDisabled(!has_selection||!can_spawn);
        if(ImGui::Button("Spawn selected ped nearby",{-1,0}) && has_selection){
            VehicleAction a{VehicleKind::SpawnPed};a.model=rows[static_cast<std::size_t>(ped_selected_)].key;a.ground=false;
            ped_request_status_=game_->request_vehicle_action(a)?"":"Ped creation refused";
        }ImGui::EndDisabled();
        ImGui::BeginDisabled(!has_selection||!vi_target);
        if(ImGui::Button("Open appearance draft",{-1,0}) && has_selection){
            vi_appearance_.mark();vi_appearance_.draft.model=rows[static_cast<std::size_t>(ped_selected_)].key;
            vi_appearance_status_="Model key selected; existing draft parts retained (compatibility not verified)";
            page_=1;player_group_=2;player_tab_=1;
        }ImGui::EndDisabled();
        note("One NPC per request, approximately 4 m ahead.");
        if(*ped_request_status_)note(ped_request_status_);
        if(player_ready || sample.spawn_busy)ImGui::TextWrapped("%s",sample.ped_spawn_status);
        if(has_selection && ImGui::CollapsingHeader("Model details")){
            const auto& row=rows[static_cast<std::size_t>(ped_selected_)];
            note(row.named?(row.legacy?"Sources: supplied names.json + existing model reference":"Source: supplied names.json (explicit key)"):"Source: existing model reference (computed key candidate)");
            if(row.name_key_mismatch())note("Model name and computed key differ; retaining supplied identifier.");
            if(!row.model_name().empty())ImGui::TextWrapped("Model: %s",row.model_name().data());
            if(const auto* data=vi::character::metadata(row.legacy?row.legacy->name:row.model_name())){
                ImGui::Text("Tuning record: %08X (not model key)",static_cast<unsigned>(data->record_hash));
                ImGui::TextWrapped("Fragment: %s | Capsule: %s",data->fragment.data(),data->capsule.data());
                ImGui::TextWrapped("Age: %s | Size: %s | Scale: %.2f",data->age.data(),data->size.data(),data->reference_scale);
                ImGui::TextWrapped("Face group: %s | Component set: %s",data->facial_group.data(),data->component_set.data());
            }
        }
        if(ImGui::CollapsingHeader("Current character")){
            if(!sample.player_valid || !sample.vi_model_key){note("No current character sample.");return;}
            const auto key=vi::catalogue_search::hex_key(sample.vi_model_key);
            const auto* current=pc::find(sample.vi_model_key);
            ImGui::TextWrapped("%s (%s)",current?current->name().data():"Unknown model",key.data());
            if(ImGui::Button("Copy current model key"))ImGui::SetClipboardText(key.data());
            if(ImGui::Button("Find current model",{-1,0})){
                std::snprintf(ped_query_,sizeof(ped_query_),"%s",key.data());ped_category_=0;ped_dirty_=true;
            }
        }
    });
}

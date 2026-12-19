void Dashboard::draw_garage(const GameSnapshot& s) {
    section("Saved builds", "Spawn a saved model directly or open it in the spawner. Paint, neon and plates are local design fields only.");
    if (!garage_loaded_) {
        note("Unable to read vi-garage.cfg. Saving disabled to preserve the existing file.");
        return;
    }
    auto load_draft = [&](int index) {
        garage_selected_ = index;
        garage_draft_ = index < 0 ? vi::garage::Build{} : garage_.builds[static_cast<std::size_t>(index)];
        std::snprintf(garage_name_,sizeof(garage_name_),"%s",garage_draft_.name.c_str());
        std::snprintf(garage_plate_,sizeof(garage_plate_),"%s",garage_draft_.plate.c_str());
        std::snprintf(garage_notes_,sizeof(garage_notes_),"%s",garage_draft_.notes.c_str());
        garage_status_ = "";
    };
    auto commit = [&](vi::garage::Collection next) {
        if (!vi::garage::save(assets_.parent_path()/"vi-garage.cfg",next)) {
            garage_status_ = "Save failed; existing records retained."; return false;
        }
        garage_ = std::move(next); return true;
    };
    panels("garage_panels", [&] {
        section("Garage library");
        if (ImGui::Button("New build",{-1,0})) load_draft(-1);
        ImGui::SetNextItemWidth(-1);
        ImGui::InputTextWithHint("##garage_search","Search saved builds",garage_search_,sizeof(garage_search_));
        ImGui::TextDisabled("%zu / %zu saved",garage_.builds.size(),vi::garage::Collection::limit);
        if (ImGui::BeginChild("garage_list",{0,200},ImGuiChildFlags_Borders)) {
            for (std::size_t i=0;i<garage_.builds.size();++i) {
                const auto& b=garage_.builds[i];
                const auto* model=find_vehicle_model(b.model);
                if (!ui::contains(b.name,garage_search_) && !(model && ui::contains(model->name,garage_search_))) continue;
                ImGui::PushID(static_cast<int>(i));
                if (ImGui::Selectable(b.name.c_str(),garage_selected_==static_cast<int>(i))) load_draft(static_cast<int>(i));
                if (model) ImGui::TextDisabled("%s",model->name);
                ImGui::PopID();
            }
        }
        ImGui::EndChild();
        const bool saved_model_valid = garage_selected_ >= 0 &&
            static_cast<std::size_t>(garage_selected_) < garage_.builds.size() &&
            find_vehicle_model(garage_.builds[static_cast<std::size_t>(garage_selected_)].model);
        ImGui::BeginDisabled(!saved_model_valid);
        if (ImGui::Button("Open saved model in spawner", {-1,0})) {
            const auto key = garage_.builds[static_cast<std::size_t>(garage_selected_)].model;
            std::snprintf(vehicle_model_,sizeof(vehicle_model_),"%016llX",static_cast<unsigned long long>(key));
            vehicle_group_filter_ = 0;
            vehicle_filter_.Clear();
            vehicle_group_ = 0;
        }
        ImGui::EndDisabled();
        ImGui::BeginDisabled(!saved_model_valid || !ui::garage_spawn_ready(s));
        if (ImGui::Button("Spawn saved model", {-1,32})) {
            const auto key = garage_.builds[static_cast<std::size_t>(garage_selected_)].model;
            vehicle_request_status_ = ui::spawn_saved_model(*game_, key, warp_spawn_, ground_spawn_)
                ? "Saved model spawn queued" : "Saved model spawn rejected";
        }
        ImGui::EndDisabled();
        note("Uses existing spawn settings. Exit your vehicle before spawning.");
        ImGui::BeginDisabled(garage_selected_<0);
        if (ImGui::Button("Delete selected build",{-1,0})) ImGui::OpenPopup("Delete build?");
        ImGui::EndDisabled();
        if (ImGui::BeginPopupModal("Delete build?",nullptr,ImGuiWindowFlags_AlwaysAutoResize)) {
            ImGui::TextUnformatted("Delete this saved design?");
            if (ImGui::Button("Delete")) {
                auto next=garage_;
                if (garage_selected_>=0 && next.erase(static_cast<std::size_t>(garage_selected_)) && commit(std::move(next))) {
                    load_draft(-1); garage_status_="Build deleted.";
                }
                ImGui::CloseCurrentPopup();
            }
            ImGui::SameLine(); if (ImGui::Button("Cancel")) ImGui::CloseCurrentPopup();
            ImGui::EndPopup();
        }
    }, [&] {
        section(garage_selected_<0 ? "New build" : "Edit build");
        ImGui::SetNextItemWidth(-1);
        ImGui::InputTextWithHint("##garage_name","Build name",garage_name_,sizeof(garage_name_));
        const auto* model=find_vehicle_model(garage_draft_.model);
        ImGui::SetNextItemWidth(-1);
        if (ImGui::BeginCombo("##garage_model",model ? model->name : "Choose model")) {
            for (const auto& entry:vehicle_catalog) {
                if (ImGui::Selectable(entry.name,entry.key==garage_draft_.model)) garage_draft_.model=entry.key;
            }
            ImGui::EndCombo();
        }
        ImGui::ColorEdit3("Primary",garage_draft_.primary.data());
        ImGui::ColorEdit3("Secondary",garage_draft_.secondary.data());
        ImGui::ColorEdit3("Neon",garage_draft_.neon.data());
        ImGui::SetNextItemWidth(-1);
        ImGui::InputTextWithHint("##garage_plate","Plate text",garage_plate_,sizeof(garage_plate_));
        ImGui::SetNextItemWidth(-1);
        ImGui::InputTextWithHint("##garage_notes","Design notes",garage_notes_,sizeof(garage_notes_));
        if (ImGui::Button("Save build",{-1,32})) {
            auto b=garage_draft_; b.name=garage_name_; b.plate=garage_plate_; b.notes=garage_notes_;
            auto next=garage_;
            if (!next.put(b,garage_selected_)) garage_status_="Choose a model and unique name; check profile limits.";
            else if (commit(std::move(next))) {
                if (garage_selected_<0) garage_selected_=static_cast<int>(garage_.builds.size())-1;
                load_draft(garage_selected_); garage_status_="Build saved locally.";
            }
        }
    });
    if (*garage_status_) note(garage_status_);
    section("Action status");
    ImGui::TextWrapped("%s%s%s", vehicle_request_status_, *vehicle_request_status_ ? " | " : "", s.vehicle_status);
}

void Dashboard::draw_saved_locations() {
    section("Saved locations","Store up to 64 named positions. Opening a bookmark fills the existing teleport form without submitting an action.");
    ImGui::SetNextItemWidth(-1);
    ImGui::InputTextWithHint("##location_search","Search saved locations",location_search_,sizeof(location_search_));
    ImGui::Checkbox("Favourites only",&location_only_favourites_);
    if(ImGui::BeginChild("saved_locations",{0,150},ImGuiChildFlags_Borders)) {
        for(std::size_t i=0;i<prefs_.locations.size();++i) {
            const auto& l=prefs_.locations[i];
            if((location_only_favourites_&&!l.favourite)||!ui::contains(l.name,location_search_)) continue;
            ImGui::PushID(static_cast<int>(i));
            const auto label=(l.favourite?std::string("* "):std::string{})+l.name;
            if(ImGui::Selectable(label.c_str(),location_edit_==int(i))) {
                location_edit_=int(i); location_draft_=l.position; location_favourite_=l.favourite; location_verified_=true;
                std::snprintf(location_name_,sizeof(location_name_),"%s",l.name.c_str());
            }
            ImGui::PopID();
        }
    }
    ImGui::EndChild();
    if(ImGui::Button("New bookmark")) {location_edit_=-1;location_name_[0]=0;location_draft_={};location_favourite_=false;location_verified_=false;}
    if(game_) {
        const auto s=game_->snapshot();
        const bool mover=game_->identity().target==GameTarget::GtaVI&&s.teleport_position_valid;
        const std::array<float,3> pos{mover?s.teleport_x:s.x,mover?s.teleport_y:s.y,mover?s.teleport_z:s.z};
        ImGui::BeginDisabled(!s.player_valid||s.sample_age_ms>500||!valid_bookmark(pos));
        if(ImGui::Button("Use current position")) {location_draft_=pos;location_verified_=true;}
        ImGui::EndDisabled();
    }
    if(bookmark_valid_ && ImGui::Button("Use previous saved location")) {
        std::copy(std::begin(bookmark_),std::end(bookmark_),location_draft_.begin()); location_verified_=false;
    }
    ImGui::InputText("Name",location_name_,sizeof(location_name_));
    if(ImGui::InputFloat3("Coordinates",location_draft_.data(),"%.2f")) location_verified_=false;
    ImGui::Checkbox("Favourite",&location_favourite_);
    ImGui::Checkbox("I have verified the coordinates",&location_verified_);
    NamedLocation draft{location_name_,location_draft_,location_favourite_};
    ImGui::BeginDisabled(!location_verified_||!valid_location(draft));
    if(ImGui::Button(location_edit_<0?"Save bookmark":"Update bookmark",{-1,0})) {
        if(put_location(prefs_.locations,draft,location_edit_)) {
            if(location_edit_<0) location_edit_=int(prefs_.locations.size())-1;
            store_preferences();location_status_="Bookmark saved.";
        } else location_status_="Duplicate name, invalid bookmark or collection full.";
    }
    if(ImGui::Button("Open teleport with these coordinates",{-1,0})) {
        std::copy(location_draft_.begin(),location_draft_.end(),teleport_); page_=1;player_group_=0;player_tab_=2;teleport_view_=ui::TeleportCoordinates;
    }
    ImGui::EndDisabled();
    if(location_edit_>=0 && std::size_t(location_edit_)<prefs_.locations.size()) {
        if(ImGui::Button("Delete bookmark")) ImGui::OpenPopup("Confirm bookmark deletion");
        if(ImGui::BeginPopup("Confirm bookmark deletion")) {
            if(ImGui::Button("Confirm delete")) {
                prefs_.locations.erase(prefs_.locations.begin()+location_edit_);location_edit_=-1;location_name_[0]=0;location_draft_={};location_verified_=false;
                store_preferences();ImGui::CloseCurrentPopup();location_status_="Bookmark deleted.";
            }
            ImGui::SameLine();if(ImGui::Button("Cancel")) ImGui::CloseCurrentPopup();
            ImGui::EndPopup();
        }
    }
    if(*location_status_) note(location_status_);
}

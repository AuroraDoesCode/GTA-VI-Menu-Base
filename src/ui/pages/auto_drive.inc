void Dashboard::draw_auto_drive() {
    section("Auto Drive", "Let the game AI drive your current road vehicle in Story Mode.");
    const auto s=game_->snapshot();
    const auto d=game_->auto_drive_status();
    const char* modes[]={"Cruise around", "Map waypoint", "Coordinates / saved location"};
    ImGui::Combo("Destination", &auto_drive_mode_, modes, 3);
    ImGui::Combo("Driving style", &auto_drive_style_, auto_drive::styles, 4);
    ImGui::SliderFloat("Speed (km/h)", &vehicle_cruise_speed_,30.f,200.f,"%.0f");
    if(auto_drive_mode_==2){
        ImGui::InputFloat3("Destination XYZ",auto_drive_coords_.data(),"%.2f");
        if(ImGui::BeginCombo("Saved locations","Choose a bookmark")){
            for(std::size_t i=0;i<prefs_.locations.size();++i){const auto& l=prefs_.locations[i];ImGui::PushID(static_cast<int>(i));
                if(ImGui::Selectable(l.name.c_str()))auto_drive_coords_=l.position;
                ImGui::PopID();}
            ImGui::EndCombo();
        }
    }
    const bool supported=auto_drive_mode_==0?d.caps.cruise:auto_drive_mode_==1?d.caps.waypoint:d.caps.destination;
    auto_drive::Request r{true,static_cast<auto_drive::Mode>(auto_drive_mode_),static_cast<auto_drive::Style>(auto_drive_style_),vehicle_cruise_speed_,auto_drive_coords_};
    ImGui::BeginDisabled(!supported||!s.vehicle_valid||d.pending||!auto_drive::valid(r));
    if(ImGui::Button(d.active?"Update Auto Drive":"Start Auto Drive",{-1,36}))auto_drive_request_status_=game_->request_auto_drive(r)?"Drive request queued":"Drive request refused";
    ImGui::EndDisabled();
    ImGui::BeginDisabled(!d.active&&!d.pending);
    if(ImGui::Button("Stop Auto Drive",{-1,0}))auto_drive_request_status_=game_->request_auto_drive({false})?"Stop requested":"Stop request refused";
    ImGui::EndDisabled();
    status_line(d.message,d.active);
    if(d.active&&d.mode!=auto_drive::Mode::Cruise)ImGui::Text("Remaining distance: %.0f m",d.remaining);
    if(d.pending)note("Waiting for a validated game tick.");
    if(!supported)note("Selected mode is unavailable on the current native provider.");
    if(*auto_drive_request_status_)note(auto_drive_request_status_);
    note("Driver seat only. Use normal driving controls to take over; stop before unloading Aurora.");
}

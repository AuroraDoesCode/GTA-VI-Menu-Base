void Dashboard::draw_vehicles(const GameSnapshot& s, ImU32 accent) {
    auto submit = [&](VehicleAction a) {
        vehicle_request_status_ =
            game_->request_vehicle_action(a) ? "Vehicle request queued" : "Vehicle request rejected";
        if (std::string_view(vehicle_request_status_) == "Vehicle request rejected") notices().push("Vehicle request refused", NoticeTone::Warning);
    };
    const char* ready_status = s.vehicle_controls && s.player_valid
        ? (s.vehicle_valid ? "Current vehicle available" : (vehicle_group_ == 0 ? "On foot | Select a vehicle to spawn" : "On foot | Enter a vehicle to modify it"))
        : s.vehicle_status;
    status_line(ready_status, s.vehicle_controls);
    char speed[32] = "--", model[96] = "--";
    if (s.player_valid && !s.in_vehicle) {
        std::snprintf(speed,sizeof(speed),"On foot");
        std::snprintf(model,sizeof(model),"No vehicle");
    }
    if (s.vehicle_valid) {
        std::snprintf(speed, sizeof(speed), "%.1f km/h", s.vehicle_speed * 3.6f);
        const auto* current = find_vehicle_model(s.vehicle_model);
        if (current) std::snprintf(model, sizeof(model), "%s", current->name);
        else std::snprintf(model, sizeof(model), "%016llX", static_cast<unsigned long long>(s.vehicle_model));
    }
    metric_pair("CURRENT SPEED", speed, "CURRENT MODEL", model, accent);
    if(game_&&game_->identity().target==GameTarget::GtaVI&&s.in_vehicle){
        ImGui::BeginDisabled(!s.teleport_vehicle_available||s.teleport_busy);
        if(ImGui::Button("Open vehicle teleport")){page_=1;player_group_=0;player_tab_=2;teleport_view_=ui::TeleportCoordinates;}
        ImGui::EndDisabled();
    }
    {
        const bool enhanced = game_ && is_gta_v(game_->identity().target);
        const bool vi = game_ && game_->identity().target==GameTarget::GtaVI;
        const char* groups[] = {"Spawner", "Current vehicle", "Performance", "Garage", "Journey", "Auto Drive", "Customisation"};
        if (!enhanced && !vi && vehicle_group_ >= 6) vehicle_group_=0;
        if(vi&&vehicle_group_==1&&vehicle_tab_==2){vehicle_group_=6;vehicle_tab_=0;vehicle_custom_tab_=0;}
        tab_row("vehicle_group", groups, (enhanced||vi) ? 7 : 6, vehicle_group_);
        if (vehicle_group_==6 && enhanced) {draw_enhanced_customization(s);return;}
        if (vehicle_group_==6 && vi) {
            const char* custom_tabs[]={"Factory underglow","Parts reference","Custom underglow","Mod shop"};
            tab_row("vi_custom_tabs",custom_tabs,4,vehicle_custom_tab_);
            if(vehicle_custom_tab_==3){draw_vi_mod_shop(s);return;}
            if(vehicle_custom_tab_==1){draw_asset_catalogue(20);return;}
            if(vehicle_custom_tab_==2){
                const auto live=game_->custom_underglow_status();
                status_line(live.message,live.active&&live.lights>0);
                ImGui::Text("Lights submitted: %u / %u",live.lights,live.requested_lights);
                if(ImGui::CollapsingHeader("Frame coverage##underglow")){
                    const auto& c=live.cadence;
                    ImGui::Text("Submitted frames: %llu | skipped: %llu",static_cast<unsigned long long>(c.submitted),static_cast<unsigned long long>(c.skipped));
                    ImGui::Text("Max gap: %llu ms | duplicate callbacks: %llu",static_cast<unsigned long long>(c.max_gap_ms),static_cast<unsigned long long>(c.duplicates));
                    ImGui::Text("Paused callbacks: %llu | other script callbacks: %llu",static_cast<unsigned long long>(c.paused),static_cast<unsigned long long>(c.wrong_thread));
                }
                if(ImGui::Button("Original 8-light settings")){
                    custom_underglow_draft_.density=custom_underglow::Density::Sparse;
                    custom_underglow_draft_.intensity=8.f;custom_underglow_draft_.radius=2.f;
                    custom_underglow_draft_.height=.25f;custom_underglow_draft_.width_scale=1.f;custom_underglow_draft_.length_scale=1.f;
                    custom_underglow_effect_=0;std::fill_n(custom_underglow_channels_,4,true);
                }
                panels("custom_underglow_panels",[&]{
                    section("Lighting");
                    ImGui::ColorEdit3("RGB##custom",custom_underglow_rgb_,ImGuiColorEditFlags_DisplayRGB);
                    constexpr float presets[][3]={{1,1,1},{1,0,0},{0,.35f,1},{0,1,.2f},{.65f,.2f,.9f},{1,.2f,.65f},{1,.7f,0},{0,1,1}};
                    for(int j=0;j<8;++j){if(j%4)ImGui::SameLine();ImGui::PushID(j);
                        if(ImGui::ColorButton("##custom_preset",ImVec4(presets[j][0],presets[j][1],presets[j][2],1),0,ImVec2(26,26)))std::copy_n(presets[j],3,custom_underglow_rgb_);
                        ImGui::PopID();}
                    ImGui::SliderFloat("Brightness",&custom_underglow_draft_.intensity,.1f,1000.f,"%.1f",ImGuiSliderFlags_Logarithmic);
                    ImGui::SliderFloat("Light radius",&custom_underglow_draft_.radius,.25f,30.f,"%.2f m");
                    const char* effects[]={"Static","Rainbow","Pulse","Breathing"};
                    ImGui::Combo("Effect",&custom_underglow_effect_,effects,4);
                    ImGui::SliderFloat("Effect speed",&custom_underglow_draft_.speed,.1f,5.f,"%.1f");
                },[&]{
                    section("Placement");
                    const char* density_names[]={"Sparse (8)","Smooth (28)","Dense (40)"};
                    int density=static_cast<int>(custom_underglow_draft_.density);
                    if(ImGui::Combo("Light density",&density,density_names,3))custom_underglow_draft_.density=static_cast<custom_underglow::Density>(density);
                    const char* channels[]={"Left##custom","Right##custom","Front##custom","Rear##custom"};
                    for(unsigned j=0;j<4;++j){if(j%2)ImGui::SameLine();ImGui::Checkbox(channels[j],&custom_underglow_channels_[j]);}
                    ImGui::SliderFloat("Height above base",&custom_underglow_draft_.height,.05f,1.5f,"%.2f m");
                    ImGui::SliderFloat("Width scale",&custom_underglow_draft_.width_scale,.4f,2.f,"%.2f");
                    ImGui::SliderFloat("Length scale",&custom_underglow_draft_.length_scale,.4f,2.f,"%.2f");
                    note(live.measured_dimensions?"Using model dimensions.":"Default car placement until valid dimensions are read.");
                });
                auto draft=custom_underglow_draft_;draft.mask=0;
                for(unsigned j=0;j<4;++j)if(custom_underglow_channels_[j])draft.mask|=1u<<j;
                for(unsigned j=0;j<3;++j)draft.rgb[j]=static_cast<std::uint8_t>(std::lround(std::clamp(custom_underglow_rgb_[j],0.f,1.f)*255.f));
                draft.effect=static_cast<custom_underglow::Effect>(custom_underglow_effect_);
                ImGui::Text("Selected layout: %u lights",custom_underglow::light_count(draft.density,draft.mask));
                if(draft.density==custom_underglow::Density::Dense||draft.radius>15.f||draft.intensity>500.f)note("High lighting load; reduce density, radius or brightness if performance drops.");
                ImGui::BeginDisabled(!live.available||!s.vehicle_valid||s.sample_age_ms>500||s.teleport_busy||!draft.mask);
                if(ImGui::Button(live.active?"Apply custom settings":"Enable custom underglow",{-1,32}))custom_underglow_request_=game_->request_custom_underglow(true,draft)?"Custom underglow request accepted":"Custom underglow request rejected";
                ImGui::EndDisabled();
                bool carry=s.vehicle_custom_neon_follow;
                if(ImGui::Checkbox("Carry custom underglow to next vehicle",&carry))game_->set_custom_neon_follow(carry);
                ImGui::BeginDisabled(!live.active&&!s.vehicle_custom_neon_armed);
                if(ImGui::Button("Disable custom underglow",{-1,0})){game_->request_custom_underglow(false,{});custom_underglow_request_="Custom underglow disabled";}
                ImGui::EndDisabled();
                if(*custom_underglow_request_)note(custom_underglow_request_);
                note("Transient world lights, not factory neon components. Pauses on exit and follows the selected setting. Visual illumination is not read back.");
                return;
            }
        }
        if (vehicle_group_==5) {draw_auto_drive();return;}
        if (vehicle_group_ == 4) { draw_journey(); return; }
        if (vehicle_group_ == 3) { draw_garage(s); return; }
        if (vehicle_group_ == 1) {
            const char* tabs[] = {"Health & protection", "Doors, lights & engine", "Neon"};
            tab_row("vehicle_tabs", tabs, vi ? 2 : 3, vehicle_tab_);
        }
        if (vehicle_group_ == 0) {
            const auto spawn_key = native::parse_model(vehicle_model_);
            const char* selected_name = nullptr;
            for (const auto& m : vehicle_catalog)
                if (m.key == spawn_key) {
                    selected_name = m.name;
                    break;
                }
            panels(
                "spawner_panels",
                [&] {
                    section("Spawn vehicle");
                    ImGui::TextWrapped("Selected: %s",
                                       selected_name
                                           ? selected_name
                                           : (spawn_key ? vehicle_model_ : "Choose a vehicle from the catalog"));
                    if (selected_name) {
                        const auto* model = find_vehicle_model(spawn_key);
                        if (model) ImGui::TextDisabled("Class: %s", vehicle_class_name(model->category));
                    }
                    ImGui::BeginDisabled(!find_vehicle_model(spawn_key));
                    const bool favourite = has_model(favourite_models_, spawn_key);
                    if (ImGui::Button(favourite ? "Remove favourite" : "Add to favourites", {-1, 0})) {
                        toggle_favourite(favourite_models_, spawn_key);
                        store_preferences();
                    }
                    ImGui::EndDisabled();
                    ImGui::BeginDisabled(!last_spawned_model_);
                    if (ImGui::Button("Select last spawned", {-1, 0}))
                        std::snprintf(vehicle_model_, sizeof(vehicle_model_), "%016llX",
                                      static_cast<unsigned long long>(last_spawned_model_));
                    ImGui::EndDisabled();
                    if (ImGui::Checkbox("Enter driver seat", &warp_spawn_)) { prefs_.spawn_warp=warp_spawn_; store_preferences(); }
                    if (ImGui::Checkbox("Settle onto ground", &ground_spawn_)) { prefs_.spawn_ground=ground_spawn_; store_preferences(); }
                    ImGui::BeginDisabled(!s.vehicle_valid || !s.vehicle_model);
                    if (ImGui::Button("Select current vehicle model",{-1,0}))
                        std::snprintf(vehicle_model_,sizeof(vehicle_model_),"%016llX",static_cast<unsigned long long>(s.vehicle_model));
                    ImGui::EndDisabled();
                    if(s.in_vehicle)note("Exit vehicle to spawn a replacement.");
                    ImGui::BeginDisabled(!s.spawn_available || s.spawn_busy || s.in_vehicle || !spawn_key);
                    if (ImGui::Button("Spawn selected vehicle", {-1, 36}))
                        submit({VehicleKind::Spawn, warp_spawn_, 0, spawn_key, ground_spawn_});
                    ImGui::EndDisabled();
                    if (s.spawn_busy)
                        note("Spawn pending; duplicate requests blocked.");
                    else if (!s.in_vehicle && spawn_key)
                        note("Spawns about 8 m ahead.");
                    ImGui::BeginDisabled(!s.spawn_available || s.spawn_busy || s.in_vehicle || !last_spawned_model_);
                    if (ImGui::Button("Respawn last vehicle", {-1, 0}))
                        submit({VehicleKind::Spawn, warp_spawn_, 0, last_spawned_model_, ground_spawn_});
                    ImGui::EndDisabled();
                    if(ImGui::CollapsingHeader("Spawn options")) {
                    toggle_row("no_key_spawn", "No Key Needed", "Unlock spawned vehicles and clear both immobilizer flags",
                               s.vehicle_no_key_on_spawn, s.vehicle_no_key_available,
                               [&](bool v) { submit({VehicleKind::NoKeyOnSpawn, v}); });
                    toggle_row("no_tracker_spawn", "Remove trackers", "Repeatedly request tracker removal after each spawn; the game may refuse",
                               s.vehicle_no_tracker_on_spawn, s.vehicle_tracker_available,
                               [&](bool v) { submit({VehicleKind::NoTrackerOnSpawn, v}); });
                    }
                    if (ImGui::CollapsingHeader("Advanced model key")) {
                        ImGui::SetNextItemWidth(-1);
                        ImGui::InputTextWithHint("##model_key", "64-bit hexadecimal model key",
                                                 vehicle_model_, sizeof(vehicle_model_));
                        ImGui::BeginDisabled(!s.vehicle_valid);
                        if (ImGui::Button("Use current model key", {-1, 0}))
                            std::snprintf(vehicle_model_, sizeof(vehicle_model_), "%016llX",
                                          static_cast<unsigned long long>(s.vehicle_model));
                        ImGui::EndDisabled();
                        if (s.spawned_model)
                            ImGui::Text("Last verified spawn: %016llX",
                                        static_cast<unsigned long long>(s.spawned_model));
                    }
                },
                [&] {
                    section("Vehicle catalogue");

                    const char* groups[vehicle_filter_count] = {"All classes", "Favourites", "Recent spawns"};
                    for (std::size_t i = 0; i < std::size(vehicle_class_names); ++i)
                        groups[i + 3] = vehicle_class_names[i];
                    ImGui::SetNextItemWidth(-1);
                    ImGui::Combo("##vehicle_class", &vehicle_group_filter_, groups, vehicle_filter_count);
                    ImGui::SetNextItemWidth(-1);
                    if (ImGui::InputTextWithHint("##model_search", "Search by name or model key",
                                                 vehicle_filter_.InputBuf,
                                                 IM_ARRAYSIZE(vehicle_filter_.InputBuf)))
                        vehicle_filter_.Build();
                    auto matches = [&](const VehicleModel& m, const char* k) {
                        const std::string searchable = std::string(m.name) + " " + k;
                        return vehicle_in_filter(m, vehicle_group_filter_, favourite_models_, recent_models_) &&
                               vehicle_filter_.PassFilter(searchable.c_str());
                    };
                    const auto ordered = ordered_vehicle_catalog(vehicle_group_filter_, recent_models_);
                    int count = 0;
                    for (const auto* entry : ordered) {
                        const auto& m = *entry;
                        char k[24];
                        std::snprintf(k, sizeof(k), "%016llX", static_cast<unsigned long long>(m.key));
                        if (matches(m, k))
                            ++count;
                    }
                    ImGui::TextDisabled("%s | %d matching vehicles", groups[vehicle_group_filter_], count);
                    if (ImGui::BeginChild("vehicle_models", {0, std::clamp(ImGui::GetContentRegionAvail().y - 76.f, 130.f, 260.f)}, ImGuiChildFlags_Borders)) {
                        if (!count) note("No matching vehicles.");
                        int i = 0;
                        for (const auto* entry : ordered) {
                            const auto& m = *entry;
                            ++i;
                            char k[24];
                            std::snprintf(k, sizeof(k), "%016llX", static_cast<unsigned long long>(m.key));
                            if (!matches(m, k))
                                continue;
                            ImGui::PushID(i);
                            const std::string label = std::string(m.name) +
                                (has_model(favourite_models_, m.key) ? "  [Favourite]" : "");
                            if (ImGui::Selectable(label.c_str(), spawn_key == m.key, ImGuiSelectableFlags_None,
                                                  {0, 24}))
                                std::snprintf(vehicle_model_, sizeof(vehicle_model_), "%s", k);
                            if (ImGui::IsItemHovered())
                                ImGui::SetTooltip("%s | %s", vehicle_class_name(m.category), k);
                            ImGui::PopID();
                        }
                    }
                    ImGui::EndChild();
                });
        } else if (vehicle_group_ == 1 && vehicle_tab_ == 0) {
            panels(
                "maintenance_panels",
                [&] {
                    section("Health & repair");
                    if (s.vehicle_valid)
                        ImGui::Text("Engine: %.2f | Body: %.2f (native units)", s.engine_health,
                                    s.body_health);
                    else
                        note("Enter a vehicle to modify it.");
                    ImGui::BeginDisabled(!s.vehicle_valid || !s.vehicle_controls);
                    pair_buttons(
                        "repair", "Repair vehicle", "Wash vehicle", [&] { submit({VehicleKind::Repair}); },
                        [&] { submit({VehicleKind::Wash}); });
                    ImGui::BeginDisabled(!ui::maintenance_ready(s, ui::Maintenance::Service));
                    if (ImGui::Button("Repair & wash", {-1, 0}))
                        vehicle_request_status_ = ui::maintenance_message(
                            ui::request_maintenance(*game_, s, ui::Maintenance::Service));
                    ImGui::EndDisabled();
                    ImGui::BeginDisabled(!ui::maintenance_ready(s, ui::Maintenance::ServiceWithFuel));
                    if (ImGui::Button("Full service (repair, wash, refuel)", {-1, 0}))
                        vehicle_request_status_ = ui::maintenance_message(
                            ui::request_maintenance(*game_, s, ui::Maintenance::ServiceWithFuel));
                    ImGui::EndDisabled();
                    note("Service requests are queued separately and may be partially accepted.");
                    ImGui::EndDisabled();
                    toggle_row("auto_repair", "Auto repair", "Current vehicle only; stops when leaving or switching", repair_toggle_.selected,
                               (s.vehicle_valid && s.vehicle_controls) || repair_toggle_.explicit_choice,
                               [&](bool v) { repair_toggle_.select(v); });
                    if (repair_toggle_.pending()) note("Auto repair selection retained; awaiting gameplay/readback.");
                    ImGui::BeginDisabled(!s.vehicle_valid || !s.vehicle_controls);
                    pair_buttons(
                        "body", "Set on wheels", "Close doors", [&] { submit({VehicleKind::Ground}); },
                        [&] { submit({VehicleKind::CloseDoors}); });
                    ImGui::EndDisabled();
                    section("Recovery & tyres");
                    ImGui::BeginDisabled(!s.vehicle_valid || !s.vehicle_flip_available);
                    if (ImGui::Button("Flip vehicle upright", {-1, 0}))
                        submit({VehicleKind::FlipUpright});
                    ImGui::EndDisabled();
                    ImGui::BeginDisabled(!s.vehicle_valid || !s.vehicle_tyres_available);
                    if (ImGui::Button("Fix all tyres", {-1, 0}))
                        submit({VehicleKind::FixTyres});
                    ImGui::EndDisabled();
                },
                [&] {
                    section("Vehicle protection");
                    ImGui::BeginDisabled(!s.vehicle_valid || !s.vehicle_controls);
                    pair_buttons(
                        "protection", "Enable protection", "Disable protection",
                        [&] { submit({VehicleKind::Protection, true}); },
                        [&] { protection_toggle_.select(false); submit({VehicleKind::Protection, false}); });
                    ImGui::EndDisabled();
                    toggle_row("auto_protect", "Auto protection", "Current vehicle only; does not carry to the next car", protection_toggle_.selected,
                               (s.vehicle_valid && s.vehicle_controls) || protection_toggle_.explicit_choice, [&](bool v) { protection_toggle_.select(v); });
                    if (protection_toggle_.pending()) note("Auto protection selection retained; awaiting gameplay/readback.");
                    section("Ownership");
                    ImGui::BeginDisabled(!s.vehicle_valid || !s.vehicle_ownership_available);
                    if (ImGui::Button("Take ownership", {-1, 0}))
                        submit({VehicleKind::MarkOwned});
                    ImGui::EndDisabled();
                    note("Marks this vehicle as owned and not stolen. Sale eligibility is not verified.");
                    if (vi) {
                        ImGui::BeginDisabled(!s.vehicle_valid || !s.vehicle_ownership_available ||
                                             !s.vehicle_tracker_available || s.vehicle_tracker_working);
                        if (ImGui::Button("Take ownership + remove tracker", {-1, 0}))
                            submit({VehicleKind::MarkOwnedRemoveTracker});
                        ImGui::EndDisabled();
                        if (s.vehicle_valid) {
                            ImGui::Text("Tracker: %s%s", s.vehicle_tracker_state == 1 ? "Fitted" :
                                s.vehicle_tracker_state == 0 ? "None detected in slot" : "Unknown",
                                s.vehicle_tracker_working ? " (checking...)" : "");
                            if (s.vehicle_tracker_status && *s.vehicle_tracker_status)
                                note(s.vehicle_tracker_status);
                        }
                    }
                });
        } else if (vehicle_group_ == 1 && vehicle_tab_ == 1) {
            const bool ready = s.vehicle_valid && s.vehicle_controls;
            panels(
                "utility_panels",
                [&] {
                    section("Engine & lighting");
                    ImGui::BeginDisabled(!ready);
                    pair_buttons(
                        "engine", "Engine on", "Engine off", [&] { submit({VehicleKind::Engine, true}); },
                        [&] { submit({VehicleKind::Engine, false}); });
                    ImGui::SetNextItemWidth(-1);
                    ImGui::Combo("##lights", &vehicle_lights_, "Normal\0Off\0On\0Mode 3\0");
                    if (ImGui::Button("Apply lights", {-1, 0}))
                        submit({VehicleKind::Lights, false, static_cast<float>(vehicle_lights_)});
                    ImGui::EndDisabled();
                    ImGui::BeginDisabled(!ready || !s.vehicle_engine_restore_available);
                    if (ImGui::Button("Restore engine health", {-1, 0}))
                        submit({VehicleKind::RestoreEngine});
                    ImGui::EndDisabled();
                    section("Fuel");
                    ImGui::BeginDisabled(!ready || !s.vehicle_fuel_available);
                    if (ImGui::Button("Refuel", {-1, 0}))
                        submit({VehicleKind::Refuel});
                    ImGui::EndDisabled();
                    toggle_row("infinite_fuel", "Infinite fuel", "Current vehicle only; restore normal use when disabled or leaving",
                               fuel_toggle_.selected, (ready && s.vehicle_fuel_available) || fuel_toggle_.explicit_choice,
                               [&](bool v) { fuel_toggle_.select(v); });
                    if (fuel_toggle_.pending()) note("Infinite fuel selection retained; awaiting gameplay/readback.");
                    ImGui::BeginDisabled(!ready);
                    section("Appearance");
                    stepper("dirt", "Dirt level", dirt_, 0, 1, .1f, "%.2f");
                    if (ImGui::Button("Apply dirt level", {-1, 0}))
                        submit({VehicleKind::Dirt, false, dirt_});
                    ImGui::EndDisabled();

                },
                [&] {
                    section("Door locks");
                    ImGui::BeginDisabled(!ready || !s.vehicle_lock_available);
                    pair_buttons("locks", "Lock vehicle", "Unlock vehicle",
                        [&] { submit({VehicleKind::DoorLock, true}); },
                        [&] { submit({VehicleKind::DoorLock, false}); });
                    ImGui::EndDisabled();
                    section("Keys & trackers");
                    ImGui::BeginDisabled(!ready || !s.vehicle_no_key_available);
                    if (ImGui::Button("Unlock (No Key Needed)", {-1, 0}))
                        submit({VehicleKind::UnlockNoKey});
                    ImGui::EndDisabled();
                    ImGui::BeginDisabled(!ready || !s.vehicle_tracker_available || (vi && s.vehicle_tracker_working));
                    if (ImGui::Button("Remove tracker", {-1, 0}))
                        submit({VehicleKind::RemoveTracker});
                    ImGui::EndDisabled();
                    if (vi && s.vehicle_valid) {
                        ImGui::Text("Tracker: %s%s", s.vehicle_tracker_state == 1 ? "Fitted" :
                            s.vehicle_tracker_state == 0 ? "None detected in slot" : "Unknown",
                            s.vehicle_tracker_working ? " (checking...)" : "");
                        if (s.vehicle_tracker_state == 1)
                            ImGui::Text("Tracker item: %08X", s.vehicle_tracker_item);
                        note("Direct part removal only. Stay in this vehicle while it checks.");
                        if (s.vehicle_tracker_status && *s.vehicle_tracker_status)
                            note(s.vehicle_tracker_status);
                    }
                    if(ImGui::CollapsingHeader("Factory variants")) {
                    ImGui::BeginDisabled(!ready || !s.vehicle_presets_available);
                    pair_buttons("vehicle_presets", "Next factory preset", "Previous preset",
                        [&] { submit({VehicleKind::PresetNext}); },
                        [&] { submit({VehicleKind::PresetPrevious}); });
                    if(ImGui::Button("Read factory variants",{-1,0}))submit({VehicleKind::InspectPresets});
                    const auto variants=game_->vehicle_variants();
                    if(variants.valid){
                        char label[32]{};std::snprintf(label,sizeof(label),"%08X",selected_factory_preset_);
                        if(ImGui::BeginCombo("Factory variant",selected_factory_preset_?label:"Select variant hash")){
                            for(std::size_t i=0;i<variants.count;++i){const auto hash=variants.hashes[i];std::snprintf(label,sizeof(label),"%08X",hash);if(ImGui::Selectable(label,selected_factory_preset_==hash))selected_factory_preset_=hash;}
                            ImGui::EndCombo();
                        }
                        const bool selected=std::find(variants.hashes.begin(),variants.hashes.begin()+variants.count,selected_factory_preset_)!=variants.hashes.begin()+variants.count;
                        ImGui::BeginDisabled(!selected);
                        if(ImGui::Button("Apply selected variant",{-1,0})){VehicleAction a{VehicleKind::PresetSelect};a.model=selected_factory_preset_;submit(a);}
                        ImGui::EndDisabled();
                    }
                    ImGui::EndDisabled();
                    if (ready && s.vehicle_presets_available)note("Changes trim, livery and vehicle kit.");
                    }
                    section("Doors");
                    ImGui::BeginDisabled(!ready || !s.vehicle_doors_available);
                    ImGui::SetNextItemWidth(-1);
                    ImGui::Combo("##door", &vehicle_door_,
                                 "Front left (0)\0Front right (1)\0Rear left (2)\0Rear right (3)\0Hood "
                                 "(4)\0Trunk (5)\0");
                    pair_buttons(
                        "door", "Open selected door", "Close selected door",
                        [&] { submit({VehicleKind::Door, true, static_cast<float>(vehicle_door_)}); },
                        [&] { submit({VehicleKind::Door, false, static_cast<float>(vehicle_door_)}); });
                    if (ImGui::Button("Open all doors", {-1, 0}))
                        submit({VehicleKind::OpenAllDoors});
                    ImGui::EndDisabled();

                });
        } else if (vehicle_group_ == 6 || (vehicle_group_ == 1 && vehicle_tab_ == 2)) {
            const bool ready=s.vehicle_valid&&s.vehicle_controls&&!s.teleport_busy;
            if(!s.vehicle_valid||s.vehicle_low!=vehicle_neon_owner_low_||s.vehicle_high!=vehicle_neon_owner_high_){
                vehicle_neon_owner_low_=s.vehicle_valid?s.vehicle_low:0;vehicle_neon_owner_high_=s.vehicle_valid?s.vehicle_high:0;
                const bool follow=s.vehicle_neon_follow&&s.vehicle_neon_profile_valid;
                const auto initial=vi_neon::channels(follow?unsigned(s.vehicle_neon_profile>>24):s.vehicle_neon_readback_valid?s.vehicle_neon_live_mask:15);
                std::copy(initial.begin(),initial.end(),vehicle_neon_channels_);
                if(follow){const auto colour=vi_neon::colour(s.vehicle_neon_profile);for(unsigned i=0;i<3;++i)vehicle_neon_colour_[i]=colour[i]/255.f;}
                else vehicle_neon_illuminate_=true;
            }
            auto mask=[&]{return vi_neon::mask({vehicle_neon_channels_[0],vehicle_neon_channels_[1],vehicle_neon_channels_[2],vehicle_neon_channels_[3]});};
            auto rgb=[&]{vi_neon::Rgb result{};for(unsigned i=0;i<3;++i)result[i]=static_cast<std::uint8_t>(std::lround(std::clamp(vehicle_neon_colour_[i],0.f,1.f)*255.f));return result;};
            auto apply=[&](unsigned m){submit({VehicleKind::NeonApply,vehicle_neon_illuminate_,0.f,vi_neon::pack(m,rgb())});};
            if(vi){
                bool follow=s.vehicle_neon_follow;
                if(ImGui::Checkbox("Carry applied neons to next vehicle",&follow))game_->set_vehicle_neon_follow(follow);
                note(s.vehicle_neon_profile_valid?"Last confirmed channel profile retained this session.":"Apply underglow once to create a session profile.");
            }
            if(s.vehicle_neon_readback_valid){
                const auto live=vi_neon::channels(s.vehicle_neon_live_mask);
                ImGui::Text("Live channels: L %s | R %s | F %s | B %s",live[0]?"On":"Off",live[1]?"On":"Off",live[2]?"On":"Off",live[3]?"On":"Off");
            }else note("Live channel state unavailable.");
            panels("neon_panels",[&]{
                section("Colour draft");
                ImGui::ColorEdit3("RGB",vehicle_neon_colour_,ImGuiColorEditFlags_DisplayRGB);
                struct Preset{const char* name;float r,g,b;};
                const Preset presets[]={{"White",1,1,1},{"Red",1,0,0},{"Blue",0,.35f,1},{"Green",0,1,.2f},{"Purple",.65f,.2f,.9f},{"Pink",1,.2f,.65f},{"Gold",1,.7f,0},{"Cyan",0,1,1}};
                for(int i=0;i<8;++i){if(i%4)ImGui::SameLine();ImGui::PushID(i);const auto& p=presets[i];
                    if(ImGui::ColorButton(p.name,ImVec4(p.r,p.g,p.b,1.f),ImGuiColorEditFlags_NoTooltip,ImVec2(26,26))){vehicle_neon_colour_[0]=p.r;vehicle_neon_colour_[1]=p.g;vehicle_neon_colour_[2]=p.b;}
                    if(ImGui::IsItemHovered())ImGui::SetTooltip("%s",p.name);ImGui::PopID();}
                note("RGB is a draft, not live colour readback.");
                ImGui::Checkbox("Turn on engine and headlights when applying",&vehicle_neon_illuminate_);
            },[&]{
                section("Channel draft");
                ImGui::Checkbox("Left",&vehicle_neon_channels_[0]);ImGui::SameLine();ImGui::Checkbox("Right",&vehicle_neon_channels_[1]);
                ImGui::Checkbox("Front",&vehicle_neon_channels_[2]);ImGui::SameLine();ImGui::Checkbox("Rear",&vehicle_neon_channels_[3]);
                ImGui::BeginDisabled(!s.vehicle_neon_readback_valid);
                if(ImGui::Button("Use live channels",{-1,0})){const auto c=vi_neon::channels(s.vehicle_neon_live_mask);std::copy(c.begin(),c.end(),vehicle_neon_channels_);}
                ImGui::EndDisabled();
                ImGui::BeginDisabled(!ready||!s.vehicle_neon_integrated_available);
                if(ImGui::Button("Apply underglow",{-1,32}))apply(mask());
                pair_buttons("neon_all","Enable all","Disable all",[&]{for(auto& c:vehicle_neon_channels_)c=true;apply(15);},[&]{for(auto& c:vehicle_neon_channels_)c=false;apply(0);});
                ImGui::EndDisabled();
            });
            if(s.vehicle_status&&*s.vehicle_status)note(s.vehicle_status);
            if(ImGui::CollapsingHeader("Advanced individual setters")){
                ImGui::BeginDisabled(!ready||!s.vehicle_neon_channels_available);
                if(ImGui::Button("Send channels only",{-1,0}))submit({VehicleKind::NeonChannels,false,0.f,mask()});
                ImGui::EndDisabled();
                ImGui::BeginDisabled(!ready||!s.vehicle_neon_colour_available);
                if(ImGui::Button("Send RGB only",{-1,0}))submit({VehicleKind::NeonColour,false,0.f,vi_neon::pack(0,rgb())});
                ImGui::EndDisabled();
            }
            note("Road vehicles only. Check the visible underglow in game.");
        } else if (vehicle_group_ == 2) {
            panels(
                "performance_panels",
                [&] {
                    section("Engine & speed", "Performance settings for the current vehicle.");
                    if (ImGui::Combo("Preset", &performance_preset_, "Stock\0Sport\0Track\0Saved\0")) {
                        if (performance_preset_==0) { vehicle_power_=1.f; vehicle_top_=0.f; }
                        else if (performance_preset_==1) { vehicle_power_=1.5f; vehicle_top_=15.f; }
                        else if (performance_preset_==2) { vehicle_power_=2.f; vehicle_top_=30.f; }
                        else { vehicle_power_=prefs_.saved_power; vehicle_top_=prefs_.saved_top; }
                    }
                    if (ImGui::Button("Save current settings as preset",{-1,0})) {
                        prefs_.saved_power=vehicle_power_; prefs_.saved_top=vehicle_top_; store_preferences();
                    }
                    note("Apply both performance settings together, or restore stock values. Requests are queued separately.");
                    if (!s.vehicle_valid)
                        note("Enter a vehicle to modify it.");
                    ImGui::BeginDisabled(!s.vehicle_valid || !s.vehicle_controls);
                    ImGui::BeginDisabled(!ui::performance_ready(s));
                    pair_buttons("performance_preset_actions", "Apply preset", "Restore stock",
                        [&] { vehicle_request_status_ = ui::performance_message(ui::apply_performance(*game_, s, vehicle_power_, vehicle_top_)); },
                        [&] {
                            vehicle_power_ = 1.f; vehicle_top_ = 0.f; performance_preset_ = 0;
                            vehicle_request_status_ = ui::performance_message(ui::apply_performance(*game_, s, vehicle_power_, vehicle_top_));
                        });
                    ImGui::EndDisabled();
                    if (ImGui::Button("Max performance", {-1, 0})) {
                        if (game_->request_vehicle_action({VehicleKind::MaxPerformance})) {
                            vehicle_power_ = 5.f;
                            vehicle_top_ = 40.f;
                            vehicle_request_status_ = "Request queued";
                        } else vehicle_request_status_ = "Request rejected";
                    }
                    note("Repair, 5x power, +40% top speed and protection.");
                    if (s.vehicle_valid) {
                        ImGui::Text("Speed: %.1f km/h / %.1f mph", s.vehicle_speed * 3.6f, s.vehicle_speed * 2.236936f);
                    }
                    stepper("speed", "Forward speed (m/s)", vehicle_speed_, 0, 80, 5, "%.1f");
                    pair_buttons(
                        "speed", "Apply speed", "Instant stop",
                        [&] { submit({VehicleKind::Speed, false, vehicle_speed_}); },
                        [&] { submit({VehicleKind::Speed, false, 0}); });
                    if (ImGui::Button("Speed boost (+15 m/s)", {-1, 0}))
                        submit({VehicleKind::SpeedBoost});
                    stepper("power", "Engine power multiplier", vehicle_power_, 1, 5, .25f, "%.1fx");
                    pair_buttons(
                        "power", "Apply power", "Reset power",
                        [&] { submit({VehicleKind::Power, false, vehicle_power_}); },
                        [&] {
                            vehicle_power_ = 1;
                            submit({VehicleKind::Power, false, 1});
                        });
                    stepper("top", "Top speed increase (%)", vehicle_top_, 0, 100, 5, "%.0f");
                    pair_buttons(
                        "top", "Apply top speed", "Reset top speed",
                        [&] { submit({VehicleKind::TopSpeed, false, vehicle_top_}); },
                        [&] {
                            vehicle_top_ = 0;
                            submit({VehicleKind::TopSpeed, false, 0});
                        });
                    ImGui::EndDisabled();
                },
                [&] {
                    section("Physics & control");
                    ImGui::BeginDisabled(!s.vehicle_valid || !s.vehicle_controls);
                    pair_buttons(
                        "gravity", "Gravity on", "Gravity off", [&] { submit({VehicleKind::Gravity, true}); },
                        [&] { submit({VehicleKind::Gravity, false}); });
                    pair_buttons(
                        "brake", "Handbrake on", "Handbrake off",
                        [&] { submit({VehicleKind::Handbrake, true}); },
                        [&] { submit({VehicleKind::Handbrake, false}); });
                    ImGui::EndDisabled();
                    section("Grip & jump");
                    ImGui::BeginDisabled(!s.vehicle_valid || !s.vehicle_physics_available);
                    stepper("grip", "Grip multiplier", vehicle_grip_, 1.f, 5.f, .5f, "%.1fx");
                    pair_buttons("grip", "Apply grip", "Disable grip",
                        [&] { submit({VehicleKind::Grip, true, vehicle_grip_}); },
                        [&] { submit({VehicleKind::Grip, false, 1.f}); });
                    ImGui::TextDisabled("Grip: %s%s", s.vehicle_grip_enabled ? "On" : "Off",
                        s.vehicle_grip_enabled ? " (frame-timed downforce)" : "");
                    stepper("vehicle_jump", "Vehicle jump height", vehicle_jump_height_, 1.f, 10.f, .5f, "%.1f m");
                    if (ImGui::Button("Jump vehicle", {-1, 0}))
                        submit({VehicleKind::Jump, false, vehicle_jump_height_});
                    ImGui::EndDisabled();
                    if (!s.vehicle_physics_available)
                        note("Grip and vehicle jump require all five GTA VI physics natives to be uniquely discovered for this game build.");
                    else
                        note("Grip adds speed-scaled downforce while grounded, upright and driving. Jump applies a one-shot upward impulse to supported road vehicles.");
                });
        }
    }
    section("Action status");
    ImGui::TextWrapped("%s%s%s", vehicle_request_status_, *vehicle_request_status_ ? " | " : "",
                       s.vehicle_status);
    ImGui::TextDisabled("Completed: %llu | Failed: %llu",
                        static_cast<unsigned long long>(s.vehicle_completed),
                        static_cast<unsigned long long>(s.vehicle_failed));
    if (!s.vehicle_controls)
        note("Vehicle controls become available after native validation.");
}

void Dashboard::draw_vi_mod_shop(const GameSnapshot& s) {
    using namespace vi::tuning_meta;
    section("Mod shop", "Live compatible parts for the vehicle you are driving.");
    const bool ready=s.vehicle_valid&&s.vehicle_tuning_available&&!s.teleport_busy&&s.sample_age_ms<=500;
    if(!ready){note(s.vehicle_valid?"Live vehicle slot reader unavailable on this build.":"Enter a vehicle to customise it.");return;}
    const vehicle_tuning::Target target{s.ped_low,s.ped_high,s.vehicle_low,s.vehicle_high,s.vehicle_model};
    if(target!=tuning_ui_target_){tuning_ui_target_=target;tuning_ui_slot_=tuning_ui_item_=0;tuning_search_[0]=0;tuning_auto_inspect_=false;}
    if(!tuning_names_loaded_){
        tuning_names_loaded_=true;
        std::ifstream input(assets_/"catalogues"/"vehicle_tuning_labels.txt");
        std::string line;
        while(std::getline(input,line)){
            if(line.size()<10||line[8]!='|')continue;
            std::uint32_t hash=0;const auto result=std::from_chars(line.data(),line.data()+8,hash,16);
            if(result.ec==std::errc{}&&result.ptr==line.data()+8&&hash)tuning_names_.try_emplace(hash,line.substr(9));
        }
    }
    auto part_name=[&](std::uint32_t hash)->std::string {
        if(!hash)return "Empty";
        if(auto it=tuning_names_.find(hash);it!=tuning_names_.end())return it->second;
        char unknown[32]{};std::snprintf(unknown,sizeof(unknown),"Factory part %08X",hash);return unknown;
    };
    auto slot_name=[](std::uint32_t hash)->std::string {
        if(const auto* row=vi::tuning_meta::find(hash))return row->name;
        char unknown[32]{};std::snprintf(unknown,sizeof(unknown),"Other slot %08X",hash);return unknown;
    };
    auto request=[&](VehicleKind kind,std::uint64_t value=0){
        const bool ok=game_->request_vehicle_action({kind,false,0.f,value});
        vehicle_request_status_=ok?"Modification request queued":"Modification request refused";
        if(!ok)notices().push(vehicle_request_status_,NoticeTone::Warning);
        return ok;
    };
    auto view=game_->vehicle_tuning_view();
    const bool bound=view.target==target;
    if(!bound||!view.slots.known){
        if(!tuning_auto_inspect_){tuning_auto_inspect_=true;request(VehicleKind::TuningSlots);}
        if(ImGui::Button("Read compatible slots",{-1,0}))request(VehicleKind::TuningSlots);
        note(bound?view.message:"Waiting for validated vehicle");
        return;
    }
    if(view.slot!=tuning_ui_slot_){tuning_ui_slot_=view.slot;tuning_ui_item_=0;tuning_search_[0]=0;}
    ImGui::BeginDisabled(view.busy);
    if(ImGui::Button("Refresh slots"))request(VehicleKind::TuningSlots);
    ImGui::SameLine();
    ImGui::BeginDisabled(!s.vehicle_tuning_write_available||s.vehicle_tracker_working);
    if(ImGui::Button("Upgrade ranked parts"))request(VehicleKind::TuningUpgrade);
    ImGui::SameLine();
    if(ImGui::Button("Restore originals"))request(VehicleKind::TuningRestoreAll);
    ImGui::EndDisabled();
    ImGui::EndDisabled();
    if(view.busy&&view.paint_total)ImGui::Text("Paint colours checked: %u/%u",view.paint_checked,view.paint_total);
    if(view.batch_total)ImGui::Text("Batch: %u/%u | %u skipped / unconfirmed",view.batch_completed,view.batch_total,view.batch_failed);
    ImGui::TextWrapped("%s",view.message);
    panels("vi_mod_shop",[&]{
        section("Categories & slots");
        const char* category_names[]={"All","Performance","Body","Wheels & Tires","Paint & Wraps","Lights","Windows & Interior","Police & Emergency","Plates","Advanced"};
        ImGui::Combo("Category",&tuning_ui_group_,category_names,10);
        ImGui::BeginDisabled(view.busy);
        if(ImGui::BeginChild("mod_slots",{0,250},ImGuiChildFlags_Borders)){
            for(std::size_t i=0;i<view.slots.count;++i){
                const auto slot=view.slots.values[i];const auto* row=vi::tuning_meta::find(slot);
                if(tuning_ui_group_&&unsigned(tuning_ui_group_-1)!=(row?row->group:8))continue;
                ImGui::PushID(static_cast<int>(slot));const auto name=slot_name(slot);
                if(ImGui::Selectable(name.c_str(),view.slot==slot))request(VehicleKind::TuningParts,slot);
                ImGui::PopID();
            }
        }ImGui::EndChild();
        ImGui::EndDisabled();
    },[&]{
        section(view.slot?slot_name(view.slot).c_str():"Compatible parts");
        if(!view.slot){note("Select a slot to see its compatible parts.");return;}
        if(view.current_known)ImGui::TextWrapped("Fitted: %s",part_name(view.item).c_str());
        else note("Fitted part unknown; installation blocked until readback succeeds.");
        if(view.original_known)ImGui::TextWrapped("Original: %s",part_name(view.original).c_str());
        if(vi::tuning_meta::paint_slot(view.slot)){
            ImGui::ColorEdit3("Desired paint RGB",tuning_paint_,ImGuiColorEditFlags_DisplayRGB);
            ImGui::BeginDisabled(view.busy||!view.current_known||!s.vehicle_tuning_rgb_available||s.vehicle_tracker_working);
            if(ImGui::Button("Install nearest compatible colour",{-1,0})){
                std::uint32_t rgb=0;
                for(unsigned j=0;j<3;++j)rgb=(rgb<<8)|std::uint32_t(std::lround(std::clamp(tuning_paint_[j],0.f,1.f)*255.f));
                request(VehicleKind::TuningPaint,vehicle_tuning::selection(view.slot,rgb));
            }
            ImGui::EndDisabled();
        }
        ImGui::InputTextWithHint("##tune_search","Search part name or hash",tuning_search_,sizeof(tuning_search_));
        if(ImGui::BeginChild("mod_parts",{0,190},ImGuiChildFlags_Borders)){
            std::vector<std::size_t> visible;visible.reserve(view.parts.count);
            for(std::size_t i=0;i<view.parts.count;++i){
                if(!*tuning_search_){visible.push_back(i);continue;}
                const auto item=view.parts.values[i];const auto name=part_name(item);
                char hash[16]{};std::snprintf(hash,sizeof(hash),"%08X",item);
                if(vi::catalogue_search::matches(tuning_search_,{name,hash}))visible.push_back(i);
            }
            ImGuiListClipper clipper;clipper.Begin(static_cast<int>(visible.size()));
            while(clipper.Step())for(int j=clipper.DisplayStart;j<clipper.DisplayEnd;++j){
                const auto item=view.parts.values[visible[static_cast<std::size_t>(j)]];
                const auto name=part_name(item);
                ImGui::PushID(static_cast<int>(item));
                if(ImGui::Selectable(name.c_str(),tuning_ui_item_==item))tuning_ui_item_=item;
                if(ImGui::IsItemHovered())ImGui::SetTooltip("%08X%s",item,view.current_known&&view.item==item?" (installed)":"");
                ImGui::PopID();
            }
        }ImGui::EndChild();
        ImGui::BeginDisabled(view.busy||!s.vehicle_tuning_write_available||!view.current_known||s.vehicle_tracker_working);
        ImGui::BeginDisabled(!view.parts.contains(tuning_ui_item_));
        if(ImGui::Button("Install selected part",{-1,0}))request(VehicleKind::TuningFit,vehicle_tuning::selection(view.slot,tuning_ui_item_));
        ImGui::EndDisabled();
        ImGui::BeginDisabled(!view.original_known);
        if(ImGui::Button("Restore this slot",{-1,0}))request(VehicleKind::TuningRestore,view.slot);
        ImGui::EndDisabled();ImGui::EndDisabled();
    });
    if(!s.vehicle_tuning_write_available)note("Read-only: fit or remove native unavailable.");
    note("Only current-kit parts are installed. Ranked upgrades never carry to another vehicle.");
    if(tuning_names_.empty())note("Part-label asset unavailable; hashes are shown instead.");
    if(*vehicle_request_status_)note(vehicle_request_status_);
}

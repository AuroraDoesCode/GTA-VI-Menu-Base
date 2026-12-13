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
    {
        const bool enhanced = game_ && is_gta_v(game_->identity().target);  // local editors are shared by both GTA V editions
        const char* groups[] = {"Spawner", "Current vehicle", "Performance", "Garage", "Journey", "Customization"};
        if (!enhanced && vehicle_group_ >= 5) vehicle_group_=0;
        tab_row("vehicle_group", groups, enhanced ? 6 : 5, vehicle_group_);
        if (vehicle_group_==5) {draw_enhanced_customization(s);return;}
        if (vehicle_group_ == 4) { draw_journey(); return; }
        if (vehicle_group_ == 3) { draw_garage(s); return; }
        if (vehicle_group_ == 1) {
            const char* tabs[] = {"Health & protection", "Doors, lights & engine", "Neon"};
            tab_row("vehicle_tabs", tabs, 3, vehicle_tab_);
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
                    note("Select your current model, exit the vehicle, then use the existing spawn button.");
                    note("Ownership flags applied automatically when available.");
                    ImGui::BeginDisabled(!s.spawn_available || s.spawn_busy || s.in_vehicle || !spawn_key);
                    if (ImGui::Button("Spawn selected vehicle", {-1, 36}))
                        submit({VehicleKind::Spawn, warp_spawn_, 0, spawn_key, ground_spawn_});
                    ImGui::EndDisabled();
                    if (s.spawn_busy)
                        note("Spawn pending; duplicate requests blocked.");
                    else if (s.in_vehicle)
                        note("Exit your vehicle before spawning.");
                    else
                        note("Spawn about 8 m ahead; keep the area clear.");
                    ImGui::BeginDisabled(!s.spawn_available || s.spawn_busy || s.in_vehicle || !last_spawned_model_);
                    if (ImGui::Button("Respawn last vehicle", {-1, 0}))
                        submit({VehicleKind::Spawn, warp_spawn_, 0, last_spawned_model_, ground_spawn_});
                    ImGui::EndDisabled();
                    section("Spawn options");
                    toggle_row("no_key_spawn", "No Key Needed", "Unlock spawned vehicles and clear both immobilizer flags",
                               s.vehicle_no_key_on_spawn, s.vehicle_no_key_available,
                               [&](bool v) { submit({VehicleKind::NoKeyOnSpawn, v}); });
                    toggle_row("no_tracker_spawn", "Remove trackers", "Repeatedly request tracker removal after each spawn; the game may refuse",
                               s.vehicle_no_tracker_on_spawn, s.vehicle_tracker_available,
                               [&](bool v) { submit({VehicleKind::NoTrackerOnSpawn, v}); });
                    if (ImGui::CollapsingHeader("Advanced model key")) {
                        ImGui::SetNextItemWidth(-1);
                        ImGui::InputTextWithHint("##model_key", "64-bit hexadecimal model key",
                                                 vehicle_model_, sizeof(vehicle_model_));
                        ImGui::BeginDisabled(!s.vehicle_valid);
                        if (ImGui::Button("Copy current vehicle model", {-1, 0}))
                            std::snprintf(vehicle_model_, sizeof(vehicle_model_), "%016llX",
                                          static_cast<unsigned long long>(s.vehicle_model));
                        ImGui::EndDisabled();
                        if (s.spawned_model)
                            ImGui::Text("Last verified spawn: %016llX",
                                        static_cast<unsigned long long>(s.spawned_model));
                    }
                },
                [&] {
                    section("Vehicle catalogue", "Browse by class, favourites or most recent.");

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
                    toggle_row("auto_repair", "Auto repair", "Current vehicle only; once per second", s.auto_repair,
                               s.vehicle_valid && s.vehicle_controls,
                               [&](bool v) { submit({VehicleKind::AutoRepair, v}); });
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
                        [&] { submit({VehicleKind::Protection, false}); });
                    toggle_row("auto_protect", "Auto protection", "Refresh current vehicle protection once per second", s.auto_protection,
                               s.vehicle_valid && s.vehicle_controls, [&](bool v) { submit({VehicleKind::AutoProtection,v}); });
                    ImGui::EndDisabled();
                    section("Ownership");
                    ImGui::BeginDisabled(!s.vehicle_valid || !s.vehicle_ownership_available);
                    if (ImGui::Button("Take ownership", {-1, 0}))
                        submit({VehicleKind::MarkOwned});
                    ImGui::EndDisabled();
                    note("Marks this vehicle as owned and not stolen. Sale eligibility is not verified.");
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
                    ImGui::BeginDisabled(!ready || !s.vehicle_tracker_available);
                    if (ImGui::Button("Remove tracker", {-1, 0}))
                        submit({VehicleKind::RemoveTracker});
                    ImGui::EndDisabled();
                    ImGui::BeginDisabled(!ready || !s.vehicle_presets_available);
                    pair_buttons("vehicle_presets", "Next factory preset", "Previous preset",
                        [&] { submit({VehicleKind::PresetNext}); },
                        [&] { submit({VehicleKind::PresetPrevious}); });
                    ImGui::EndDisabled();
                    if (ready && s.vehicle_tracker_available)
                        note("Tracker removal is checked against the vehicle component; spawned vehicles can use a clean fallback preset if needed.");
                    if (ready && s.vehicle_presets_available)
                        note("Factory presets can change trim, livery and vehicle kit. Known bodyless presets are skipped.");
                    section("Fuel");
                    ImGui::BeginDisabled(!ready || !s.vehicle_fuel_available);
                    if (ImGui::Button("Refuel", {-1, 0}))
                        submit({VehicleKind::Refuel});
                    toggle_row("infinite_fuel", "Infinite fuel", "Keep the current vehicle tank at its minimum fuel level; restore normal use when disabled or leaving",
                               s.infinite_fuel, ready && s.vehicle_fuel_available,
                               [&](bool v) { submit({VehicleKind::InfiniteFuel, v}); });
                    ImGui::EndDisabled();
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
                    ImGui::BeginDisabled(!ready);
                    section("Appearance");
                    stepper("dirt", "Dirt level", dirt_, 0, 1, .1f, "%.2f");
                    if (ImGui::Button("Apply dirt level", {-1, 0}))
                        submit({VehicleKind::Dirt, false, dirt_});
                    ImGui::EndDisabled();
                    note("Door indices and dirt range are reference-derived; not all vehicles support every "
                         "door.");
                });
        } else if (vehicle_group_ == 1 && vehicle_tab_ == 2) {
            const bool ready = s.vehicle_valid && s.vehicle_controls;
            panels(
                "neon_panels",
                [&] {
                    section("Underglow colour", "Set the vehicle's RGB neon colour.");
                    ImGui::BeginDisabled(!ready || !s.vehicle_neon_colour_available);
                    ImGui::ColorEdit3("Neon RGB", vehicle_neon_colour_, ImGuiColorEditFlags_Float | ImGuiColorEditFlags_DisplayRGB);
                    if (ImGui::Button("Apply neon colour", {-1, 0})) {
                        const auto r = static_cast<std::uint32_t>(std::lround(std::clamp(vehicle_neon_colour_[0], 0.f, 1.f) * 255.f));
                        const auto g = static_cast<std::uint32_t>(std::lround(std::clamp(vehicle_neon_colour_[1], 0.f, 1.f) * 255.f));
                        const auto b = static_cast<std::uint32_t>(std::lround(std::clamp(vehicle_neon_colour_[2], 0.f, 1.f) * 255.f));
                        submit({VehicleKind::NeonColour, false, 0.f, (r << 16) | (g << 8) | b});
                    }
                    ImGui::EndDisabled();
                },
                [&] {
                    section("Underglow channels", "Control each side of the underglow independently.");
                    ImGui::BeginDisabled(!ready || !s.vehicle_neon_channels_available);
                    bool changed = false;
                    changed |= ImGui::Checkbox("Left", &vehicle_neon_channels_[0]);
                    changed |= ImGui::Checkbox("Right", &vehicle_neon_channels_[1]);
                    changed |= ImGui::Checkbox("Front", &vehicle_neon_channels_[2]);
                    changed |= ImGui::Checkbox("Back", &vehicle_neon_channels_[3]);
                    if (changed) {
                        std::uint64_t mask = 0;
                        for (std::size_t i = 0; i < 4; ++i)
                            if (vehicle_neon_channels_[i]) mask |= 1ull << i;
                        submit({VehicleKind::NeonChannels, false, 0.f, mask});
                    }
                    pair_buttons("neon_all", "Enable all", "Disable all",
                        [&] {
                            for (auto& channel : vehicle_neon_channels_) channel = true;
                            submit({VehicleKind::NeonChannels, false, 0.f, 0x0f});
                        },
                        [&] {
                            for (auto& channel : vehicle_neon_channels_) channel = false;
                            submit({VehicleKind::NeonChannels, false, 0.f, 0});
                        });
                    ImGui::EndDisabled();
                    note("Experimental GTA VI 1.0.2.1 reference-RVA path. Only road vehicles with valid engine/shader components are accepted.");
                });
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
                    section("AI cruise");
                    stepper("cruise_speed", "Cruise speed (km/h)", vehicle_cruise_speed_, 30.f, 200.f, 10.f, "%.0f");
                    toggle_row("vehicle_cruise", "Cruise Around", "Let the game's driving AI cruise in your current car; driver seat only",
                               s.vehicle_cruise_active, s.vehicle_valid &&
                                   (s.vehicle_cruise_available || (s.vehicle_cruise_active && s.vehicle_cruise_stop_available)),
                               [&](bool v) { submit({VehicleKind::Cruise, v, vehicle_cruise_speed_ / 3.6f}); });
                    if (!s.vehicle_cruise_available)
                        note("AI cruise requires the GTA VI vehicle wander and driver-task natives to match the supported build.");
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

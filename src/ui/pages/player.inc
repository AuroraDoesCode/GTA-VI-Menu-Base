void Dashboard::draw_player(const GameSnapshot& s, ImU32 accent) {
    game_state_line(s.status, s.player_valid);
    char hp[32] = "--", wanted[24] = "--";
    if (s.player_valid)
        std::snprintf(hp, sizeof(hp), "%d", s.health);
    if (s.extras_valid) {
        std::snprintf(hp, sizeof(hp), "%d / %d", s.health, s.max_health);
        std::snprintf(wanted, sizeof(wanted), "%d", s.wanted);
    }
    const bool vi_teleport=game_ && game_->identity().target==GameTarget::GtaVI && player_group_==0 && player_tab_==2;
    if(!vi_teleport)metric_pair("HEALTH", hp, "WANTED LEVEL", wanted, accent);
    {
        const bool enhanced = game_ && is_gta_v(game_->identity().target);
        const bool vi = game_ && game_->identity().target == GameTarget::GtaVI;
        const char* groups[] = {"General", "Weapons", "Appearance", "Activities"};
        if ((!enhanced && !vi && player_group_ >= 2) || (vi && player_group_ >= 3)) player_group_=0;
        tab_row("player_group", groups, enhanced ? 4 : vi ? 3 : 2, player_group_);
        if (player_group_==2) {
            if (vi) {
                const char* appearance_tabs[]={"Wardrobe", "Saved profiles"};
                player_tab_=std::clamp(player_tab_,0,1);
                tab_row("vi_appearance_tabs",appearance_tabs,2,player_tab_);
                if(player_tab_==0) draw_vi_live_wardrobe(); else draw_vi_appearance_profiles();
            } else draw_enhanced_wardrobe(s);
            return;
        }
        if (player_group_==3) {draw_enhanced_activities();return;}
        if (player_group_ == 0) {
            const char* tabs[] = {"Status", "Protection", "Teleport", "Abilities", "Banking"};
            player_tab_=std::clamp(player_tab_,0,vi?4:3);
            tab_row("player_tab", tabs, vi?5:4, player_tab_);
            if(vi&&player_tab_==4){draw_vi_banking();return;}
        }
        if (player_group_ == 0 && player_tab_ == 0) {
            panels(
                "player_summary",
                [&] {
                    section("Character status");
                    if (s.player_valid) {
                        ImGui::Text("Health: %d", s.health);
                        ImGui::Text("Heading: %.1f deg", s.heading);
                        ImGui::Text("Position: %.2f, %.2f, %.2f", s.x, s.y, s.z);
                        ImGui::Text("Vehicle: %s", s.in_vehicle ? "In vehicle" : "On foot");
                    } else
                        note("Waiting for a validated character sample.");
                },
                [&] {
                    section("Quick access");
                    if (ImGui::Button("Basic controls", {-1, 0}))
                        player_tab_ = 1;
                    if (ImGui::Button("Teleport & bookmarks", {-1, 0})) {
                        player_tab_ = 2; teleport_view_=ui::TeleportCoordinates;
                    }
                    if (ImGui::Button("Weapons", {-1, 0}))
                        player_group_ = 1;
                    if (game_->identity().target == GameTarget::GtaVI && ImGui::Button("Character models", {-1, 0})) {
                        page_=14; sandbox_tab_=ui::SandboxPeds;
                    }
                    if (game_->identity().target == GameTarget::GtaVI && ImGui::Button("Appearance profiles", {-1, 0})) {
                        player_group_=2; player_tab_=1;
                    }
                    if (vi && ImGui::Button("Banking & wallet", {-1, 0})) player_tab_=4;
                    if (ImGui::Button("Native diagnostics", {-1, 0}))
                        page_ = 7;
                });
        } else if (player_group_ == 0 && player_tab_ == 1) {
            auto submit = [&](PlayerAction a) {
                player_request_status_ =
                    game_->request_player_action(a) ? "Request queued" : "Request rejected";
                if (std::string_view(player_request_status_) == "Request rejected") notices().push("Player request refused", NoticeTone::Warning);
            };
            const bool ready = s.player_valid && s.writes_enabled;
            panels(
                "basic_panels",
                [&] {
                    section("Protection & visibility");
                    toggle_row("god", "God mode", "Selected until disabled; waits for validated gameplay", god_toggle_.selected, true,
                               [&](bool v) { god_toggle_.select(v); });
                    toggle_row("visible", "Player visible", "Selected visibility", visible_toggle_.selected,
                               true, [&](bool v) { visible_toggle_.select(v); });
                    if (god_toggle_.pending() || visible_toggle_.pending()) note("Toggle selection retained; awaiting gameplay/readback.");
                    toggle_row("never", "Never wanted", "Prevent escalation using the wanted cap",
                               s.never_wanted, ready && s.wanted_cap_available,
                               [&](bool v) { submit({ActionKind::NeverWanted, v}); });
                },
                [&] {
                    section("Quick actions");
                    toggle_row("auto_heal", "Auto heal", "Once per second if injured; selected until disabled", heal_toggle_.selected, true,
                               [&](bool v) { heal_toggle_.select(v); });
                    if (heal_toggle_.pending()) note("Auto heal selection retained; awaiting gameplay/readback.");
                    ImGui::BeginDisabled(!ready);
                    if (ImGui::Button("Restore health", {-1, 0}))
                        submit({ActionKind::Heal});
                    ImGui::BeginDisabled(!ui::maintenance_ready(s, ui::Maintenance::Recover));
                    if (ImGui::Button("Heal player & service vehicle", {-1, 0})) {
                        const auto r = ui::request_maintenance(*game_, s, ui::Maintenance::Recover);
                        player_request_status_ = ui::maintenance_message(r);
                        vehicle_request_status_ = player_request_status_;
                    }
                    ImGui::EndDisabled();
                    note("Queues health restoration, repair and washing for the current vehicle; enter a vehicle first.");
                    ImGui::BeginDisabled(!native::extra_available(s.player_extra_mask, ActionKind::CleanPlayer));
                    if (ImGui::Button("Clean & dry player", {-1, 0})) submit({ActionKind::CleanPlayer});
                    ImGui::EndDisabled();
                    ImGui::BeginDisabled(!native::extra_available(s.player_extra_mask, ActionKind::RestoreVitals));
                    if (ImGui::Button("Restore health & vitals", {-1, 0}))
                        submit({ActionKind::RestoreVitals});
                    ImGui::EndDisabled();
                    if (ImGui::Button("Clear wanted & reports", {-1, 0}))
                        submit({ActionKind::ClearWanted});
                    ImGui::EndDisabled();
                    if (s.wanted_cap_available)
                        ImGui::TextDisabled("Maximum wanted level: %d", s.wanted_cap);
                    else
                        note("Wanted cap unavailable.");
                    if (s.wanted_score_available)
                        ImGui::TextDisabled("Wanted score: %d", s.wanted_score);
                    else
                        note("Wanted score unavailable.");
                    note("Regional bounty / vehicle heat reset not verified.");
                });
        } else if (player_group_ == 0 && player_tab_ == 3) {
            const bool ready = s.player_valid && s.writes_enabled;
            auto submit = [&](PlayerAction a) {
                player_request_status_ =
                    game_->request_player_action(a) ? "Request queued" : "Request rejected";
                if (std::string_view(player_request_status_) == "Request rejected") notices().push("Player request refused", NoticeTone::Warning);
            };
            auto available = [&](ActionKind k) {
                return ready && native::extra_available(s.player_extra_mask, k);
            };
            panels(
                "preference_panels",
                [&] {
                    section("Ragdoll", "One-shot setting; restore before missions.");
                    ImGui::BeginDisabled(!ready || !s.ragdoll_available);
                    pair_buttons(
                        "ragdoll", "Block ragdoll", "Allow ragdoll",
                        [&] { submit({ActionKind::Ragdoll, false}); },
                        [&] { submit({ActionKind::Ragdoll, true}); });
                    ImGui::EndDisabled();
                    section("Health adjustment");
                    ImGui::BeginDisabled(!ready);
                    stepper("health_pct", "Health percentage", health_percent_, 1, 100, 5, "%.0f%%");
                    if (ImGui::Button("Set health percentage", {-1, 0}))
                        submit({ActionKind::HealthPercent, false, health_percent_});
                    ImGui::EndDisabled();
                },
                [&] {
                    section("Movement & protection");
                    ImGui::BeginDisabled(!available(ActionKind::FreezePlayer) || s.in_vehicle);
                    pair_buttons("freeze_player", "Freeze player", "Unfreeze player",
                        [&] { submit({ActionKind::FreezePlayer, true}); },
                        [&] { submit({ActionKind::FreezePlayer, false}); });
                    ImGui::EndDisabled();
                    ImGui::BeginDisabled(!available(ActionKind::Seatbelt));
                    pair_buttons(
                        "seatbelt", "Enable seatbelt", "Reset seatbelt",
                        [&] { submit({ActionKind::Seatbelt, true}); },
                        [&] { submit({ActionKind::Seatbelt, false}); });
                    ImGui::EndDisabled();
                    ImGui::BeginDisabled(!available(ActionKind::Heading) || s.in_vehicle);
                    stepper("heading", "Heading", heading_, 0, 360, 15, "%.0f deg");
                    if (ImGui::Button("Apply heading", {-1, 0}))
                        submit({ActionKind::Heading, false, heading_});
                    ImGui::EndDisabled();
                });
        } else if (player_group_ == 1) {
            auto submit = [&](PlayerAction a) {
                player_request_status_ =
                    game_->request_player_action(a) ? "Request queued" : "Request rejected";
                if (std::string_view(player_request_status_) == "Request rejected") notices().push("Player request refused", NoticeTone::Warning);
            };
            auto available = [&](ActionKind k) {
                return s.writes_enabled && native::extra_available(s.player_extra_mask, k);
            };
            panels(
                "weapon_panels",
                [&] {
                    section("Ammo");
                    toggle_row("infinite_ammo", "Unlimited ammo / no reload",
                               "No reload on current character; selected until disabled", ammo_toggle_.selected,
                               available(ActionKind::InfiniteAmmo) || ammo_toggle_.explicit_choice,
                               [&](bool v) { ammo_toggle_.select(v); });
                    if (ammo_toggle_.pending()) note("Ammo selection retained; awaiting gameplay/readback.");
                    const bool vi_accuracy_available = game_->identity().target == GameTarget::GtaVI &&
                        available(ActionKind::PerfectAccuracy);
                    toggle_row("perfect_accuracy", "Perfect accuracy",
                               "Set the current player ped's accuracy to 100; restore its previous value when disabled",
                               s.perfect_accuracy_requested, vi_accuracy_available,
                               [&](bool v) { submit({ActionKind::PerfectAccuracy, v}); });
                    ImGui::BeginDisabled(!available(ActionKind::RefillAmmo));
                    if (ImGui::Button("Refill current weapon", {-1, 0}))
                        submit({ActionKind::RefillAmmo});
                    ImGui::EndDisabled();
                },
                [&] {
                    if (game_->identity().target == GameTarget::GtaVI) {
                        section("Live weapon armory");
                        note("Existing registry items are shown with matching reference names where available. Unknown items retain their hash.");
                        ImGui::BeginDisabled(!s.player_valid);
                        if (ImGui::Button("Scan live weapons", {-1, 0}))
                            player_request_status_ = game_->request_weapon_catalog_scan() ? "Weapon scan queued" : "Weapon scan rejected";
                        ImGui::EndDisabled();
                        ImGui::BeginDisabled(!s.writes_enabled);
                        if (ImGui::Button("Give all weapons", {-1, 0}))
                            player_request_status_ = game_->request_weapon_grant_all() ? "Give-all queued" : "Give-all rejected";
                        ImGui::EndDisabled();
                        ImGui::Text("Catalogue: %u weapons | Queue: %u",
                            s.weapon_catalog_count, s.weapon_queue_remaining);
                        ImGui::Text("Given: %llu | Skipped: %llu | Failed: %llu",
                            static_cast<unsigned long long>(s.weapon_granted),
                            static_cast<unsigned long long>(s.weapon_skipped),
                            static_cast<unsigned long long>(s.weapon_failed));
                        ImGui::TextWrapped("Armory status: %s", s.weapon_status ? s.weapon_status : "unavailable");
                        ImGui::SetNextItemWidth(-1);
                        ImGui::InputTextWithHint("##live_weapon_search", "Search name or hash", live_weapon_search_, sizeof(live_weapon_search_));
                        std::string weapon_filter = live_weapon_search_;
                        std::transform(weapon_filter.begin(), weapon_filter.end(), weapon_filter.begin(),
                            [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
                        ImGui::BeginChild("##live_weapon_catalogue", ImVec2(0, 156), true);
                        const auto live_count = game_->weapon_catalog_size();
                        bool selected_found = false;
                        for (std::size_t i = 0; i < live_count; ++i) {
                            std::uint32_t hash = 0;
                            if (!game_->weapon_catalog_entry(i, hash)) continue;
                            const auto reference = aurora::vi::weapons::display_name(hash);
                            char hash_text[16]{};
                            std::snprintf(hash_text, sizeof(hash_text), "0x%08X", hash);
                            const std::string label = (reference.empty() ? std::string("Unknown weapon") : std::string(reference)) + "  [" + hash_text + "]";
                            if (!weapon_filter.empty()) {
                                std::string candidate = label;
                                std::transform(candidate.begin(), candidate.end(), candidate.begin(),
                                    [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
                                if (candidate.find(weapon_filter) == std::string::npos) continue;
                            }

                            ImGui::PushID(static_cast<int>(i));
                            if (ImGui::Selectable(label.c_str(), selected_weapon_hash_ == hash))
                                selected_weapon_hash_ = hash;
                            if (ImGui::IsItemHovered()) ImGui::SetTooltip("%s", label.c_str());
                            ImGui::PopID();
                            selected_found = selected_found || selected_weapon_hash_ == hash;
                        }
                        ImGui::EndChild();
                        if (!selected_found && selected_weapon_hash_ != 0)
                            selected_weapon_hash_ = 0;
                        ImGui::BeginDisabled(!s.writes_enabled || selected_weapon_hash_ == 0);
                        if (ImGui::Button("Give selected weapon", {-1, 0}))
                            player_request_status_ = game_->request_weapon_grant(selected_weapon_hash_) ? "Selected weapon queued" : "Weapon request rejected";
                        ImGui::EndDisabled();
                    }
                });
        } else if (player_group_ == 0 && player_tab_ == 2) {
            if(vi) {
                const char* teleport_tabs[]={"Coordinates", "Locations", "Bookmarks"};
                tab_row("vi_teleport_tabs",teleport_tabs,3,teleport_view_);
                if(teleport_view_==ui::TeleportLocations){draw_reference_catalogue(8);return;}
                if(teleport_view_==ui::TeleportBookmarks){draw_saved_locations();return;}
            }
            panels(
                "teleport_panels",
                [&] {
                    section("Move to coordinates",
                            vi?"Story mode. On foot or in the driver seat; ground/waypoint mode supports road vehicles.":"Offline only. Stand on foot in a safe area before teleporting.");
                    if (s.player_valid)
                        ImGui::Text("Current: %.2f, %.2f, %.2f", vi&&s.teleport_position_valid?s.teleport_x:s.x, vi&&s.teleport_position_valid?s.teleport_y:s.y, vi&&s.teleport_position_valid?s.teleport_z:s.z);
                    ImGui::BeginDisabled(!s.player_valid || !s.writes_enabled);
                    ImGui::SetNextItemWidth(-1);
                    ImGui::InputFloat3("##coordinates", teleport_, "%.2f");
                    if (ImGui::Button("Use current position", {-1, 0})) {
                        teleport_[0] = vi&&s.teleport_position_valid?s.teleport_x:s.x;
                        teleport_[1] = vi&&s.teleport_position_valid?s.teleport_y:s.y;
                        teleport_[2] = vi&&s.teleport_position_valid?s.teleport_z:s.z;
                    }
                    ImGui::BeginDisabled((!vi && s.in_vehicle) || (vi && (s.teleport_busy || !s.teleport_position_valid)));
                    ImGui::BeginDisabled(vi && !s.teleport_exact_available);
                    if (ImGui::Button(vi?"Teleport to exact XYZ":"Teleport to coordinates", {-1, 0}))
                        player_request_status_ =
                            game_->request_player_action(
                                {ActionKind::Teleport, false, teleport_[0], teleport_[1], teleport_[2]})
                                ? "Request queued"
                                : "Request rejected";
                    ImGui::EndDisabled();
                    if(vi){
                        ImGui::BeginDisabled(!s.teleport_ground_available);
                        if(ImGui::Button("Teleport to ground",{-1,0}))
                            player_request_status_=game_->request_player_action({ActionKind::TeleportGround,false,teleport_[0],teleport_[1],teleport_[2]})?"Ground teleport queued":"Request rejected";
                        ImGui::EndDisabled();
                    }
                    ImGui::BeginDisabled(vi && !s.teleport_waypoint_available);
                    if (ImGui::Button("Teleport to waypoint", {-1, 0}))
                        player_request_status_ = game_->request_player_action({ActionKind::TeleportWaypoint})
                            ? "Waypoint teleport queued" : "Waypoint teleport rejected";
                    ImGui::EndDisabled();
                    ImGui::BeginDisabled(!s.undo_teleport);
                    if (ImGui::Button("Undo last teleport", {-1,0}))
                        player_request_status_ = game_->request_player_action({ActionKind::UndoTeleport}) ? "Return request queued" : "Request rejected";
                    ImGui::EndDisabled();
                    ImGui::EndDisabled();
                    ImGui::EndDisabled();
                    if(s.in_vehicle){
                        if(!vi)note("Exit the vehicle to teleport.");
                        else if(!s.teleport_vehicle_available)note("Vehicle teleport unavailable: use the driver seat.");
                        else if(!s.teleport_vehicle_ground_available)note("Exact XYZ only for this vehicle type.");
                        else note("Your current vehicle moves with you. Stop Auto Drive before teleporting.");
                    }
                    if(vi && s.teleport_busy)note("Loading destination / checking landing. Wait before switching character or unloading.");
                    if(vi && !s.teleport_exact_available)note("Exact teleport unavailable: build/native contracts did not match.");
                },
                [&] {
                    section("Saved location");
                    ImGui::BeginDisabled(!s.player_valid);
                    if (ImGui::Button("Save current location", {-1, 0})) {
                        bookmark_[0] = vi&&s.teleport_position_valid?s.teleport_x:s.x;
                        bookmark_[1] = vi&&s.teleport_position_valid?s.teleport_y:s.y;
                        bookmark_[2] = vi&&s.teleport_position_valid?s.teleport_z:s.z;
                        bookmark_valid_ = true;
                        store_preferences();
                    }
                    ImGui::EndDisabled();
                    ImGui::BeginDisabled(!bookmark_valid_ || !s.player_valid || !s.writes_enabled ||
                                         (!vi && s.in_vehicle) || (vi && (!s.teleport_exact_available || s.teleport_busy || !s.teleport_position_valid)));
                    if (ImGui::Button("Return to saved location", {-1, 0}))
                        player_request_status_ =
                            game_->request_player_action(
                                {ActionKind::Teleport, false, bookmark_[0], bookmark_[1], bookmark_[2]})
                                ? "Request queued"
                                : "Request rejected";
                    ImGui::EndDisabled();
                    if (bookmark_valid_ && ImGui::Button("Forget saved location", {-1, 0})) {
                        bookmark_valid_ = false; store_preferences();
                    }
                    if (bookmark_valid_)
                        ImGui::TextDisabled("Saved: %.2f, %.2f, %.2f", bookmark_[0], bookmark_[1],
                                            bookmark_[2]);
                });
        }
    }
    section("Action status");
    ImGui::TextWrapped("%s%s%s", player_request_status_, *player_request_status_ ? " | " : "",
                       s.action_status);
    ImGui::TextDisabled("Completed: %llu | Rejected: %llu",
                        static_cast<unsigned long long>(s.action_completed),
                        static_cast<unsigned long long>(s.action_failed));
    if (!s.writes_enabled)
        note("Player controls become available after native validation and a live sample.");
}

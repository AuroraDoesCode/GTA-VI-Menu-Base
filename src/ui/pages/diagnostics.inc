void Dashboard::draw_diagnostics() {
    const auto s = game_->snapshot();
    game_state_line(s.status, s.player_valid);
    panels(
        "diagnostic_panels",
        [&] {
            section("Speedometer timing");
            if (game_->identity().target == GameTarget::GtaVI)
                note("Dedicated game-frame samples when the speedometer is enabled; general snapshot interval: 250 ms.");
            ImGui::Text("Overlay: %.1f FPS / %.2f ms", frame_history_.fps(), frame_history_.average_ms());
            if (speed_telemetry_.age_known)
                ImGui::Text("Speed sample age: %llu ms", static_cast<unsigned long long>(speed_telemetry_.age_ms));
            else note("No timestamped speed sample available.");
            if (speed_telemetry_.measured)
                ImGui::Text("Observed valid speed samples: %.1f Hz", speed_telemetry_.hz);
            else note("Waiting for a one-second measurement window.");
            ImGui::Text("Speedometer: %s", !speedometer_.visible ? "Hidden" : speedometer_.stale ? "Holding last reading" : "Live");
            ImGui::TextWrapped("HUD sample: %s", speedometer_.reason);
            ImGui::TextWrapped("Last interruption: %s", speedometer_.last_interruption);
            ImGui::TextWrapped("Last hide: %s", speedometer_.last_hide);
            note("Observed rate counts distinct valid speed sample ticks seen by the overlay; it is a lower bound on publication rate.");
            section("Native player snapshot");
            if (game_->identity().target == GameTarget::GtaVI && s.ticks != 0) {
                ImGui::Text("Sample age: %llu ms", static_cast<unsigned long long>(s.sample_age_ms));
                ImGui::Text("Snapshot freshness: %s", s.sample_age_ms <= 500 ? "Fresh" : "Stale");
            }
            if (s.player_valid) {
                ImGui::Text("Ped: %016llX:%016llX", static_cast<unsigned long long>(s.ped_high),
                            static_cast<unsigned long long>(s.ped_low));
                ImGui::Text("Model: %08X", s.model);
                ImGui::Text("Heading: %.2f", s.heading);
                ImGui::Text("Position: %.2f, %.2f, %.2f", s.x, s.y, s.z);
                if (game_->identity().target != GameTarget::GtaVI)
                    ImGui::Text("Sample age: %llu ms", static_cast<unsigned long long>(s.sample_age_ms));
                ImGui::Text("In vehicle: %s", s.in_vehicle ? "Yes" : "No");
            } else
                note("No valid player sample. Enter gameplay and check the log.");
            if (s.extras_valid)
                ImGui::Text("Visibility: %s", s.visible ? "Visible" : "Hidden");
        },
        [&] {
            section("Native bridge");
            ImGui::Text("Handlers: %llu", static_cast<unsigned long long>(s.native_count));
            ImGui::Text("Ambiguous: %llu", static_cast<unsigned long long>(s.ambiguous_count));
            if (s.player_valid) {
                ImGui::Text("Game frame: %d", s.frame);
                ImGui::Text("Script thread: %d", s.script_thread);
                ImGui::Text("Game timer: %d ms", s.timer_ms);
            }
            section("Reported capabilities");
            const auto render_row = [](const ui::CapabilityRow& row) {
                ImGui::TextWrapped("%s: %s", row.label, ui::report_state_label(row.state));
            };
            for (const auto& row : ui::capability_report(s, game_->stats_snapshot()))
                render_row(row);
            note("Reported availability is not a guarantee of action success. A missing flag does not establish that an action is unsupported.");
            if (game_->identity().target == GameTarget::GtaVI) {
                if (ImGui::CollapsingHeader("GTA VI catalogue implementation scope")) {
                    for (const auto& row : ui::vi_catalogue_scope)
                        render_row(row);
                }
            }
            section("Action status");
            note("A queued request is not confirmation of a completed gameplay effect.");
            ImGui::TextWrapped("%s", s.action_status);
            ImGui::TextWrapped("%s", s.vehicle_status);
        });
}

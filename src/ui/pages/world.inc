void Dashboard::draw_world(const GameSnapshot& s, ImU32 accent) {
    game_state_line(s.status, s.player_valid);
    const auto available = [&](ActionKind kind) {
        return s.writes_enabled && native::extra_available(s.player_extra_mask, kind);
    };
    const auto submit = [&](PlayerAction action) {
        player_request_status_ = game_->request_player_action(action) ? "Request queued" : "Request rejected";
        if (std::string_view(player_request_status_) == "Request rejected")
            notices().push("World request refused", NoticeTone::Warning);
    };
    char clock[24] = "--:--", speed[24]{};
    if (s.clock_valid) std::snprintf(clock, sizeof(clock), "%02d:%02d", s.clock_hour, s.clock_minute);
    std::snprintf(speed, sizeof(speed), "%.2fx", world_speed_);
    metric_pair("GAME CLOCK", clock, "SELECTED SPEED", speed, accent);
    section("Environment profiles", "Load a preset into the controls below, then apply individual settings or the complete profile.");
    if (ImGui::Combo("Profile",&environment_preset_,"Daylight\0Sunset\0Night\0Storm\0Saved\0")) {
        switch(environment_preset_) {
        case 0: world_hour_=12; world_minute_=0; world_weather_=0; world_speed_=1.f; break;
        case 1: world_hour_=19; world_minute_=0; world_weather_=1; world_speed_=1.f; break;
        case 2: world_hour_=0; world_minute_=0; world_weather_=1; world_speed_=1.f; break;
        case 3: world_hour_=16; world_minute_=0; world_weather_=7; world_speed_=1.f; break;
        default: world_hour_=prefs_.saved_hour; world_minute_=prefs_.saved_minute; world_weather_=prefs_.saved_weather; world_speed_=prefs_.saved_world_speed; break;
        }
    }
    if (ImGui::Button("Save current environment settings",{-1,0})) {
        prefs_.saved_hour=world_hour_; prefs_.saved_minute=world_minute_; prefs_.saved_weather=world_weather_;
        prefs_.saved_world_speed=world_speed_; store_preferences();
    }
    const bool profile_ready = s.player_valid && available(ActionKind::SetClock) &&
        available(ActionKind::SetWeather) && available(ActionKind::TimeScale) && !s.hold_weather && !s.hold_speed;
    const auto restore_speed_kind = s.hold_speed ? ActionKind::HoldSpeed : ActionKind::TimeScale;
    const auto restore_weather_kind = s.hold_weather ? ActionKind::HoldWeather : ActionKind::ResetWeather;
    const bool restore_ready = s.player_valid && available(ActionKind::PauseClock) &&
        available(restore_speed_kind) && available(restore_weather_kind);
    // Each action keeps the existing interface's validation. Requests are not a transaction.
    const auto submit_profile = [&](const std::array<PlayerAction,3>& requests) {
        weather_cycle_=false;
        int accepted=0;
        for (const auto& request : requests) if (game_->request_player_action(request)) ++accepted;
        player_request_status_ = accepted==3 ? "3 world requests queued" : accepted==0 ? "World requests rejected" : "World profile partially queued";
        if (accepted!=3) notices().push("Not all world requests were accepted; check action status",NoticeTone::Warning);
    };
    ImGui::BeginDisabled(!profile_ready);
    if (ImGui::Button("Apply environment profile",{-1,0})) {
        submit_profile({PlayerAction{ActionKind::SetClock,false,float(world_hour_),float(world_minute_)},
            PlayerAction{ActionKind::SetWeather,false,float(world_weather_)}, PlayerAction{ActionKind::TimeScale,false,world_speed_}});
    }
    ImGui::EndDisabled();
    ImGui::BeginDisabled(!restore_ready);
    if (ImGui::Button("Return world to game control",{-1,0})) {
        world_speed_=1.f;
        submit_profile({PlayerAction{ActionKind::PauseClock,false}, PlayerAction{restore_speed_kind,false,1.f},
            PlayerAction{restore_weather_kind,false}});
    }
    ImGui::EndDisabled();
    note("Profile requests are queued separately; a queued request is not proof of a successful visible change.");
    panels("world_panels", [&] {
        section("Time of day");
        ImGui::BeginDisabled(!available(ActionKind::SetClock));
        ImGui::SetNextItemWidth(-1);
        ImGui::SliderInt("##hour", &world_hour_, 0, 23, "Hour: %02d");
        ImGui::SetNextItemWidth(-1);
        ImGui::SliderInt("##minute", &world_minute_, 0, 59, "Minute: %02d");
        if (ImGui::Button("Apply time", {-1, 0}))
            submit({ActionKind::SetClock, false, float(world_hour_), float(world_minute_)});
        const auto preset = [&](int hour) {
            world_hour_ = hour; world_minute_ = 0;
            submit({ActionKind::SetClock, false, float(hour), 0.f});
        };
        pair_buttons("time_presets1", "Morning", "Noon", [&] { preset(7); }, [&] { preset(12); });
        pair_buttons("time_presets2", "Sunset", "Midnight", [&] { preset(19); }, [&] { preset(0); });
        ImGui::EndDisabled();
        ImGui::BeginDisabled(!available(ActionKind::PauseClock));
        pair_buttons("clock_pause", "Freeze clock", "Resume clock", [&] { submit({ActionKind::PauseClock, true}); },
                     [&] { submit({ActionKind::PauseClock, false}); });
        ImGui::EndDisabled();
        section("Game speed");
        ImGui::BeginDisabled(!available(ActionKind::TimeScale));
        stepper("game_speed", "Time scale", world_speed_, .1f, 1.f, .05f, "%.2fx");
        pair_buttons("game_speed_apply", "Apply speed", "Normal speed", [&] { submit({ActionKind::TimeScale, false, world_speed_}); },
                     [&] { world_speed_ = 1.f; submit({ActionKind::TimeScale, false, 1.f}); });
        ImGui::EndDisabled();
        ImGui::BeginDisabled(!available(ActionKind::TimeScale) || s.hold_speed);
        const auto slow_motion = [&] {
            world_speed_ = world_speed_ < .99f ? 1.f : .25f;
            submit({ActionKind::TimeScale,false,world_speed_});
        };
        const bool slow_clicked = ImGui::Button("Toggle slow motion (F8)",{-1,0});
        if (available(ActionKind::TimeScale) && !s.hold_speed &&
            (slow_clicked || (ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows) && !ImGui::GetIO().WantTextInput && ImGui::IsKeyPressed(ImGuiKey_F8,false)))) slow_motion();
        ImGui::EndDisabled();
        note("F8 works when the World menu has keyboard focus; switches the selected speed between 0.25x and 1x.");
        toggle_row("hold_speed", "Maintain speed", "Reapply selected scale once per second; off resets to 1x", s.hold_speed,
                   available(ActionKind::HoldSpeed), [&](bool v) { submit({ActionKind::HoldSpeed,v,world_speed_}); });
        note("Apply speed is one-shot; maintaining speed may interfere with missions.");
    }, [&] {
        section("Weather");
        ImGui::BeginDisabled(!available(ActionKind::SetWeather));
        ImGui::SetNextItemWidth(-1);
        ImGui::Combo("##weather", &world_weather_, native::weather_labels, static_cast<int>(std::size(native::weather_labels)));
        if (ImGui::Button("Apply weather", {-1, 0}))
            submit({ActionKind::SetWeather, false, float(world_weather_)});
        ImGui::EndDisabled();
        ImGui::BeginDisabled(!available(ActionKind::ResetWeather));
        if (ImGui::Button("Return weather to game", {-1, 0})) submit({ActionKind::ResetWeather});
        ImGui::EndDisabled();
        toggle_row("hold_weather", "Maintain weather", "Reapply selected preset once per second; off returns control", s.hold_weather,
                   available(ActionKind::HoldWeather), [&](bool v) { submit({ActionKind::HoldWeather,v,float(world_weather_)}); });
        const bool cycle_available=visible_ && game_->identity().target==GameTarget::GtaVI &&
            available(ActionKind::SetWeather) && s.player_valid && !s.hold_weather;
        if (!cycle_available) weather_cycle_=false;
        const auto cycle_next = [&] {
            const int next=(world_weather_+1)%int(std::size(native::weather_labels));
            if (game_->request_player_action({ActionKind::SetWeather,false,float(next)})) {
                world_weather_=next;
                player_request_status_="Weather request queued";
            } else {
                weather_cycle_=false;
                player_request_status_="Weather request rejected";
                notices().push("Weather cycle stopped: request refused",NoticeTone::Warning);
            }
        };
        ImGui::BeginDisabled(!cycle_available);
        if (ImGui::Button("Next weather",{-1,0})) { cycle_next(); next_weather_=std::chrono::steady_clock::now()+std::chrono::seconds(weather_cycle_seconds_); }
        if (ImGui::SliderInt("Cycle interval (seconds)",&weather_cycle_seconds_,10,120))
            next_weather_=std::chrono::steady_clock::now()+std::chrono::seconds(weather_cycle_seconds_);
        if (ImGui::Checkbox("Cycle weather while World is open",&weather_cycle_))
            next_weather_=std::chrono::steady_clock::now()+std::chrono::seconds(weather_cycle_seconds_);
        ImGui::EndDisabled();
        if (weather_cycle_ && std::chrono::steady_clock::now()>=next_weather_) {
            cycle_next();
            next_weather_=std::chrono::steady_clock::now()+std::chrono::seconds(weather_cycle_seconds_);
        }
        note("Cycle stops when World closes, weather hold is enabled, or the request is refused. It does not confirm the visible weather effect.");
        section("Rain intensity");
        ImGui::BeginDisabled(!available(ActionKind::SetRain));
        stepper("rain", "Rain intensity", world_rain_, 0.f, 1.f, .25f, "%.2f");
        pair_buttons("rain_apply", "Apply rain", "Rain off", [&] { submit({ActionKind::SetRain, false, world_rain_}); },
                     [&] { world_rain_ = 0.f; submit({ActionKind::SetRain, false, 0.f}); });
        ImGui::EndDisabled();
        note("Offline sandbox. Resume clock, reset speed and hand weather back before missions.");
    });
    section("Action status");
    ImGui::TextWrapped("%s%s%s", player_request_status_, *player_request_status_ ? " | " : "", s.action_status);
    if (!s.writes_enabled) note("Waiting for validated game script callback.");
}

void Dashboard::draw_scripts() {
    if (!scripts_) {
        note("Lua disabled in menu-only diagnostic mode.");
        return;
    }
    constexpr const char* tabs[] = {"Library", "Console"};
    const auto entries = scripts_->entries();
    char total[24]{}, running[24]{};
    std::snprintf(total, sizeof(total), "%zu", entries.size());
    std::snprintf(running, sizeof(running), "%zu", scripts_->running_count());
    metric_pair("SCRIPTS FOUND", total, "RUNNING", running, ImGui::GetColorU32(ImGuiCol_CheckMark));
    tab_row("lua_tabs", tabs, 2, lua_tab_);
    if (lua_tab_ == 1) {
        section("Runtime console");
        const auto& logs = scripts_->logs();
        ImGui::TextDisabled("%zu log entries", logs.size());
        pair_buttons("console_actions", "Copy log", "Clear log", [&] {
            std::string output;
            for (const auto& entry : logs) {
                output += entry;
                output += '\n';
            }
            ImGui::SetClipboardText(output.c_str());
        }, [&] { scripts_->clear_logs(); });
        ImGui::Checkbox("Follow latest output", &lua_follow_log_);
        const float height = std::max(100.f, ImGui::GetContentRegionAvail().y - 8.f);
        if (ImGui::BeginChild("lua_console", {0, height}, ImGuiChildFlags_Borders)) {
            if (logs.empty())
                note("No runtime output yet.");
            for (const auto& entry : logs)
                ImGui::TextWrapped("%s", entry.c_str());
            if (lua_follow_log_ && (logs.size() != lua_log_count_ ||
                                    (!logs.empty() && logs.back() != lua_last_log_)))
                ImGui::SetScrollHereY(1.f);
        }
        ImGui::EndChild();
        lua_log_count_ = logs.size();
        lua_last_log_ = logs.empty() ? std::string{} : logs.back();
        return;
    }
    note("Local Lua 5.4 scripts. Only loaded or explicitly opted-in startup scripts execute.");
    panels("lua_workspace", [&] {
        section("Script library");
        ImGui::SetNextItemWidth(-1);
        if (ImGui::InputTextWithHint("##luasearch", "Search scripts by filename", lua_filter_.InputBuf,
                                     sizeof(lua_filter_.InputBuf)))
            lua_filter_.Build();
        ImGui::Checkbox("Running only", &lua_running_only_);
        const float height = std::clamp(ImGui::GetContentRegionAvail().y * .65f, 120.f, 310.f);
        if (ImGui::BeginListBox("##luafiles", {-1, height})) {
            unsigned shown = 0;
            for (const auto& entry : entries) {
                const auto filename = name(entry.file);
                if ((lua_running_only_ && !entry.running) || !lua_filter_.PassFilter(filename.c_str()))
                    continue;
                ++shown;
                ImGui::PushID(filename.c_str());
                const auto label = filename + (entry.running ? "  [Running]" : "  [Available]") + "###script";
                if (entry.running) ImGui::PushStyleColor(ImGuiCol_Text, ImGui::ColorConvertU32ToFloat4(Green));
                if (ImGui::Selectable(label.c_str(), selected_ == entry.file))
                    selected_ = entry.file;
                if (entry.running) ImGui::PopStyleColor();
                if (ImGui::IsItemHovered())
                    ImGui::SetTooltip("%s | %s", filename.c_str(), entry.status.c_str());
                ImGui::PopID();
            }
            if (!shown)
                note(entries.empty() ? "No .lua files in scripts/." : "No matching scripts.");
            ImGui::EndListBox();
        }
    }, [&] {
        section("Selected script");
        const auto entry = std::find_if(entries.begin(), entries.end(), [&](const auto& item) {
            return item.file == selected_;
        });
        if (entry == entries.end()) {
            if (selected_.empty()) {
                note("Select a script from the library to manage it.");
            } else {
                ImGui::TextWrapped("%s", name(selected_).c_str());
                note("The file is no longer in the library. Stop it if it is still running.");
                if (ImGui::Button("Unload selected script", {-1, 0})) {
                    scripts_->unload(selected_);
                    selected_.clear();
                }
            }
            return;
        }
        ImGui::TextWrapped("%s", name(selected_).c_str());
        bool running_now = entry->running;
        ImGui::TextColored(ImGui::ColorConvertU32ToFloat4(running_now ? Green : Muted), "%s",
                           running_now ? "RUNNING" : "AVAILABLE / NOT RUNNING");
        if (running_now) ImGui::TextDisabled("%zu tasks | %.1f KiB Lua memory", entry->tasks, entry->memory_bytes / 1024.0);
        const auto file = name(selected_);
        auto it = std::find(prefs_.autoload.begin(), prefs_.autoload.end(), file);
        bool startup = it != prefs_.autoload.end();
        ImGui::BeginDisabled(!startup && (prefs_.autoload.size() >= 8 || !valid_script_filename(file)));
        if (ImGui::Checkbox("Load on next startup", &startup)) {
            if (startup) prefs_.autoload.push_back(file);
            else prefs_.autoload.erase(it);
            store_preferences();
        }
        ImGui::EndDisabled();
        ImGui::BeginDisabled(running_now);
        if (ImGui::Button("Load script", {-1, 0}))
            running_now = scripts_->load(selected_);
        ImGui::EndDisabled();
        ImGui::BeginDisabled(!running_now);
        pair_buttons("script_actions", "Unload", "Reload", [&] {
            scripts_->unload(selected_);
            running_now = false;
        }, [&] {
            if (running_now) {
                scripts_->unload(selected_);
                running_now = scripts_->load(selected_);
            }
        });
        ImGui::EndDisabled();
        section("Script controls");
        if (!running_now) {
            note("Load the script to display its controls. Runtime errors appear in Console.");
            return;
        }
        Port port(graphics_, assets_);
        ImGui::PushID("script_controls");
        const auto selected_id = selected_.u8string();
        ImGui::PushID(reinterpret_cast<const char*>(selected_id.c_str()));
        scripts_->draw(selected_, port);
        ImGui::PopID();
        ImGui::PopID();
    });
}

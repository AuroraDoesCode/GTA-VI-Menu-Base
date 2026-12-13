void Dashboard::draw_stats() {
    const auto snapshot = game_->stats_snapshot();
    status_line(snapshot.status, snapshot.available);
    note("Solo story mode only. Back up your save before editing.");

    auto clear_selection = [&] {
        selected_stat_ = {};
        stat_confirm_ = false;
    };
    auto send = [&](const StatRequest& request) {
        const bool queued = game_->request_stat(request);
        stat_request_status_ = queued ? "Request queued" : "Request refused; check native status";
        if (!queued)
            notices().push("Stat request refused", NoticeTone::Warning);
    };
    std::uint32_t base = 0;
    bool good = native::stat_hash(stat_base_, base) && base != 0;
    constexpr const char* categories[] = {"All categories", "Fitness", "Relationship", "Criminal", "Other"};
    constexpr const char* category_keys[] = {"", "fitness", "relationship", "criminal", "other"};
    ImGui::BeginDisabled(snapshot.busy);
    panels("stat_workspace", [&] {
        section("Stat library");
        ImGui::SetNextItemWidth(-1);
        ImGui::Combo("##statcategory", &stat_category_, categories, 5);
        ImGui::SetNextItemWidth(-1);
        if (ImGui::InputTextWithHint("##statsearch", "Search name or hash...", stat_filter_.InputBuf,
                                     sizeof(stat_filter_.InputBuf)))
            stat_filter_.Build();

        unsigned matches = 0;
        const char* selected_name = nullptr;
        for (const auto& item : stat_catalog) {
            if (good && item.hash == base)
                selected_name = item.name;
        }
        const float list_height = std::clamp(ImGui::GetContentRegionAvail().y * .47f, 105.f, 250.f);
        if (ImGui::BeginListBox("##statcatalog", {-1, list_height})) {
            for (const auto& item : stat_catalog) {
                if (stat_category_ && std::string_view(item.category) != category_keys[stat_category_])
                    continue;
                char label[180]{};
                std::snprintf(label, sizeof(label), "%s  [%s]  %08X", item.name, item.category, item.hash);
                if (!stat_filter_.PassFilter(label))
                    continue;
                ++matches;
                ImGui::PushID(static_cast<int>(item.hash));
                if (ImGui::Selectable(item.name, good && base == item.hash)) {
                    std::snprintf(stat_base_, sizeof(stat_base_), "%08X", item.hash);
                    base = item.hash;
                    good = true;
                    selected_name = item.name;
                    clear_selection();
                }
                if (ImGui::IsItemHovered())
                    ImGui::SetTooltip("%s | %08X", item.category, item.hash);
                ImGui::PopID();
            }
            if (!matches)
                note("No matching stats");
            ImGui::EndListBox();
        }
        ImGui::TextDisabled("%u matching names", matches);
        section("Selected stat");
        ImGui::TextWrapped("%s", selected_name ? selected_name : (good ? "Custom stat" : "No stat selected"));
        ImGui::TextDisabled("Base hash (hexadecimal)");
        ImGui::SetNextItemWidth(-1);
        if (ImGui::InputTextWithHint("##statbase", "Enter base hash", stat_base_, sizeof(stat_base_))) {
            good = native::stat_hash(stat_base_, base) && base != 0;
            clear_selection();
        }
        ImGui::BeginDisabled(!snapshot.available || !good);
        if (ImGui::Button("Find live scopes", {-1, 0})) {
            clear_selection();
            send({StatOperation::Find, {base, 0, 0}});
        }
        ImGui::EndDisabled();
    }, [&] {
        section("Live scope");
        const bool scopes_ready = good && snapshot.base == base;
        if (scopes_ready) {
            ImGui::Text("Matching IDs: %u%s", snapshot.count, snapshot.partial ? " (partial scan)" : "");
            if (snapshot.count && ImGui::BeginListBox("##scopes", {-1, 100})) {
                for (unsigned i = 0; i < snapshot.count && i < snapshot.matches.size(); ++i) {
                    const auto id = snapshot.matches[i];
                    int slot = -1;
                    for (int j = 0; j < 5; ++j)
                        if (id.prefix && id.prefix == snapshot.prefixes[j]) {
                            slot = j;
                            break;
                        }
                    char label[100]{};
                    if (slot >= 0)
                        std::snprintf(label, sizeof(label), "P%d | %08X / %08X", slot, id.perm, id.prefix);
                    else
                        std::snprintf(label, sizeof(label), "%s | %08X / %08X",
                                      id.prefix ? "Other" : "Unprefixed", id.perm, id.prefix);
                    ImGui::PushID(static_cast<int>(i));
                    if (ImGui::Selectable(label, selected_stat_ == id)) {
                        selected_stat_ = id;
                        stat_confirm_ = false;
                    }
                    if (ImGui::IsItemHovered())
                        ImGui::SetTooltip("Permission: %08X\nPrefix: %08X", id.perm, id.prefix);
                    ImGui::PopID();
                }
                ImGui::EndListBox();
            }
            if (!snapshot.count)
                note("No matching live scope in the returned results.");
        } else {
            note("Select a stat and find its live scopes first.");
        }
        const bool chosen = scopes_ready && selected_stat_.base == base &&
                            native::stat_member(snapshot, selected_stat_);
        section("Value editor");
        constexpr const char* types[] = {"Integer", "Float", "Boolean"};
        int type = static_cast<int>(stat_type_);
        ImGui::TextDisabled("Value type (must be verified)");
        ImGui::SetNextItemWidth(-1);
        if (ImGui::Combo("##stattype", &type, types, 3)) {
            stat_type_ = static_cast<StatType>(type);
            stat_confirm_ = false;
        }
        ImGui::BeginDisabled(!snapshot.available || !chosen);
        if (ImGui::Button("Read current value", {-1, 0})) {
            stat_confirm_ = false;
            send({StatOperation::Read, selected_stat_, stat_type_});
        }
        ImGui::EndDisabled();
        const bool valid = chosen && snapshot.valid && snapshot.id == selected_stat_ && snapshot.type == stat_type_;
        if (!valid) {
            note("Read the selected scope and type before editing.");
            return;
        }
        if (stat_loaded_token_ != snapshot.token) {
            stat_loaded_token_ = snapshot.token;
            stat_edit_ = snapshot.value;
            stat_confirm_ = false;
        }
        char current[64]{};
        if (stat_type_ == StatType::Integer)
            std::snprintf(current, sizeof(current), "%d", snapshot.value.integer);
        else if (stat_type_ == StatType::Float)
            std::snprintf(current, sizeof(current), "%.6g", snapshot.value.decimal);
        else
            std::snprintf(current, sizeof(current), "%s", snapshot.value.boolean ? "True" : "False");
        ImGui::TextDisabled("Current value");
        ImGui::TextUnformatted(current);
        ImGui::TextDisabled("New value");
        ImGui::SetNextItemWidth(-1);
        bool edited = false;
        if (stat_type_ == StatType::Integer)
            edited = ImGui::InputScalar("##statint", ImGuiDataType_S32, &stat_edit_.integer);
        else if (stat_type_ == StatType::Float)
            edited = ImGui::InputFloat("##statfloat", &stat_edit_.decimal);
        else
            edited = ImGui::Checkbox("Enabled##statbool", &stat_edit_.boolean);
        if (edited)
            stat_confirm_ = false;
        if (ImGui::Button("Reset edit", {-1, 0})) {
            stat_edit_ = snapshot.value;
            stat_confirm_ = false;
        }
        ImGui::Checkbox("Scope and type verified (solo only)", &stat_confirm_);
        ImGui::BeginDisabled(!snapshot.available || !stat_confirm_ ||
                             !native::stat_value_valid(stat_type_, stat_edit_));
        if (ImGui::Button("Apply & verify", {-1, 0})) {
            send({StatOperation::Write, selected_stat_, stat_type_, stat_edit_, snapshot.token});
            stat_confirm_ = false;
        }
        ImGui::EndDisabled();
    });
    ImGui::EndDisabled();
    if (*stat_request_status_)
        note(stat_request_status_);
}

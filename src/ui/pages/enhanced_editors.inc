namespace {
template<class Session>
void preset_controls(Session& editor, char (&name)[97], const char*& status) {
    ImGui::InputText("Preset name",name,sizeof(name));
    if(ImGui::Button("Save preset")) status=editor.save(name)?"Local preset saved":"Invalid name or preset values";
    ImGui::SameLine();
    if(ImGui::Button("Checkpoint draft")) {editor.mark();status="Draft checkpoint saved";}
    ImGui::SameLine();
    if(ImGui::Button("Revert draft")) status=editor.revert()?"Draft restored":"No checkpoint";
    if(ImGui::BeginCombo("Saved presets", "Select preset")) {
        for(const auto& entry:editor.presets.list()) {
            const auto label=entry.category+" / "+entry.name;
            ImGui::PushID(label.c_str());
            if(ImGui::Selectable(label.c_str())) {
                editor.select(entry.name,entry.category); std::snprintf(name,sizeof(name),"%s",entry.name.c_str());status="Local preset loaded";
            }
            ImGui::PopID();
        }
        ImGui::EndCombo();
    }
    if(ImGui::Button("Export presets to clipboard")) {auto text=editor.export_text();ImGui::SetClipboardText(text.c_str());status="Preset data copied";}
    if(ImGui::Button("Import presets from clipboard")) {const char* text=ImGui::GetClipboardText();status=text&&editor.import_text(text)?"Local catalogue replaced":"Import refused; existing presets retained";}
    if(*status) note(status);
}
void edit_rgb(const char* label, enhanced::features::vehicle::RGB& c) {
    int rgb[]{c.r,c.g,c.b};
    if(ImGui::SliderInt3(label,rgb,0,255)) c={rgb[0],rgb[1],rgb[2]};
}
}
void Dashboard::draw_enhanced_wardrobe(const GameSnapshot& s) {
    using namespace enhanced::features::player;
    auto& editor=enhanced_outfits_;auto& d=editor.draft;
    section("Wardrobe", "Capture and apply complete clothing/prop outfits for the same model. Re-read after external changes.");
    ImGui::BeginDisabled(!game_||!s.writes_enabled||!s.outfit_available||s.in_vehicle||s.player_stream_busy);
    if(ImGui::Button("Capture current outfit"))enhanced_outfit_status_=game_->request_player_action({ActionKind::CaptureOutfit})?"Capture queued; wait for readback then copy capture":"Capture rejected";
    ImGui::BeginDisabled(!s.captured_outfit.model||s.captured_outfit.model!=s.model);
    ImGui::SameLine();if(ImGui::Button("Copy last capture to draft")){editor.mark();d=s.captured_outfit;enhanced_outfit_status_="Captured outfit copied to draft";}
    ImGui::EndDisabled();
    ImGui::BeginDisabled(d.model!=s.model||!OutfitCodec::valid(d));
    if(ImGui::Button("Apply draft to current character")){PlayerAction a{ActionKind::ApplyOutfit};a.outfit=d;enhanced_outfit_status_=game_->request_player_action(a)?"Outfit queued; check action readback":"Outfit rejected";}
    ImGui::EndDisabled();ImGui::EndDisabled();
    if(s.captured_outfit.model)ImGui::Text("Last captured model: %08X",s.captured_outfit.model);
    ImGui::TextWrapped("%s",s.action_status);
    note("Application preflights changed slots. Game rejection during application can leave earlier changes applied; capture the original first.");
    ImGui::InputScalar("Model hash (hex)",ImGuiDataType_U32,&d.model,nullptr,nullptr,"%08X",ImGuiInputTextFlags_CharsHexadecimal);
    ImGui::BeginDisabled(!s.player_valid || !s.model);
    if(ImGui::Button("Use current model ID")) {editor.mark();d.model=s.model;}
    ImGui::EndDisabled();
    ImGui::Checkbox("Include hair in preset",&d.include_hair);
    if(ImGui::CollapsingHeader("Clothing components",ImGuiTreeNodeFlags_DefaultOpen)) {
        for(std::size_t i=0;i<d.components.size();++i) {
            ImGui::PushID(static_cast<int>(i));auto c=d.components[i];
            if(ImGui::TreeNode(component_labels[i].data())) {
                bool changed=ImGui::InputInt("Drawable",&c.drawable);changed|=ImGui::InputInt("Texture",&c.texture);changed|=ImGui::SliderInt("Palette",&c.palette,0,3);
                if(changed) edit_component(d,i,c.drawable,c.texture,c.palette,{65535,65535});
                ImGui::TreePop();
            }ImGui::PopID();
        }
    }
    if(ImGui::CollapsingHeader("Accessories / props")) {
        for(std::size_t i=0;i<d.props.size();++i) {
            if(prop_labels[i].empty())continue;
            ImGui::PushID(static_cast<int>(i)+100);auto p=d.props[i];
            if(ImGui::TreeNode(prop_labels[i].data())) {
                bool changed=ImGui::InputInt("Drawable (-1 removes)",&p.drawable);changed|=ImGui::InputInt("Texture",&p.texture);
                if(changed)edit_prop(d,i,p.drawable,p.texture,{65535,65535});
                ImGui::TreePop();
            }ImGui::PopID();
        }
    }
    note("Numeric draft limits are serialization limits; the backend validates actual variation counts when applying.");
    const auto path=assets_.parent_path()/(game_&&game_->identity().target==GameTarget::GtaVLegacy?"legacy-outfits.cfg":"enhanced-outfits.cfg");
    if(!v_outfits_read_attempted_){v_outfits_read_attempted_=true;v_outfits_loaded_=v_player::load_outfits(path,editor.presets);}
    if(!v_outfits_loaded_)note("Outfit library load failed. Existing disk file is protected from overwrite.");
    preset_controls(editor,enhanced_outfit_name_,enhanced_outfit_status_);
    ImGui::BeginDisabled(!v_outfits_loaded_);
    if(ImGui::Button("Save outfit library to disk"))enhanced_outfit_status_=v_player::save_outfits(path,editor.presets)?"Outfit library saved to disk":"Outfit library save failed";
    ImGui::EndDisabled();
    if(ImGui::Button("Reload outfit library from disk")){v_outfits_loaded_=v_player::load_outfits(path,editor.presets);enhanced_outfit_status_=v_outfits_loaded_?"Disk library loaded":"Load failed; previous in-memory library retained";}
    ImGui::InputText("New preset name",v_outfit_new_name_,sizeof(v_outfit_new_name_));
    if(ImGui::Button("Rename local preset")){if(editor.presets.rename("Local",enhanced_outfit_name_,"Local",v_outfit_new_name_)){std::snprintf(enhanced_outfit_name_,sizeof(enhanced_outfit_name_),"%s",v_outfit_new_name_);enhanced_outfit_status_="Preset renamed; save library to persist";}else enhanced_outfit_status_="Rename refused";}
    ImGui::SameLine();if(ImGui::Button("Delete selected local preset"))enhanced_outfit_status_=editor.presets.erase("Local",enhanced_outfit_name_)?"Preset deleted; save library to persist":"Preset not found";
    if(*enhanced_outfit_status_)note(enhanced_outfit_status_);
}
void Dashboard::draw_enhanced_customization(const GameSnapshot& s) {
    auto& editor=enhanced_vehicle_presets_;auto& d=editor.draft;
    section("Vehicle customization", "Local configuration editor. Does not change your current vehicle.");
    ImGui::InputScalar("Model hash (hex)",ImGuiDataType_U32,&d.model,nullptr,nullptr,"%08X",ImGuiInputTextFlags_CharsHexadecimal);
    ImGui::BeginDisabled(!s.vehicle_valid||!s.vehicle_model||s.vehicle_model>0xffffffffULL);
    if(ImGui::Button("Use current vehicle model ID")){editor.mark();d.model=static_cast<std::uint32_t>(s.vehicle_model);}
    ImGui::EndDisabled();
    if(ImGui::CollapsingHeader("Paint & lighting",ImGuiTreeNodeFlags_DefaultOpen)) {
        ImGui::Checkbox("Custom primary",&d.use_custom_primary);edit_rgb("Primary RGB",d.custom_primary);
        ImGui::Checkbox("Custom secondary",&d.use_custom_secondary);edit_rgb("Secondary RGB",d.custom_secondary);
        edit_rgb("Neon RGB",d.neon);const char* labels[]{"Left","Right","Front","Back"};
        for(int i=0;i<4;++i)ImGui::Checkbox(labels[i],&d.neon_enabled[i]);
        ImGui::SliderInt("Headlight colour",&d.headlight,-1,65535);
        for(auto field: {std::pair{"Primary paint ID",&d.primary},std::pair{"Secondary paint ID",&d.secondary},std::pair{"Pearlescent ID",&d.pearlescent},std::pair{"Wheel colour ID",&d.wheel_color}})
            ImGui::SliderInt(field.first,field.second,0,65535);
    }
    if(ImGui::CollapsingHeader("Bodywork & wheels")) {
        ImGui::SliderInt("Wheel type",&d.wheel_type,0,12);ImGui::SliderInt("Livery",&d.livery,-1,65535);ImGui::SliderInt("Window tint",&d.tint,0,6);
        char plate[9]{};std::snprintf(plate,sizeof(plate),"%s",d.plate.c_str());
        if(ImGui::InputText("Plate",plate,sizeof(plate))) enhanced::features::vehicle::set_plate(d,plate);
        ImGui::SliderInt("Plate style",&d.plate_style,0,12);
        for(std::size_t i=0;i<d.mods.size();++i){ImGui::PushID(static_cast<int>(i));char label[32];std::snprintf(label,sizeof(label),"Mod slot %zu",i);if(ImGui::InputInt(label,&d.mods[i]))d.mods[i]=std::clamp(d.mods[i],-1,65535);ImGui::PopID();}
        for(std::size_t i=0;i<d.extras.size();++i){ImGui::PushID(static_cast<int>(i)+100);char label[32];std::snprintf(label,sizeof(label),"Extra %zu",i);ImGui::Checkbox(label,&d.extras[i]);ImGui::PopID();}
    }
    note("Available modifications vary by model; IDs are not live-validated.");
    preset_controls(editor,enhanced_vehicle_name_,enhanced_vehicle_status_);
}
void Dashboard::draw_enhanced_activities() {
    using namespace enhanced::features::player;
    section("Activities", "Catalogue clips and walking styles stream asynchronously on both GTA V editions. Some identifiers may be unavailable for the current game/model.");
    const auto live=game_?game_->snapshot():GameSnapshot{};
    const char* kinds[]{"Clips","Scenarios","Walking styles"};
    if(ImGui::Combo("Activity type",&enhanced_activity_kind_,kinds,3))enhanced_activity_selected_=-1;
    if(ImGui::InputTextWithHint("##activity_search","Search names, IDs, clips",enhanced_activity_search_,sizeof(enhanced_activity_search_)))enhanced_activity_selected_=-1;
    if(ImGui::BeginChild("enhanced_activity_list",{0,220},ImGuiChildFlags_Borders)) {
        for(std::size_t i=0;i<activities.size();++i){const auto& a=activities[i];if(static_cast<int>(a.kind)!=enhanced_activity_kind_||!matches_activity(a,enhanced_activity_search_))continue;
            ImGui::PushID(static_cast<int>(i));if(ImGui::Selectable(a.name.data(),enhanced_activity_selected_==static_cast<int>(i)))enhanced_activity_selected_=static_cast<int>(i);ImGui::PopID();}
    }ImGui::EndChild();
    if(enhanced_activity_selected_>=0&&static_cast<std::size_t>(enhanced_activity_selected_)<activities.size()) {
        const auto& a=activities[enhanced_activity_selected_];ImGui::TextWrapped("%s",a.name.data());ImGui::TextWrapped("Identifier: %s",a.identifier.data());
        if(!a.clip.empty()){ImGui::TextWrapped("Clip: %s",a.clip.data());ImGui::Text("Duration: %d ms | Flags: %d",a.duration_ms,a.flags);}
        if(a.kind==ActivityKind::Scenario){ImGui::BeginDisabled(!game_||!live.writes_enabled||!live.scenario_playback_available||live.in_vehicle);
            if(ImGui::Button("Play scenario"))player_request_status_=game_->request_animation_action({AnimationActionKind::PlayScenario,v_player::scenario_hash(a.identifier)})?"Scenario queued":"Scenario rejected";ImGui::EndDisabled();}
        if(a.kind==ActivityKind::Clip||a.kind==ActivityKind::Walk){
            const bool clip=a.kind==ActivityKind::Clip;
            if(clip){
                ImGui::Checkbox("Override catalogue playback",&clip_playback_.custom);
                if(clip_playback_.custom){
                    bool indefinite=clip_playback_.duration_ms==-1;
                    if(ImGui::Checkbox("Indefinite duration",&indefinite))clip_playback_.duration_ms=indefinite?-1:5000;
                    if(!indefinite)ImGui::SliderInt("Duration (ms)",&clip_playback_.duration_ms,100,600000);
                    ImGui::SliderFloat("Playback rate",&clip_playback_.rate,.1f,1.f,"%.2f");
                    ImGui::Checkbox("Loop",&clip_playback_.loop);
                }
            }
            ImGui::BeginDisabled(!game_||!live.writes_enabled||live.in_vehicle||live.player_stream_busy||(clip?!live.clip_available:!live.walk_available));
            if(ImGui::Button(clip?"Play animation clip":"Apply walking style")){
                PlayerAction request{clip?ActionKind::PlayClip:ActionKind::ApplyWalkingStyle,false,float(enhanced_activity_selected_)};
                if(clip)request.playback=clip_playback_;
                player_request_status_=game_->request_player_action(request)?"Activity queued":"Activity rejected";
            }ImGui::EndDisabled();}
        if(ImGui::Button("Copy identifier"))ImGui::SetClipboardText(a.identifier.data());
        if(!a.clip.empty()){ImGui::SameLine();if(ImGui::Button("Copy clip"))ImGui::SetClipboardText(a.clip.data());}
    }
    ImGui::BeginDisabled(!game_||!live.writes_enabled||!live.animation_stop_available||live.in_vehicle);
    if(ImGui::Button("Stop scenario"))player_request_status_=game_->request_animation_action({AnimationActionKind::Stop})?"Stop queued":"Stop rejected";ImGui::EndDisabled();
    ImGui::BeginDisabled(!game_||!live.writes_enabled||live.in_vehicle||live.player_stream_busy||!live.clip_available);
    if(ImGui::Button("Stop last Aurora clip"))player_request_status_=game_->request_player_action({ActionKind::StopClip})?"Clip stop queued":"No matching Aurora clip to stop";ImGui::EndDisabled();
    ImGui::BeginDisabled(!game_||!live.writes_enabled||live.in_vehicle||live.player_stream_busy||!live.walk_available);
    if(ImGui::Button("Reset walking style"))player_request_status_=game_->request_player_action({ActionKind::ResetWalkingStyle})?"Reset queued":"Reset rejected";ImGui::EndDisabled();
    ImGui::BeginDisabled(!game_||!live.player_stream_busy);if(ImGui::Button("Cancel streaming request##activity"))game_->request_player_action({ActionKind::CancelPlayerStream});ImGui::EndDisabled();
    ImGui::TextWrapped("%s",live.player_stream_status);
}

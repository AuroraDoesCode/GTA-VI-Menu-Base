void Dashboard::draw_vi_appearance_profiles() {
    using namespace vi::appearance;
    auto& e=vi_appearance_; auto& d=e.draft;
    const auto path=assets_.parent_path()/"vi-appearance-profiles.cfg";
    section("MetaPed appearance profiles", "Live single-item wardrobe for supported GTA VI builds; other profile edits remain local.");
    if(!vi_appearance_read_attempted_) {
        vi_appearance_read_attempted_=true;
        vi_appearance_loaded_=load(path,e.presets);
    }
    if(!vi_appearance_loaded_) note("Profile library could not be read. Saving is disabled to preserve it.");
    if(ImGui::Button("Reload saved profiles")) {
        vi_appearance_loaded_=load(path,e.presets);
        vi_appearance_status_=vi_appearance_loaded_?"Library loaded":"Library read failed";
    }
    if(ImGui::Button("New draft")){e.mark();d={};vi_appearance_name_[0]='\0';}
    ImGui::SameLine();if(ImGui::Button("Checkpoint"))e.mark();
    ImGui::SameLine();if(ImGui::Button("Revert draft"))e.revert();
    const auto snapshot=game_&&game_->identity().target==GameTarget::GtaVI?game_->snapshot():GameSnapshot{};
    ImGui::BeginDisabled(!snapshot.player_valid||!snapshot.vi_model_key);
    if(ImGui::Button("Use current model key (only)")){e.mark();d.model=snapshot.vi_model_key;}
    ImGui::EndDisabled();
    ImGui::InputScalar("Model key (hex)",ImGuiDataType_U64,&d.model,nullptr,nullptr,"%016llX",ImGuiInputTextFlags_CharsHexadecimal);
    if(const auto* row=vi::ped_catalogue::find(d.model)) ImGui::TextUnformatted(row->name().data());
    ImGui::InputScalar("Appearance donor (hex)",ImGuiDataType_U64,&d.donor,nullptr,nullptr,"%016llX",ImGuiInputTextFlags_CharsHexadecimal);
    ImGui::InputScalar("Base outfit hash",ImGuiDataType_U32,&d.outfit,nullptr,nullptr,"%08X",ImGuiInputTextFlags_CharsHexadecimal);
    ImGui::InputScalar("Outfit seed",ImGuiDataType_U32,&d.seed);
    ImGui::InputScalar("MetaPed type (255 = unknown)",ImGuiDataType_U32,&d.metaped_type);
    if(ImGui::CollapsingHeader("Physique and hair",ImGuiTreeNodeFlags_DefaultOpen)) {
        ImGui::SliderFloat("Body fat",&d.fat,-1.f,1.f);
        ImGui::SliderFloat("Body muscle",&d.muscle,-.5f,1.f);
        ImGui::InputScalar("Height cm (0 = unchanged)",ImGuiDataType_U32,&d.height_cm);
        ImGui::SliderFloat("Scale",&d.scale,.45f,2.f);
        ImGui::InputScalar("Primary hair hash",ImGuiDataType_U32,&d.primary_hair,nullptr,nullptr,"%08X",ImGuiInputTextFlags_CharsHexadecimal);
        ImGui::InputScalar("Secondary hair hash",ImGuiDataType_U32,&d.secondary_hair,nullptr,nullptr,"%08X",ImGuiInputTextFlags_CharsHexadecimal);
    }
    if(ImGui::CollapsingHeader("Stacked clothing items")) {
        ImGui::BeginDisabled(d.items.size()>=max_parts);
        if(ImGui::Button("Add clothing item"))d.items.emplace_back();
        ImGui::EndDisabled();
        for(std::size_t i=0;i<d.items.size();) {
            ImGui::PushID(static_cast<int>(i));auto& part=d.items[i];
            ImGui::InputScalar("Item",ImGuiDataType_U32,&part.item,nullptr,nullptr,"%08X",ImGuiInputTextFlags_CharsHexadecimal);
            ImGui::InputScalar("Variation",ImGuiDataType_U32,&part.variation,nullptr,nullptr,"%08X",ImGuiInputTextFlags_CharsHexadecimal);
            const bool remove=ImGui::Button("Remove item");ImGui::PopID();
            if(remove)d.items.erase(d.items.begin()+static_cast<std::ptrdiff_t>(i));else ++i;
        }
    }
    if(ImGui::CollapsingHeader("Granular morphs")) {
        ImGui::BeginDisabled(d.morphs.size()>=max_morphs);
        if(ImGui::Button("Add morph"))d.morphs.emplace_back();
        ImGui::EndDisabled();
        for(std::size_t i=0;i<d.morphs.size();) {
            ImGui::PushID(static_cast<int>(i)+1000);auto& morph=d.morphs[i];
            ImGui::InputScalar("Expression",ImGuiDataType_U32,&morph.expression,nullptr,nullptr,"%08X",ImGuiInputTextFlags_CharsHexadecimal);
            ImGui::SliderFloat("Value",&morph.value,-2.f,2.5f);
            const bool remove=ImGui::Button("Remove morph");ImGui::PopID();
            if(remove)d.morphs.erase(d.morphs.begin()+static_cast<std::ptrdiff_t>(i));else ++i;
        }
    }
    if(ImGui::Button("Open live wardrobe")){page_=1;player_group_=2;player_tab_=0;}
    if(ImGui::CollapsingHeader("Named appearance reference catalogue")) {
        namespace ar=vi::appearance_reference;
        const char* kinds[]={"Models", "Base outfits", "Clothing / grooming", "Tattoos", "Body morphs"};
        const char* genders[]={"All", "Female / shared", "Male / shared"};
        vi_appearance_reference_dirty_ |= ImGui::Combo("Reference type",&vi_appearance_reference_kind_,kinds,5);
        if(vi_appearance_reference_kind_==0) {
            note("Models now share the merged Ped catalogue. Selecting a model there retains the existing local draft.");
            if(ImGui::Button("Browse models")) {page_=14;sandbox_tab_=ui::SandboxPeds;ped_dirty_=true;}
        } else {
        vi_appearance_reference_dirty_ |= ImGui::Combo("Catalogue gender",&vi_appearance_reference_gender_,genders,3);
        vi_appearance_reference_dirty_ |= ImGui::InputTextWithHint("##appearance_reference_search","Search name, group or model",vi_appearance_reference_query_,sizeof(vi_appearance_reference_query_));
        if(vi_appearance_reference_dirty_) {
            vi_appearance_reference_matches_=ar::search(static_cast<ar::Kind>(vi_appearance_reference_kind_),vi_appearance_reference_query_,vi_appearance_reference_gender_==1?"F":vi_appearance_reference_gender_==2?"M":"");
            vi_appearance_reference_dirty_=false;
        }
        ImGui::Text("%zu reference matches",vi_appearance_reference_matches_.size());
        if(ImGui::BeginChild("##appearance_named_results",{0,220},ImGuiChildFlags_Borders)) {
            ImGuiListClipper clipper;
            clipper.Begin(static_cast<int>(vi_appearance_reference_matches_.size()));
            while(clipper.Step()) for(int i=clipper.DisplayStart;i<clipper.DisplayEnd;++i) {
                const auto index=vi_appearance_reference_matches_[i];
                const auto& r=ar::rows[index];
                ImGui::PushID(static_cast<int>(index));
                const auto label=std::string(r.name)+" / "+std::string(r.group);
                if(ImGui::Selectable(label.c_str())) {
                    if(ar::live_clothing(r)){
                        vi_live_wardrobe_item_=static_cast<std::uint32_t>(r.key);
                        const auto key=vi::catalogue_search::hex_key(r.key,false);
                        std::snprintf(vi_live_wardrobe_query_,sizeof(vi_live_wardrobe_query_),"%s",key.data());
                        vi_live_wardrobe_gender_=0;vi_live_wardrobe_category_=0;vi_live_wardrobe_dirty_=true;
                    }
                    auto next=d;
                    if(ar::add_to_draft(next,r)) {e.mark();d=std::move(next);vi_appearance_status_="Reference added to local draft";}
                    else vi_appearance_status_="Reference rejected: duplicate, invalid draft, or profile limit";
                }
                if(ImGui::IsItemHovered()) {
                    ImGui::BeginTooltip();
                    ImGui::Text("Key: %016llX",static_cast<unsigned long long>(r.key));
                    ImGui::Text("Category: %08X / Variation: %08X",r.category,r.variation);
                    if(!r.detail.empty()) ImGui::TextUnformatted(r.detail.data());
                    if(!r.gender.empty()) ImGui::Text("Gender: %s",r.gender.data());
                    if(r.kind==ar::Kind::Morph) ImGui::Text("Reference range: %.2f to %.2f",r.min,r.max);
                    ImGui::EndTooltip();
                }
                ImGui::PopID();
            }
        }
        ImGui::EndChild();
        note("Select a reference to edit the draft and, for eligible clothing, select a live equip target. Gender filtering is descriptive only; the game builds the live key for the current body.");
        }
    }
    ImGui::InputText("Profile name",vi_appearance_name_,sizeof(vi_appearance_name_));
    ImGui::BeginDisabled(!vi_appearance_loaded_||!valid(d));
    if(ImGui::Button("Save / replace named profile")) {
        auto next=e.presets;
        if(next.put("Local",vi_appearance_name_,d)&&save(path,next)){e.presets=std::move(next);vi_appearance_status_="Profile saved";}
        else vi_appearance_status_="Save failed; library unchanged";
    }
    ImGui::EndDisabled();
    if(ImGui::BeginCombo("Saved profiles","Select profile")) {
        for(const auto& entry:e.presets.list()) {
            const auto label=entry.category+" / "+entry.name;
            if(ImGui::Selectable(label.c_str())) {
                e.select(entry.name,entry.category);
                std::snprintf(vi_appearance_name_,sizeof(vi_appearance_name_),"%s",entry.name.c_str());
                vi_appearance_status_="Profile loaded into draft";
            }
        }
        ImGui::EndCombo();
    }
    if(ImGui::Button("Copy profile library")) {auto text=e.export_text();ImGui::SetClipboardText(text.c_str());}
    ImGui::BeginDisabled(!vi_appearance_loaded_);
    if(ImGui::Button("Import Aurora profiles from clipboard (merge)")) {
        const char* text=ImGui::GetClipboardText();
        Library incoming;auto next=e.presets;
        bool ok=false;
        if(text && std::strlen(text)<=4*1024*1024) {
            std::string normalized(text);
            for(std::size_t pos=0;(pos=normalized.find("\r\n",pos))!=std::string::npos;) normalized.erase(pos,1);
            std::istringstream in(normalized);ok=incoming.load(in);
            if(ok)for(const auto& entry:incoming.list()) {
                if(next.find(entry.category,entry.name)||!next.put(entry.category,entry.name,entry.value)){ok=false;break;}
            }
        }
        if(ok&&save(path,next)){e.presets=std::move(next);vi_appearance_status_="Profiles merged and saved";}
        else vi_appearance_status_="Import failed or duplicate name; library unchanged";
    }
    ImGui::EndDisabled();
    note("Convert compatible external outfit JSON with tools/import_vi_outfits.py, then copy the generated Aurora text here. Model keys and outfit identifiers are stored without truncation.");
    if(!valid(d)) note("Invalid draft: check height, item hashes, duplicate entries and expression values.");
    if(*vi_appearance_status_)note(vi_appearance_status_);
}

void Dashboard::draw_vi_live_wardrobe() {
    namespace ar=vi::appearance_reference;
    section("Clothing & accessories");
    const auto live=game_&&game_->identity().target==GameTarget::GtaVI?game_->vi_wardrobe_status():vi::wardrobe::Status{};
    if(!live.available)note(live.message);
    constexpr const char* genders[]={"All genders","Female / shared","Male / shared"};
    constexpr const char* cats[]={"All categories","shoes","hats","tshirts","pants","shades","jackets","tanktops","shorts","shirts","masks","bags","dress","watches","sweatshirts","skirts","gloves"};
    ImGui::SetNextItemWidth(-1.f);
    vi_live_wardrobe_dirty_|=ImGui::InputTextWithHint("##vi_live_search","Search clothing, category or hash",vi_live_wardrobe_query_,sizeof(vi_live_wardrobe_query_));
    const float filter_width=ImGui::GetContentRegionAvail().x;
    const bool wide=filter_width>=440.f;
    const float filter_half=wide?(filter_width-ImGui::GetStyle().ItemSpacing.x)*0.5f:-1.f;
    ImGui::SetNextItemWidth(filter_half);
    vi_live_wardrobe_dirty_|=ImGui::Combo("##wardrobe_gender",&vi_live_wardrobe_gender_,genders,3);
    if(wide)ImGui::SameLine();
    ImGui::SetNextItemWidth(filter_half);
    vi_live_wardrobe_dirty_|=ImGui::Combo("##wardrobe_category",&vi_live_wardrobe_category_,cats,17);
    if(vi_live_wardrobe_dirty_) {
        vi_live_wardrobe_matches_.clear();
        for(auto i:ar::search(ar::Kind::Clothing,vi_live_wardrobe_query_,vi_live_wardrobe_gender_==1?"F":vi_live_wardrobe_gender_==2?"M":"")) {
            const auto& r=ar::rows[i];
            if(ar::live_clothing(r)&&(!vi_live_wardrobe_category_||r.group==cats[vi_live_wardrobe_category_]))vi_live_wardrobe_matches_.push_back(i);
        }
        if(std::none_of(vi_live_wardrobe_matches_.begin(),vi_live_wardrobe_matches_.end(),[&](std::size_t i){return ar::rows[i].key==vi_live_wardrobe_item_;}))vi_live_wardrobe_item_=0;
        vi_live_wardrobe_dirty_=false;
    }
    ImGui::Text("%zu matching clothing entries",vi_live_wardrobe_matches_.size());
    if(ImGui::BeginChild("##vi_live_wardrobe_results",{0,std::max(100.f,ImGui::GetContentRegionAvail().y-145.f)},ImGuiChildFlags_Borders)) {
        ImGuiListClipper clipper;clipper.Begin(static_cast<int>(vi_live_wardrobe_matches_.size()));
        while(clipper.Step())for(int i=clipper.DisplayStart;i<clipper.DisplayEnd;++i){
            const auto index=vi_live_wardrobe_matches_[i];const auto& r=ar::rows[index];
            ImGui::PushID(static_cast<int>(index));
            const auto label=std::string(r.name)+" / "+std::string(r.gender);
            if(ImGui::Selectable(label.c_str(),vi_live_wardrobe_item_==r.key))vi_live_wardrobe_item_=static_cast<std::uint32_t>(r.key);
            if(ImGui::IsItemHovered())ImGui::SetTooltip("%s | %08X",r.group.data(),static_cast<unsigned>(r.key));
            ImGui::PopID();
        }
    }
    ImGui::EndChild();
    if(const auto* selected=ar::live_clothing(vi_live_wardrobe_item_))ImGui::TextWrapped("Selected: %s",selected->name.data());
    ImGui::BeginDisabled(!live.available||live.busy||!vi_live_wardrobe_item_);
    if(ImGui::Button("Equip selected item",{-1,0})) {
        if(!game_->request_vi_wardrobe({vi_live_wardrobe_item_}))notices().push("Wardrobe request refused",NoticeTone::Warning);
    }
    ImGui::EndDisabled();
    if(live.available) {
        if(live.item) {
            const auto* last=ar::live_clothing(live.item);
            ImGui::TextWrapped("Last request: %s",last?last->name.data():"Unknown item");
        }
        note(live.message);
    }
    note("On foot only; clothing may layer over existing items.");
    if(page_!=1&&ImGui::Button("Saved profiles")){page_=1;player_group_=2;player_tab_=1;}
}

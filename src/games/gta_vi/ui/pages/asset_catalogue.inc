void Dashboard::draw_asset_catalogue(int catalogue_page) {
    const int view=catalogue_page<0?page_:catalogue_page;
    const char* filename=view==16?"objects.txt":view==17?"items.txt":view==18?"missions.txt":view==20?"vehicle_parts.txt":"animation_dicts.txt";
    bool changed=asset_page_!=view;
    if(changed){
        asset_page_=view;asset_query_[0]=0;asset_catalogue_={};asset_matches_.clear();asset_category_=0;asset_selected_=-1;
        std::ifstream input(assets_/"catalogues"/filename);
        asset_read_ok_=asset_catalogue_.load(input,view==19);
    }
    const bool items=view==17 && game_ && game_->identity().target==GameTarget::GtaVI;
    const auto item_sample=items?game_->snapshot():GameSnapshot{};
    section(view==20?"Named vehicle parts":ui::nav_page(view)->label,view==20?"Search part names and hashes. Compatibility and installation are not verified.":items?"Give selected consumables to the current story character. Other items are reference only.":"Reference only: these records are not verified gameplay actions.");
    if(items){
        if(item_sample.item_grant_hash)ImGui::TextWrapped("%08X x%u: %s",item_sample.item_grant_hash,item_sample.item_grant_quantity,item_sample.item_grant_status);
        else note(item_sample.item_grant_available?"Select an item to give.":item_sample.item_grant_status);
        if(item_sample.item_grant_before>=0){if(item_sample.item_grant_after>=0)ImGui::Text("Inventory count: %d -> %d",item_sample.item_grant_before,item_sample.item_grant_after);else ImGui::Text("Inventory count before: %d",item_sample.item_grant_before);}
    }
    if(!asset_read_ok_) {note("Catalogue file missing, malformed or unreadable. Copy assets/catalogues from the source package.");if(ImGui::Button("Retry loading"))asset_page_=-1;return;}
    changed |= ImGui::InputTextWithHint("##asset_search","Search names, identifiers or categories",asset_query_,sizeof(asset_query_));
    const auto& categories=asset_catalogue_.categories;
    if(ImGui::BeginCombo("Category##assets",asset_category_?categories[asset_category_-1].c_str():"All categories")){
        if(ImGui::Selectable("All categories",asset_category_==0)){asset_category_=0;changed=true;}
        for(std::size_t i=0;i<categories.size();++i){ImGui::PushID(static_cast<int>(i));if(ImGui::Selectable(categories[i].c_str(),asset_category_==i+1)){asset_category_=i+1;changed=true;}ImGui::PopID();}
        ImGui::EndCombo();
    }
    if(changed){asset_matches_=asset_catalogue_.search(asset_query_,asset_category_?std::string_view(categories[asset_category_-1]):std::string_view{});asset_selected_=-1;item_request_refused_=false;}
    ImGui::Text("%zu / %zu records",asset_matches_.size(),asset_catalogue_.rows.size());
    if(view==16)note("Drawable and fragment names are not necessarily spawnable objects.");
    if(ImGui::BeginChild("asset_results",{0,std::max(100.f,ImGui::GetContentRegionAvail().y-(items?200.f:125.f))},ImGuiChildFlags_Borders)){
        if(changed)ImGui::SetScrollY(0);
        ImGuiListClipper clipper;clipper.Begin(static_cast<int>(asset_matches_.size()));
        while(clipper.Step())for(int i=clipper.DisplayStart;i<clipper.DisplayEnd;++i){const auto index=asset_matches_[i];const auto& row=asset_catalogue_.rows[index];ImGui::PushID(static_cast<int>(index));if(ImGui::Selectable(row.text.c_str(),asset_selected_==static_cast<int>(index))){asset_selected_=static_cast<int>(index);item_request_refused_=false;}ImGui::PopID();}
    }ImGui::EndChild();
    if(asset_selected_>=0){
        const auto& row=asset_catalogue_.rows[static_cast<std::size_t>(asset_selected_)];
        ImGui::TextWrapped("%s",row.text.c_str());
        if(ImGui::Button("Copy name")){const std::string name(row.name());ImGui::SetClipboardText(name.c_str());}
        ImGui::SameLine();if(ImGui::Button("Copy full record"))ImGui::SetClipboardText(row.text.c_str());
        if(items){
            const auto hash=vi::inventory::parse_hash(row.text);
            if(vi::inventory::allowed(hash,1)){
                ImGui::SliderInt("Quantity##give_item",&item_quantity_,1,static_cast<int>(vi::inventory::max_quantity));
                ImGui::BeginDisabled(!item_sample.item_grant_available);
                if(ImGui::Button("Give selected item",{-1,0}))item_request_refused_=!game_->request_item_grant(hash,static_cast<unsigned>(item_quantity_));
                ImGui::EndDisabled();
                if(item_request_refused_)note("Request refused; check character and inventory task status.");
                note("Game inventory limits apply. Wait briefly for inventory readiness. Transactions are never retried after submission; success requires item-count verification.");
            }else note("Reference only: no grant path enabled for this item.");
        }
    }else note("Select a record to inspect and copy it.");
}

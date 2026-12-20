#include "ui/menu.hpp"
#include "ui/theme.hpp"
#include "ui/navigation.hpp"
#include "ui/dashboard_layout.hpp"
#include "core/branding.hpp"
#include "game/catalog.hpp"
#include "game/iv_game.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cctype>
#include <initializer_list>
#include <iterator>
#include <string>

namespace iv {
namespace {
template<class Arr>
void combo(const char* label,int& selected,const Arr& items) {
    selected = std::clamp(selected,0,static_cast<int>(items.size())-1);
    if (ImGui::BeginCombo(label, items[selected])) {
        for (int i=0;i<static_cast<int>(items.size());++i) {
            if (ImGui::Selectable(items[i],selected==i)) selected=i;
            if (selected==i) ImGui::SetItemDefaultFocus();
        }
        ImGui::EndCombo();
    }
}
}
void Menu::speedometer(const View& v) {
    using namespace aurora;
    const auto& p=v.player;
    const auto& s=v.advanced.studio;
    const bool train=s.trainDriverSerial!=0;
    if(!p.ready||(!train&&(!p.car||!std::isfinite(p.carSpeed)))) return;
    std::optional<float> speed=p.carSpeed;
    if(train) {
        const auto t=std::find_if(s.trains.begin(),s.trains.end(),[&](auto& t){return t.serial==s.trainDriverSerial;});
        speed=t==s.trains.end()?std::nullopt:t->measured;
    }
    const bool speedKnown=TrainMotion::validSample(speed);
    const auto ds=ImGui::GetIO().DisplaySize;
    constexpr float pi=3.14159265358979323846f;
    constexpr ImU32 gauge=IM_COL32(190,105,255,255), track=IM_COL32(73,57,88,220), dim=IM_COL32(111,63,145,210);
    const float width=252.f,height=train?184.f:145.f;
    if(ds.x<width+16||ds.y<height+16) return;
    // Preserve IV's existing bottom-centre HUD placement, separate from radar.
    ImGui::SetNextWindowPos({ds.x*.5f,ds.y-28.f},ImGuiCond_Always,{.5f,1.f});
    ImGui::SetNextWindowSize({width,height},ImGuiCond_Always);
    ImGui::SetNextWindowBgAlpha(.91f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding,{0,0});
    if(ImGui::Begin("##speedometer",nullptr,ImGuiWindowFlags_NoDecoration|ImGuiWindowFlags_NoMove|
        ImGuiWindowFlags_NoInputs|ImGuiWindowFlags_NoSavedSettings|ImGuiWindowFlags_NoFocusOnAppearing|
        ImGuiWindowFlags_NoBringToFrontOnFocus)) {
        const auto a=ImGui::GetWindowPos();
        auto* d=ImGui::GetWindowDrawList();
        const ImVec2 center{a.x+width*.5f,a.y+105.f};
        const float radius=74.f;
        const float value=speedKnown?std::abs(*speed)*(mph_?2.2369363f:3.6f):0.f;
        const float limit=mph_?160.f:240.f;
        const float ratio=std::clamp(value/limit,0.f,1.f);
        d->PathArcTo(center,radius,pi,2*pi,72);d->PathStroke(track,0,8.f);
        if(ratio>0.f){d->PathArcTo(center,radius,pi,pi+pi*ratio,72);d->PathStroke(gauge,0,8.f);}
        for(int i=0;i<=12;++i) {
            const float angle=pi+pi*i/12.f,cs=std::cos(angle),sn=std::sin(angle);
            const float inner=radius-(i%3==0?11.f:6.f);
            d->AddLine({center.x+cs*inner,center.y+sn*inner},{center.x+cs*(radius+2),center.y+sn*(radius+2)},
                i/12.f<=ratio?gauge:dim,i%3==0?2.f:1.f);
        }
        auto textAt=[&](const char* text,float y,float size,ImU32 color) {
            auto* f=ImGui::GetFont();float tw=f->CalcTextSizeA(size,1000.f,0.f,text).x;
            d->AddText(f,size,{center.x-tw*.5f,a.y+y},color,text);
        };
        char number[24]{},maxText[12]{};
        if(speedKnown)std::snprintf(number,sizeof(number),"%.0f",value);else std::snprintf(number,sizeof(number),"--");
        std::snprintf(maxText,sizeof(maxText),"%.0f",limit);
        textAt(train?(s.trainDriverReverse?"TRAIN | REVERSE":"TRAIN | FORWARD"):"AURORA IV",9,13,muted);textAt(number,63,34,white);textAt(mph_?"mph":"km/h",101,15,muted);
        d->AddText({a.x+44,a.y+112},muted,"0");
        d->AddText({a.x+190,a.y+112},muted,maxText);
        if(train) {
            char target[48]{};
            std::snprintf(target,sizeof(target),"Target %.1f %s",std::abs(s.trainDriverCommand)*(mph_?2.2369363f:3.6f),mph_?"mph":"km/h");
            textAt(target,128,12,muted);
            textAt("W throttle  S brake  SPACE stop",145,12,white);
            textAt("R reverse  C camera  F exit",161,12,muted);
        }
    }
    ImGui::End(); ImGui::PopStyleVar();
}
void Menu::modelPicker(ModelKind kind,const View& v,bool flag) {
    const auto id=static_cast<unsigned>(kind);
    ImGui::PushID(static_cast<int>(id));
    auto& filter=filters_[id];
    auto& input=modelInput_[id];
    ImGui::InputTextWithHint("##filter","Search models...",filter.data(),filter.size());
    std::string query=filter.data();
    std::transform(query.begin(),query.end(),query.begin(),[](unsigned char c){return static_cast<char>(std::tolower(c));});
    const auto list=catalog(kind);
    std::vector<const CatalogModel*> shown;
    for(const auto& m:list) if(std::string_view(m.name).find(query)!=std::string_view::npos) shown.push_back(&m);
    ImGui::TextDisabled("%zu matching model names",shown.size());
    if(ImGui::BeginListBox("##models",ImVec2(-1,ImGui::GetTextLineHeightWithSpacing()*7))) {
        ImGuiListClipper clip;
        clip.Begin(static_cast<int>(shown.size()));
        while(clip.Step()) for(int i=clip.DisplayStart;i<clip.DisplayEnd;++i) {
            const auto& m=*shown[i];
            ImGui::PushID(i);
            if(ImGui::Selectable(m.name,std::string_view(input.data())==m.name))
                std::snprintf(input.data(),input.size(),"%s",m.name);
            ImGui::PopID();
        }
        ImGui::EndListBox();
    }
    ImGui::InputTextWithHint("##model","Model name or 0xHASH",input.data(),input.size());
    const auto hash=parseModel(input.data());
    if(hash) ImGui::TextDisabled("Model hash: %08X",*hash);
    ImGui::BeginDisabled(v.advanced.modelPending||v.spawnPending||v.waypointPending||!hash);
    if(ImGui::Button(kind==ModelKind::Skin?"Change player model":"Spawn selected model",ImVec2(-1,0))&&hash) {
        Command c{Action::SpawnModel,flag,*hash,id};
        c.third=femalePed_?2u:1u;
        submit(c);
    }
    ImGui::EndDisabled();
    if(v.advanced.modelPending&&ImGui::Button("Cancel model loading",ImVec2(-1,0))) submit({Action::CancelModel});
    ImGui::PopID();
}
void Menu::draw() {
    using namespace aurora;
    auto v=bridge_.view();
    const auto& p=v.player; const auto& a=v.advanced;
    const auto ds=ImGui::GetIO().DisplaySize;
    if(ds.x<360.f||ds.y<280.f) return;
    const auto l=dashboardLayout(ds.x,ds.y,uiScale_);
    ImGui::SetNextWindowPos({l.x,l.y},ImGuiCond_Always);
    ImGui::SetNextWindowSize({l.w,l.h},ImGuiCond_Always);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding,{0,0});
    if(!ImGui::Begin("Aurora IV###IV Story Trainer",&open_,
        ImGuiWindowFlags_NoDecoration|ImGuiWindowFlags_NoMove|ImGuiWindowFlags_NoSavedSettings|
        ImGuiWindowFlags_NoScrollbar|ImGuiWindowFlags_NoScrollWithMouse)) {
        ImGui::End(); ImGui::PopStyleVar();return;
    }
    ImGui::PopStyleVar();
    const auto o=ImGui::GetWindowPos();
    auto* d=ImGui::GetWindowDrawList();
    auto at=[&](float x,float y){return ImVec2(o.x+x,o.y+y);};
    d->AddRectFilled(at(14,2),at(l.w-14,5),violet,2.f);
    // Aurora's three slashes: pink, white and cyan, with faint outer glow.
    const ImU32 slashColors[]={pink,white,blue};
    for(int i=0;i<3;++i) {
        float x=19.f+12.f*i;
        auto a0=at(x,43),b0=at(x+13,17);
        d->AddLine(a0,b0,(slashColors[i]&0x00ffffff)|0x24000000,10);
        d->AddLine(a0,b0,slashColors[i],5);
    }
    const char* wordmark="Aurora IV";
    const float titleSize=33.f;
    auto* font=ImGui::GetFont();
    const float tw=font->CalcTextSizeA(titleSize,1000.f,0.f,wordmark).x;
    auto titlePos=at((l.w-tw)*.5f,12.f);
    for(float dx:{-2.f,2.f}) for(float dy:{-2.f,2.f})
        d->AddText(font,titleSize,{titlePos.x+dx,titlePos.y+dy},IM_COL32(245,169,184,32),wordmark);
    d->AddText(font,titleSize,titlePos,pink,wordmark);
    if(l.expanded) {
        const std::string version=std::string("v")+branding::version;
        const float vw=ImGui::CalcTextSize(version.c_str()).x;
        d->AddText(at(l.w-66-vw,23),muted,version.c_str());
    }
    ImGui::SetCursorPos({l.w-46,13});
    if(ImGui::Button("X##close",{34,34})) open_=false;
    if(ImGui::IsItemHovered()) ImGui::SetTooltip("Close Aurora IV (F4)");
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding,{7,9});
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing,{4,2});
    ImGui::SetCursorPos({8,62});
    ImGui::BeginChild("rail",{l.rail,l.h-76},ImGuiChildFlags_Borders|ImGuiChildFlags_AlwaysUseWindowPadding);
    int nextPage=page_;
    for(unsigned g=0;g<groups.size();++g) {
        const auto& group=groups[g]; const bool expanded=(collapsedGroups_&(1u<<g))==0;
        ImGui::PushID(static_cast<int>(g));
        const float width=std::max(1.f,ImGui::GetContentRegionAvail().x);
        char groupLabel[32]{};
        std::snprintf(groupLabel,sizeof(groupLabel),"%s %s",expanded?"-":"+",l.expanded?group.name:"");
        ImGui::PushStyleColor(ImGuiCol_Text,rgba(muted));
        if(ImGui::Selectable(groupLabel,false,ImGuiSelectableFlags_None,{width,ImGui::GetTextLineHeight()+4}))
            collapsedGroups_^=1u<<g;
        ImGui::PopStyleColor();
        if(!l.expanded&&ImGui::IsItemHovered()) ImGui::SetTooltip("%s",group.name);
        if(expanded) for(int i=0;i<group.count;++i) {
            const int id=group.ids[i]; const auto& nav=pages[id];
            ImGui::PushID(id);
            const bool isSelected=page_==id;
            const float rowHeight=std::max(27.f,ImGui::GetTextLineHeight()+8.f);
            if(ImGui::Selectable("##page",false,ImGuiSelectableFlags_None,{width,rowHeight})) nextPage=id;
            auto r0=ImGui::GetItemRectMin(),r1=ImGui::GetItemRectMax();
            r0.y+=2;r1.y-=2;r0.x+=1;r1.x-=1;
            auto* nd=ImGui::GetWindowDrawList();
            const bool hovered=ImGui::IsItemHovered();
            if(isSelected||hovered) nd->AddRectFilled(r0,r1,isSelected?selected:card,7.f);
            if(isSelected) nd->AddRectFilled({r0.x,r0.y+4},{r0.x+3,r1.y-4},violet,2.f);
            if(ImGui::IsItemFocused()) nd->AddRect(r0,r1,pink,7.f);
            const char* icon=glyph(nav);
            const auto iconSize=ImGui::CalcTextSize(icon);
            const float ix=l.expanded?r0.x+10:(r0.x+r1.x-iconSize.x)*.5f;
            const float iy=(r0.y+r1.y-iconSize.y)*.5f;
            nd->AddText({ix,iy},isSelected?white:muted,icon);
            if(l.expanded) {
                const float tx=r0.x+38;
                nd->PushClipRect({tx,r0.y},{r1.x-3,r1.y},true);
                nd->AddText({tx,(r0.y+r1.y-ImGui::GetTextLineHeight())*.5f},isSelected?white:muted,nav.label);
                nd->PopClipRect();
            }
            if(!l.expanded&&hovered) ImGui::SetTooltip("%s",nav.label);
            ImGui::PopID();
        }
        ImGui::PopID();
        ImGui::Spacing();
    }
    ImGui::EndChild();
    ImGui::PopStyleVar(2);
    page_=nextPage;
    const float buttonW=l.w>=900.f?134.f:76.f;
    const char* searchLabel=l.w>=900.f?"Go to...":"Search";
    ImGui::SetCursorPos({l.right-buttonW,70});
    if(ImGui::Button(searchLabel,{buttonW,33})|| (ImGui::GetIO().KeyCtrl&&ImGui::IsKeyPressed(ImGuiKey_K,false))) {
        quickSearch_[0]=0;ImGui::OpenPopup("##quick-nav");
    }
    if(ImGui::IsItemHovered()) ImGui::SetTooltip("Find any page (Ctrl+K)");
    ImGui::SetNextWindowSizeConstraints({std::min(340.f,l.w-32),0},{std::min(420.f,l.w-32),l.h-110});
    if(ImGui::BeginPopup("##quick-nav")) {
        if(ImGui::IsWindowAppearing()) ImGui::SetKeyboardFocusHere();
        ImGui::SetNextItemWidth(-1);
        const bool searchEnter=ImGui::InputTextWithHint("##query","Search pages...",quickSearch_,sizeof(quickSearch_),ImGuiInputTextFlags_EnterReturnsTrue);
        std::string query=quickSearch_;
        std::transform(query.begin(),query.end(),query.begin(),[](unsigned char c){return static_cast<char>(std::tolower(c));});
        bool found=false; int first=-1;
        for(const auto& group:groups) for(int i=0;i<group.count;++i) {
            const int id=group.ids[i]; std::string key=pages[id].label;
            std::transform(key.begin(),key.end(),key.begin(),[](unsigned char c){return static_cast<char>(std::tolower(c));});
            if(key.find(query)==std::string::npos) continue;
            found=true; if(first<0)first=id;
            if(ImGui::Selectable(pages[id].label,page_==id)) { page_=id;ImGui::CloseCurrentPopup(); }
        }
        if(!found) ImGui::TextDisabled("No matching pages");
        if(first>=0&&searchEnter) {page_=first;ImGui::CloseCurrentPopup();}
        ImGui::EndPopup();
    }
    // Selecting a page through search also reveals its navigation group.
    for(unsigned g=0;g<groups.size();++g)
        if(page_!=nextPage) for(int i=0;i<groups[g].count;++i)
            if(groups[g].ids[i]==page_) collapsedGroups_&=~(1u<<g);
    const auto& current=pages[page_];
    d->PushClipRect(at(l.left,64),at(l.right-buttonW-10,l.contentTop-1),true);
    d->AddText(font,22.f,at(l.left,75),white,current.label);
    d->PopClipRect();
    d->AddLine(at(l.left,l.contentTop-6),at(l.right,l.contentTop-6),edge);
    ImGui::SetCursorPos({l.left,l.contentTop});
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding,{12,12});
    ImGui::PushID(page_);
    ImGui::BeginChild("body",{l.right-l.left,l.footer-l.contentTop-8},ImGuiChildFlags_Borders|ImGuiChildFlags_AlwaysUseWindowPadding);
    ImGui::PopStyleVar();
    ImGui::PushItemWidth(std::max(60.f,ImGui::GetContentRegionAvail().x*.46f));
    const bool active=p.ready&&p.controllable&&(!a.studio.trainDriverSerial||page_==15||page_==8);
    if(page_!=8&&page_!=18&&page_!=19&&page_!=20) ImGui::BeginDisabled(!active);
    auto button=[this](const char* label,Action action) {
        if(ImGui::Button(label,ImVec2(-1,0))) submit({action});
    };
    auto toggle=[this](const char* label,Action action,bool value) {
        if(aurora::switchRow(label,&value)) submit({action,value});
    };
    auto intButton=[this](const char* label,Action action,int value,unsigned other=0) {
        if(ImGui::Button(label,ImVec2(-1,0))) submit({action,false,static_cast<unsigned>(std::max(0,value)),other});
    };
    auto floatButton=[this](const char* label,Action action,float value) {
        if(ImGui::Button(label,ImVec2(-1,0))) { Command c{action}; c.number=value; submit(c); }
    };
    auto pair=[this](const char* on,const char* off,Action action) {
        if(ImGui::Button(on)) submit({action,true});
        ImGui::SameLine(); if(ImGui::Button(off)) submit({action,false});
    };
    switch(page_) {
    case 0:
        toggle("God mode",Action::God,v.options.god);
        toggle("Never wanted",Action::NeverWanted,v.options.neverWanted);
        toggle("Unlimited stamina",Action::Stamina,a.stamina);
        toggle("Invisible player",Action::Invisible,a.invisible);
        toggle("Police ignore player",Action::PoliceIgnore,a.policeIgnore);
        toggle("Everyone ignores player",Action::EveryoneIgnore,a.everyoneIgnore);
        aurora::section("Health and money");
        button("Restore health",Action::RestoreHealth);
        button("Fill armour",Action::FillArmour);
        ImGui::InputInt("Health value",&health_); intButton("Set health",Action::Health,health_);
        intButton("Set maximum health",Action::MaxHealth,health_);
        ImGui::InputInt("Amount ($)",&cash_,1000,10000);
        if(ImGui::Button("Add cash")) submit({Action::Cash,false,static_cast<unsigned>(std::max(0,cash_))});
        ImGui::SameLine(); if(ImGui::Button("Remove cash")) submit({Action::Cash,true,static_cast<unsigned>(std::max(0,cash_))});
        aurora::section("Police and movement");
        button("Clear wanted level",Action::ClearWanted);
        ImGui::SliderInt("Wanted stars",&wanted_,0,6); intButton("Set wanted level",Action::Wanted,wanted_);
        ImGui::InputFloat("Upward velocity (m/s)",&launch_,5.f,10.f,"%.1f");
        floatButton("Launch character",Action::Launch,launch_);
        pair("Prevent bike ejection","Allow bike ejection",Action::BikeSeatbelt);
        pair("Prevent windscreen ejection","Allow windscreen ejection",Action::Windscreen);
        break;
    case 1:
        if(ImGui::BeginTabBar("vehicleTabs")) {
            if(ImGui::BeginTabItem("Spawner")) {
                ImGui::Checkbox("Enter driver's seat when on foot",&enterVehicle_);
                modelPicker(ModelKind::Vehicle,v,enterVehicle_);
                ImGui::TextWrapped("Includes episode and custom models. Use an open area.");
                if(ImGui::CollapsingHeader("Original quick spawn")) {
                    combo("Quick model",model_,vehicleNames);
                    ImGui::BeginDisabled(v.spawnPending||a.modelPending||v.waypointPending);
                    intButton("Spawn quick model (untracked)",Action::SpawnCar,model_);
                    ImGui::EndDisabled();
                }
                ImGui::EndTabItem();
            }
            if(ImGui::BeginTabItem("Current vehicle")) {
                toggle("Protect driven vehicle",Action::CarGod,v.options.carGod);
                if(p.car) ImGui::Text("Model %08X  |  %.0f km/h",a.carModel,p.carSpeed*3.6f);
                else ImGui::TextDisabled("You are not driving");
                ImGui::BeginDisabled(!p.car);
                button("Repair current vehicle",Action::RepairCar);
                button("Place upright on ground",Action::VehicleUpright);
                button("Unlock doors",Action::VehicleUnlock);
                button("Lock doors",Action::VehicleLock);
                aurora::section("Vehicle modifications");
                pair("Strengthen","Normal strength",Action::VehicleStrong);
                pair("Show vehicle","Hide vehicle",Action::VehicleVisible);
                pair("Burst tyres allowed","Bulletproof tyres",Action::VehicleTyres);
                pair("Start engine","Stop engine",Action::VehicleEngine);
                ImGui::InputFloat("Forward speed (km/h)",&speed_,10.f,50.f,"%.1f");
                floatButton("Apply forward speed",Action::VehicleSpeed,speed_);
                ImGui::EndDisabled();
                ImGui::EndTabItem();
            }
            if(ImGui::BeginTabItem("Customization")) {
                ImGui::BeginDisabled(!p.car);
                ImGui::SliderInt("Primary",&primary_,0,133);
                ImGui::SliderInt("Secondary",&secondary_,0,133);
                intButton("Apply body colours",Action::VehiclePaint,primary_,static_cast<unsigned>(secondary_));
                ImGui::SliderInt("Extra colour 1",&pearl_,0,133);
                ImGui::SliderInt("Extra colour 2",&wheel_,0,133);
                intButton("Apply extra colours",Action::VehicleExtraPaint,pearl_,static_cast<unsigned>(wheel_));
                ImGui::SliderFloat("Dirt",&dirt_,0,15,"%.1f");
                floatButton("Apply dirt level",Action::VehicleDirt,dirt_);
                if(a.liveries) {
                    livery_=std::clamp(livery_,0,static_cast<int>(a.liveries)-1);
                    ImGui::SliderInt("Livery",&livery_,0,static_cast<int>(a.liveries)-1);
                    intButton("Apply livery",Action::VehicleLivery,livery_);
                } else ImGui::TextDisabled("No liveries reported.");
                ImGui::InputInt("Extra ID",&extra_);
                if(ImGui::Button("Enable extra")) submit({Action::VehicleExtra,true,static_cast<unsigned>(std::max(0,extra_))});
                ImGui::SameLine(); if(ImGui::Button("Disable extra")) submit({Action::VehicleExtra,false,static_cast<unsigned>(std::max(0,extra_))});
                ImGui::TextDisabled("Extras depend on the vehicle model.");
                ImGui::EndDisabled(); ImGui::EndTabItem();
            }
            ImGui::EndTabBar();
        }
        break;
    case 2:
        toggle("Unlimited equipped weapon ammo",Action::Ammo,v.options.ammo);
        toggle("Fast reload",Action::FastReload,a.fastReload);
        aurora::section("Weapon grants");
        combo("Base weapon",weapon_,weaponNames);
        intButton("Give selected weapon",Action::GiveWeapon,weapon_);
        if(a.episode==1||a.episode==2) {
            if(!availableWeapon(episodeWeapons[episodeWeapon_],a.episode)) {
                for(unsigned i=0;i<std::size(episodeWeapons);++i) if(availableWeapon(episodeWeapons[i],a.episode)) { episodeWeapon_=static_cast<int>(i); break; }
            }
            if(ImGui::BeginCombo("Episode weapon",episodeWeapons[episodeWeapon_].name)) {
                for(unsigned i=0;i<std::size(episodeWeapons);++i) if(availableWeapon(episodeWeapons[i],a.episode))
                    if(ImGui::Selectable(episodeWeapons[i].name,episodeWeapon_==static_cast<int>(i))) episodeWeapon_=static_cast<int>(i);
                ImGui::EndCombo();
            }
            intButton("Give episode weapon",Action::GiveEpisodeWeapon,episodeWeapon_);
        }
        button("Give complete episode loadout",Action::GiveAllWeapons);
        button("Remove all weapons",Action::RemoveWeapons);
        ImGui::InputInt("Ammo amount",&ammoAmount_,10,100);
        intButton("Set equipped weapon ammo",Action::SetWeaponAmmo,ammoAmount_);
        ImGui::TextWrapped("The game equips one weapon per inventory slot; individual grants replace the occupied slot.");
        break;
    case 3: {
        if(ImGui::BeginTabBar("appearanceTabs")) {
            if(ImGui::BeginTabItem("Player model")) {
                ImGui::Text("Current model: %08X",a.playerModel);
                modelPicker(ModelKind::Skin,v,false);
                ImGui::TextWrapped("Model swaps can affect missions and cutscenes. Save first and change models on foot.");
                ImGui::EndTabItem();
            }
            if(ImGui::BeginTabItem("Clothing")) {
                static constexpr std::array components{"Head","Upper body","Lower body","Special 1","Hands","Feet","Jacket","Hair","Special 2","Teeth","Face"};
                combo("Component",clothingComponent_,components);
                if(ImGui::Button("Read current component",ImVec2(-1,0))) {
                    submit({Action::OutfitQuery,false,static_cast<unsigned>(clothingComponent_),~0u});
                    
                }
                if(a.outfitPed==p.ped&&a.component==static_cast<unsigned>(clothingComponent_)) {
                    // Use explicit query for the texture count of a chosen drawable.
                    ImGui::Text("Current / queried: drawable %u, texture %u",a.drawable,a.texture);
                    ImGui::Text("Available: %u drawables, %u textures on queried drawable",a.drawableCount,a.textureCount);
                    if(ImGui::Button("Copy queried values")) { drawable_=static_cast<int>(a.drawable); texture_=static_cast<int>(a.texture); }
                }
                ImGui::InputInt("Drawable",&drawable_); ImGui::InputInt("Texture",&texture_);
                intButton("Read textures for drawable",Action::OutfitQuery,clothingComponent_,static_cast<unsigned>(std::max(0,drawable_)));
                if(ImGui::Button("Apply clothing",ImVec2(-1,0))) {
                    Command c{Action::OutfitApply,false,static_cast<unsigned>(clothingComponent_),static_cast<unsigned>(std::max(0,drawable_))};
                    c.third=static_cast<unsigned>(std::max(0,texture_)); submit(c);
                }
                button("Randomize clothing",Action::OutfitRandom);
                button("Default clothing",Action::OutfitDefault);
                ImGui::EndTabItem();
            }
            ImGui::EndTabBar();
        }
        break;
    }
    case 4:
        ImGui::Text("Game time: %02u:%02u",p.hour,p.minute);
        toggle("Freeze current clock",Action::FreezeClock,a.freezeClock);
        ImGui::SliderInt("Hour",&hour_,0,23); ImGui::SliderInt("Minute",&minute_,0,59);
        intButton("Apply time",Action::SetTime,hour_,static_cast<unsigned>(minute_));
        button("Next day",Action::DayForward); button("Previous day",Action::DayBack);
        aurora::section("Weather");
        combo("Weather",weather_,weatherNames);
        intButton("Force weather",Action::Weather,weather_);
        ImGui::BeginDisabled(!v.weatherForced); button("Release weather override",Action::ReleaseWeather); ImGui::EndDisabled();
        aurora::section("Simulation");
        ImGui::InputFloat("Time scale",&scale_,.1f,.5f,"%.2f"); floatButton("Apply time scale",Action::TimeScale,scale_);
        ImGui::TextDisabled("Current scale: %.2f",a.timeScale);
        ImGui::InputFloat("Traffic density",&traffic_,.1f,.5f,"%.2f"); floatButton("Apply traffic density",Action::TrafficDensity,traffic_);
        ImGui::InputFloat("Pedestrian density",&density_,.1f,.5f,"%.2f"); floatButton("Apply pedestrian density",Action::PedDensity,density_);
        if(ImGui::Button("Restore simulation defaults",ImVec2(-1,0))) {
            scale_=traffic_=density_=1.f;
            for(auto action:{Action::TimeScale,Action::TrafficDensity,Action::PedDensity}) { Command c{action};c.number=1.f;submit(c); }
        }
        break;
    case 5: {
        ImGui::Text("Current: %.1f, %.1f, %.1f",p.pos.x,p.pos.y,p.pos.z);
        if(v.waypointPending) button("Cancel waypoint teleport",Action::CancelWaypoint);
        ImGui::BeginDisabled(v.waypointPending||a.modelPending||v.spawnPending||a.studio.trainPending);
        button(v.waypointPending?"Resolving destination...":"Teleport to map waypoint",Action::Waypoint);
        ImGui::TextDisabled("Loads destination; uses nearby road if ground is unavailable.");
        if(ImGui::Button("Copy current coordinates",ImVec2(-1,0))) coordinates_=p.pos;
        ImGui::InputFloat("X",&coordinates_.x,1.f,10.f,"%.2f");
        ImGui::InputFloat("Y",&coordinates_.y,1.f,10.f,"%.2f");
        ImGui::InputFloat("Z",&coordinates_.z,1.f,10.f,"%.2f");
        if(ImGui::Button("Teleport to coordinates",ImVec2(-1,0))) { Command c{Action::Teleport}; c.position=coordinates_; submit(c); }
        aurora::section("Saved locations");
        ImGui::InputTextWithHint("##location","Name this location",locationName_,sizeof(locationName_));
        if(ImGui::Button("Save current position",ImVec2(-1,0))) {
            const auto pos=p.pos;
            if(locationName_[0]&&std::isfinite(pos.x)&&std::isfinite(pos.y)&&std::isfinite(pos.z)) {
                locations_.push_back({locationName_,pos});
                if(saveLocations()) { selectedLocation_=static_cast<int>(locations_.size())-1; locationName_[0]=0; }
                else locations_.pop_back();
            } else uiNotice_="Enter a location name.";
        }
        if(ImGui::BeginListBox("##saved",ImVec2(-1,ImGui::GetTextLineHeightWithSpacing()*5))) {
            for(int i=0;i<static_cast<int>(locations_.size());++i) {
                ImGui::PushID(i);
                if(ImGui::Selectable(locations_[i].name.c_str(),selectedLocation_==i)) selectedLocation_=i;
                ImGui::PopID();
            }
            ImGui::EndListBox();
        }
        const bool selected=selectedLocation_>=0&&selectedLocation_<static_cast<int>(locations_.size());
        ImGui::BeginDisabled(!selected);
        if(ImGui::Button("Teleport to saved location")&&selected) {
            Command c{Action::Teleport};c.position=locations_[selectedLocation_].position;submit(c);
        }
        ImGui::SameLine();
        if(ImGui::Button("Delete location")&&selected) {
            auto previous=locations_; locations_.erase(locations_.begin()+selectedLocation_);
            if(saveLocations()) selectedLocation_=-1; else locations_=std::move(previous);
        }
        ImGui::EndDisabled(); ImGui::EndDisabled(); break;
    }
    case 6:
        if(ImGui::BeginTabBar("entityTabs")) {
            if(ImGui::BeginTabItem("Pedestrians")) {
                ImGui::Checkbox("Assign ambient wandering task",&wander_);
                ImGui::Checkbox("Female civilian ped type",&femalePed_);
                modelPicker(ModelKind::Ped,v,wander_); ImGui::EndTabItem();
            }
            if(ImGui::BeginTabItem("Objects")) {
                ImGui::Checkbox("Freeze object on spawn",&freezeProp_);
                modelPicker(ModelKind::Object,v,freezeProp_); ImGui::EndTabItem();
            }
            ImGui::EndTabBar();
        }
        break;
    case 7: {
        ImGui::Text("%zu tracked entities",a.entities.size());
        if(ImGui::BeginListBox("##entities",ImVec2(-1,ImGui::GetTextLineHeightWithSpacing()*10))) {
            for(const auto& e:a.entities) {
                char label[128]{};
                const char* kind=e.kind==ModelKind::Vehicle?"Vehicle":e.kind==ModelKind::Ped?"Ped":"Object";
                std::snprintf(label,sizeof(label),"%s %08X  (#%u)##%u",kind,e.model,e.serial,e.serial);
                if(ImGui::Selectable(label,selectedEntity_==e.serial)) selectedEntity_=e.serial;
            }
            ImGui::EndListBox();
        }
        const auto picked=std::find_if(a.entities.begin(),a.entities.end(),[&](const auto& e){return e.serial==selectedEntity_;});
        const bool selected=picked!=a.entities.end();
        ImGui::BeginDisabled(!selected);
        auto entityButton=[&](const char* name,Action action,bool enabled=false) {
            if(ImGui::Button(name,ImVec2(-1,0))) submit({action,enabled,selectedEntity_});
        };
        entityButton("Bring entity to player",Action::EntityBring);
        entityButton("Freeze entity",Action::EntityFreeze,true);
        entityButton("Unfreeze entity",Action::EntityFreeze,false);
        ImGui::InputFloat("Heading",&entityHeading_,15.f,90.f,"%.1f");
        if(ImGui::Button("Apply heading",ImVec2(-1,0))) { Command c{Action::EntityHeading,false,selectedEntity_};c.number=entityHeading_;submit(c); }
        if(selected&&picked->kind==ModelKind::Ped) {
            aurora::section("Pedestrian");
            entityButton("Recruit as armed companion",Action::EntityGuard,true);
            entityButton("Dismiss companion",Action::EntityGuard);
            entityButton("Assign wandering task",Action::EntityWander);
            entityButton("Make invincible",Action::EntityInvincible,true);
            entityButton("Restore vulnerability",Action::EntityInvincible,false);
        }
        aurora::section("Ownership");
        entityButton("Delete selected entity",Action::DeleteEntity);
        entityButton("Release selected entity",Action::ReleaseEntity);
        ImGui::EndDisabled();
        ImGui::TextWrapped("Only entities spawned in this trainer session are listed. Release hands ownership back to the game.");
        break;
    }
    case 8:
        aurora::switchRow("Menu takes input priority",&inputPriority_);
        ImGui::TextDisabled("%s",inputFilterInstalled_?"Window input filter available":"Window filter unavailable; native lock only");
        aurora::switchRow("Speedometer overlay",&speedometer_);
        aurora::switchRow("Use mph instead of km/h",&mph_);
        if(ImGui::SliderFloat("Text scale",&uiScale_,.8f,1.5f,"%.2fx")) ImGui::GetIO().FontGlobalScale=uiScale_;
        if(ImGui::Button("Save preferences",ImVec2(-1,0))) save();
        aurora::section("Session");
        ImGui::BeginDisabled(!active); button("Reset trainer toggles / jobs",Action::Reset); ImGui::EndDisabled();
        ImGui::TextWrapped("F4 toggles the trainer. Input priority blocks game controls while the menu is open, without changing window focus. Alt+Tab and Alt+F4 remain available.");
        ImGui::TextWrapped("Gameplay toggles are not automatically enabled on reload. One-shot vehicle and character changes are not undone by reset.");
        break;
    case 18: {
        constexpr const char* episodes[]={"GTA IV","The Lost and Damned","The Ballad of Gay Tony"};
        ImGui::TextColored(rgba(p.ready?green:muted),"%s",a.episode<3?episodes[a.episode]:"Story mode");
        if(!p.ready) ImGui::TextDisabled("Waiting for a live character");
        else if(!p.controllable) ImGui::TextDisabled("Actions paused while game control is locked.");
        else if(p.menuOwnsControl) ImGui::TextDisabled("Menu owns game controls  |  F4 to resume");
        else ImGui::TextDisabled("Story-mode character ready");
        section("Character");
        const float available=ImGui::GetContentRegionAvail().x;
        const int cols=available>=620?4:2;
        const float gap=ImGui::GetStyle().ItemSpacing.x, cw=(available-(cols-1)*gap)/cols;
        const char* labels[]={"Health","Armour","Wanted","Cash"};
        const unsigned vals[]={p.health,p.armour,p.wanted,a.cash};
        for(int i=0;i<4;++i) {
            if(i%cols) ImGui::SameLine();
            const auto pos=ImGui::GetCursorScreenPos();
            const float h=std::max(78.f,ImGui::GetTextLineHeight()*2+26.f);
            auto* dl=ImGui::GetWindowDrawList();
            const ImVec2 end{pos.x+cw,pos.y+h};
            dl->AddRectFilled(pos,end,card,9.f);dl->AddRect(pos,end,edge,9.f);
            dl->PushClipRect(pos,end,true);
            dl->AddText({pos.x+12,pos.y+11},muted,labels[i]);
            char value[48]{};
            if(p.ready) std::snprintf(value,sizeof(value),i==3?"$%u":"%u",vals[i]);
            else std::snprintf(value,sizeof(value),"--");
            dl->AddText(ImGui::GetFont(),25.f,{pos.x+12,pos.y+35},i==2&&p.wanted?pink:white,value);
            dl->PopClipRect();
            ImGui::Dummy({cw,h});
        }
        section("Quick actions");
        ImGui::BeginDisabled(!active);
        button("Restore health",Action::RestoreHealth);
        button("Fill armour",Action::FillArmour);
        button("Clear wanted level",Action::ClearWanted);
        ImGui::BeginDisabled(!p.car); button("Repair current vehicle",Action::RepairCar); ImGui::EndDisabled();
        ImGui::BeginDisabled(v.waypointPending||a.modelPending||v.spawnPending||a.studio.trainPending);
        button("Teleport to map waypoint",Action::Waypoint);
        ImGui::EndDisabled();
        if(v.waypointPending) button("Cancel waypoint teleport",Action::CancelWaypoint);
        ImGui::EndDisabled();
        section("World");
        if(p.ready) {
            ImGui::Text("Game time  %02u:%02u",p.hour,p.minute);
            ImGui::Text("Position  %.1f, %.1f, %.1f",p.pos.x,p.pos.y,p.pos.z);
            if(p.car) ImGui::Text("Driven vehicle  %08X  |  %.0f %s",a.carModel,std::abs(p.carSpeed)*(mph_?2.2369363f:3.6f),mph_?"mph":"km/h");
            else ImGui::TextDisabled("On foot / no driven vehicle");
        } else ImGui::TextDisabled("No live world snapshot");
        break;
    }
    case 19:drawOnlinePage();break;
    case 20:drawLuaPage();break;
    default:drawStudio(page_,v);break;
    }
    if(page_!=8&&page_!=18&&page_!=19&&page_!=20) ImGui::EndDisabled();
    ImGui::PopItemWidth(); ImGui::EndChild(); ImGui::PopID();
    d->AddLine(at(l.left,l.footer),at(l.right,l.footer),edge);
    const auto& message=uiNotice_.empty()?v.status:uiNotice_;
    const float statusX=l.left+12;
    d->AddCircleFilled(at(statusX,l.footer+18),4.f,p.ready?green:muted);
    d->PushClipRect(at(statusX+12,l.footer+6),at(l.right-2,l.h-9),true);
    d->AddText(at(statusX+12,l.footer+8),white,message.c_str());
    d->PopClipRect();
    ImGui::SetCursorPos({statusX+12,l.footer+7});
    ImGui::Dummy({std::max(1.f,l.right-statusX-14),l.h-l.footer-13});
    if(ImGui::IsItemHovered()) ImGui::SetTooltip("%s",message.c_str());
    ImGui::End();
}
}

#include "ui/menu.hpp"
#include "ui/theme.hpp"
#include "game/animations.hpp"
#include <imgui.h>
#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

namespace iv {
namespace {
unsigned u(int v){return static_cast<unsigned>(std::max(v,0));}
void choose(const char* label,int& selected,std::initializer_list<const char*> items) {
    selected=std::clamp(selected,0,static_cast<int>(items.size())-1);
    if(ImGui::BeginCombo(label,*(items.begin()+selected))) {
        int i{};for(auto name:items){if(ImGui::Selectable(name,i==selected))selected=i;++i;}ImGui::EndCombo();
    }
}
std::string lower(std::string in){for(auto& c:in)c=static_cast<char>(std::tolower(static_cast<unsigned char>(c)));return in;}
template<class T>
void presetList(const char* id,const std::vector<T>& items,std::string& selected) {
    if(std::none_of(items.begin(),items.end(),[&](const auto& x){return x.name==selected;}))selected.clear();
    if(ImGui::BeginListBox(id,ImVec2(-1,ImGui::GetTextLineHeightWithSpacing()*6))) {
        for(const auto& item:items) if(ImGui::Selectable(item.name.c_str(),selected==item.name))selected=item.name;
        ImGui::EndListBox();
    }
}
}
void Menu::drawStudio(int page,const View& v) {
    auto& ui=studioUi_;const auto& a=v.advanced;const auto& s=a.studio;const auto& p=v.player;
    auto button=[&](const char* label,Action a){if(ImGui::Button(label,ImVec2(-1,0)))submit({a});};
    auto toggle=[&](const char* label,Action a,bool value,unsigned n=0){if(aurora::switchRow(label,&value))submit({a,value,n});};
    auto integer=[&](const char* label,Action a,int value){if(ImGui::Button(label,ImVec2(-1,0)))submit({a,false,u(value)});};
    auto number=[&](const char* label,Action a,float value){if(ImGui::Button(label,ImVec2(-1,0))){Command c{a};c.number=value;submit(c);}};
    auto pair=[&](const char* on,const char* off,Action a,unsigned value=0){
        if(ImGui::Button(on))submit({a,true,value});
        ImGui::SameLine();if(ImGui::Button(off))submit({a,false,value});
    };
    auto namedCommand=[&](const char* label,Action a,const std::string& name,bool flag=false){
        if(ImGui::Button(label,ImVec2(-1,0))){Command c{a,flag};c.text=name;submit(c);}
    };
    switch(page) {
    case 9:
        aurora::section("Movement and survival");
        toggle("Noclip (on foot or driven vehicle)",Action::Noclip,s.noclip);
        ImGui::InputFloat("Noclip speed (m/s)",&ui.noclipSpeed,5.f,20.f,"%.1f");
        number("Apply noclip speed",Action::NoclipSpeed,ui.noclipSpeed);
        ImGui::TextWrapped("Close F4 menu. Numpad 8/2 forward/back, 4/6 strafe, 9/3 up/down, 7/1 rotate, Shift fast. Num Lock on.");
        if(s.noclip) ImGui::TextColored(aurora::accent(),"Noclip active");
        ImGui::InputFloat("Movement animation multiplier",&ui.moveSpeed,.2f,1.f,"%.2f");
        number("Apply movement multiplier",Action::MoveSpeed,ui.moveSpeed);
        ImGui::InputFloat("Dash speed (m/s)",&ui.dashSpeed,5.f,20.f,"%.1f");
        number("Dash forward",Action::PlayerDash,ui.dashSpeed);
        ImGui::InputFloat("Heading (degrees)",&ui.heading,10.f,45.f,"%.1f");
        number("Set player / driven vehicle heading",Action::PlayerHeading,ui.heading);
        aurora::section("Protection");
        ImGui::InputInt("Auto-heal floor",&ui.healFloor,10,100);
        toggle("Automatically restore health below floor",Action::AutoHeal,s.autoHeal,u(ui.healFloor));
        toggle("Prevent drowning",Action::NoDrown,s.noDrown);
        toggle("Prevent critical hits",Action::NoCritical,s.noCritical);
        toggle("Prevent being dragged from vehicles",Action::NoDrag,s.noDrag);
        toggle("Never targeted",Action::NoTarget,s.noTarget);
        button("Extinguish character fire",Action::PlayerFireClear);
        pair("Enable drive-by controls","Disable drive-by controls",Action::PlayerDriveby);
        ImGui::InputInt("Ragdoll duration (ms)",&ui.ragdollTime,500,1000);
        integer("Ragdoll player",Action::PlayerRagdoll,ui.ragdollTime);
        button("Clear player tasks",Action::PlayerClearTasks);
        break;
    case 10: {
        ImGui::Text("Animation: %s",s.animPending?"streaming":s.animActive?"playing":"idle");
        if(s.animPending||s.animActive)ImGui::TextWrapped("%s / %s",s.animDictionary.c_str(),s.animName.c_str());
        ImGui::InputTextWithHint("##animationfilter","Search dictionary or animation...",ui.animationSearch,sizeof(ui.animationSearch));
        const std::string query=lower(ui.animationSearch);
        std::vector<const AnimationReference*> matches;
        for(const auto& entry:animationReferences) {
            if(lower(entry.dictionary).find(query)!=std::string::npos||lower(entry.clip).find(query)!=std::string::npos)matches.push_back(&entry);
        }
        ImGui::TextDisabled("%zu / %zu reference clips",matches.size(),animationReferences.size());
        if(ImGui::BeginListBox("##animationList",ImVec2(-1,ImGui::GetTextLineHeightWithSpacing()*7))) {
            ImGuiListClipper clip;clip.Begin(static_cast<int>(matches.size()));
            while(clip.Step())for(int i=clip.DisplayStart;i<clip.DisplayEnd;++i) {
                const auto* entry=matches[i];
                const std::string text=std::string(entry->dictionary)+" / "+entry->clip;
                ImGui::PushID(i);
                if(ImGui::Selectable(text.c_str(),false)) {
                    std::snprintf(ui.dictionary,sizeof(ui.dictionary),"%s",entry->dictionary);
                    std::snprintf(ui.clipName,sizeof(ui.clipName),"%s",entry->clip);
                }
                ImGui::PopID();
            }
            ImGui::EndListBox();
        }
        ImGui::InputText("Dictionary",ui.dictionary,sizeof(ui.dictionary));
        ImGui::InputText("Clip",ui.clipName,sizeof(ui.clipName));
        ImGui::InputFloat("Blend speed",&ui.animSpeed,1.f,2.f,"%.1f");
        ImGui::InputInt("Duration (ms)",&ui.animDuration,500,1000);
        ImGui::InputInt("Native flags",&ui.animFlags);
        ImGui::Checkbox("Loop / indefinite duration",&ui.loop);
        ImGui::BeginDisabled(!ui.dictionary[0]||!ui.clipName[0]);
        if(ImGui::Button("Stream and play",ImVec2(-1,0))) {
            Command c{Action::AnimStart,ui.loop,u(ui.animDuration),u(ui.animFlags)|(ui.loop?1u:0u)};
            c.number=ui.animSpeed;c.text=ui.dictionary;c.detail=ui.clipName;submit(c);
        }
        ImGui::EndDisabled();
        button("Stop animation / cancel streaming",Action::AnimStop);
        integer("Hands up",Action::AnimHandsUp,ui.animDuration);
        integer("Stand still",Action::AnimStand,ui.animDuration);
        button("Clear active tasks",Action::PlayerClearTasks);
        ImGui::TextWrapped("Some clips require a specific character, prop or mission context. Invalid/unavailable dictionaries time out.");
        break;
    }
    case 11:
        if(ImGui::BeginTabBar("workshopTabs")) {
            if(ImGui::BeginTabItem("Condition")) {
                ImGui::BeginDisabled(!p.car);
                button("Read current vehicle condition",Action::VehicleRead);
                if(s.inspectedCar==p.car&&p.car) {
                    const auto& cv=s.currentVehicle;
                    ImGui::Text("Body %u  Engine %.1f  Tank %.1f",cv.body,cv.engine,cv.tank);
                    ImGui::Text("Paint %u / %u  Extra %u / %u  Dirt %.1f",cv.primary,cv.secondary,cv.extra1,cv.extra2,cv.dirt);
                    if(ImGui::Button("Copy current condition into controls")) {
                        ui.body=static_cast<int>(cv.body);ui.engine=cv.engine;ui.tank=cv.tank;
                        primary_=static_cast<int>(cv.primary);secondary_=static_cast<int>(cv.secondary);
                        pearl_=static_cast<int>(cv.extra1);wheel_=static_cast<int>(cv.extra2);dirt_=cv.dirt;
                    }
                }
                ImGui::InputInt("Body health",&ui.body,50,250);
                integer("Set body health",Action::VehicleBody,ui.body);
                ImGui::InputFloat("Engine health",&ui.engine,50.f,250.f,"%.1f");
                number("Set engine health",Action::VehicleEngineHealth,ui.engine);
                ImGui::InputFloat("Fuel tank health",&ui.tank,50.f,250.f,"%.1f");
                number("Set fuel tank health",Action::VehicleTank,ui.tank);
                button("Extinguish vehicle fire",Action::VehicleFireClear);
                button("Full vehicle repair",Action::RepairCar);
                ImGui::EndDisabled();
                ImGui::EndTabItem();
            }
            if(ImGui::BeginTabItem("Parts and lighting")) {
                ImGui::BeginDisabled(!p.car);
                choose("Door",ui.door,{"Front left","Front right","Rear left","Rear right","Bonnet","Boot"});
                pair("Open door","Shut door",Action::VehicleDoor,u(ui.door));
                ImGui::SliderInt("Tyre index",&ui.tyre,0,7);
                pair("Repair tyre","Burst tyre",Action::VehicleTyre,u(ui.tyre));
                ImGui::SliderInt("Opacity",&ui.alpha,0,255);
                integer("Apply opacity",Action::VehicleAlpha,ui.alpha);
                ImGui::InputInt("Horn duration (ms)",&ui.horn,250,1000);
                integer("Sound horn",Action::VehicleHorn,ui.horn);
                pair("Siren on","Siren off",Action::VehicleSiren);
                pair("Lights on","Lights off",Action::VehicleLights);
                pair("Heavy vehicle","Normal weight",Action::VehicleHeavy);
                button("Helicopter blades at full speed",Action::VehicleHeliBlades);
                ImGui::EndDisabled();ImGui::EndTabItem();
            }
            if(ImGui::BeginTabItem("Handling and access")) {
                ImGui::BeginDisabled(!p.car);
                ImGui::InputFloat("Boost (km/h)",&ui.boost,10.f,50.f,"%.1f");
                number("Add forward speed",Action::VehicleBoost,ui.boost);
                button("Instant brake",Action::VehicleBrake);
                ImGui::InputFloat("Cruise target (km/h)",&ui.cruise,10.f,50.f,"%.1f");
                if(ImGui::Button(s.cruise?"Disable cruise hold":"Enable cruise hold",ImVec2(-1,0))) {
                    Command c{Action::VehicleCruise,!s.cruise};c.number=ui.cruise;submit(c);
                }
                toggle("Freeze driven vehicle",Action::VehicleFreeze,s.vehicleFrozen);
                ImGui::EndDisabled();
                if(s.cruise)ImGui::TextDisabled("Holding %.1f km/h while menu is closed.",s.cruiseSpeed);
                aurora::section("Vehicle access");
                ImGui::InputFloat("Search radius (m)",&ui.nearRadius,5.f,25.f,"%.1f");
                number("Enter nearest empty driver seat",Action::VehicleNearest,ui.nearRadius);
                ImGui::EndTabItem();
            }
            if(ImGui::BeginTabItem("Neons")) {
                auto& n=ui.neon;
                const auto installed=std::find_if(s.neons.begin(),s.neons.end(),[&](auto& r){return r.handle==p.car;});
                ImGui::TextDisabled("Current vehicle: %s",installed==s.neons.end()?"No underglow":installed->fault?"Draw failed":"Custom underglow enabled");
                if(installed!=s.neons.end()&&ImGui::Button("Read applied settings"))n=installed->settings;
                ImGui::ColorEdit3("Colour",n.rgb.data());
                if(ImGui::Button("Aurora purple"))n.rgb={.75f,.17f,1.f};
                ImGui::SameLine();if(ImGui::Button("Ice blue"))n.rgb={.15f,.7f,1.f};
                ImGui::SameLine();if(ImGui::Button("White"))n.rgb={1.f,1.f,1.f};
                aurora::switchRow("Rainbow cycling",&n.rainbow);
                if(n.rainbow)ImGui::SliderFloat("Cycles / second",&n.rainbowSpeed,.01f,2.f,"%.2f");
                aurora::section("Lighting");
                if(ImGui::Button("Classic lighting"))neonClassic(n);
                ImGui::SameLine();if(ImGui::Button("Wide glow"))neonWideGlow(n);
                int layout=static_cast<int>(n.layout);
                choose("Emitter layout",layout,{"Sparse (6)","Smooth (12)","Dense (20)"});
                n.layout=static_cast<NeonLayout>(layout);
                // The engine determines effective range; do not rescale the values.
                ImGui::SliderFloat("Light range",&n.range,neonMinRange,neonMaxRange,"%.2f",
                    ImGuiSliderFlags_Logarithmic|ImGuiSliderFlags_AlwaysClamp);
                ImGui::SliderFloat("Light intensity",&n.intensity,0.f,neonMaxIntensity,"%.2f",
                    ImGuiSliderFlags_Logarithmic|ImGuiSliderFlags_AlwaysClamp);
                ImGui::TextDisabled("%zu emitters with selected sides",neonPoints(n).size());
                ImGui::TextWrapped("If lighting flickers, try Sparse. Engine limits may affect the visible range.");
                aurora::section("Placement");
                for(auto side:{NeonLeft,NeonRight,NeonFront,NeonRear}) {
                    const char* name=side==NeonLeft?"Left":side==NeonRight?"Right":side==NeonFront?"Front":"Rear";
                    bool enabled=(n.sides&side)!=0;
                    if(aurora::switchRow(name,&enabled)) {
                        if(enabled)n.sides|=side;else n.sides&=~static_cast<unsigned>(side);
                    }
                }
                ImGui::SliderFloat("Half width (m)",&n.width,.15f,4.f,"%.2f");
                ImGui::SliderFloat("Half length (m)",&n.length,.25f,8.f,"%.2f");
                ImGui::SliderFloat("Vertical offset (m)",&n.height,-2.f,1.f,"%.2f");
                ImGui::BeginDisabled(!p.car||!validNeon(n));
                if(ImGui::Button("Apply custom neons",ImVec2(-1,0))) {Command c{Action::NeonApply};c.neon=n;submit(c);}
                ImGui::EndDisabled();
                ImGui::BeginDisabled(!p.car||installed==s.neons.end());
                button("Remove current vehicle neons",Action::NeonRemove);
                ImGui::EndDisabled();
                ImGui::BeginDisabled(s.neons.empty());
                button("Remove all custom neons",Action::NeonClear);
                ImGui::EndDisabled();
                ImGui::TextDisabled("%zu tracked vehicles with underglow",s.neons.size());
                ImGui::TextWrapped("IV dynamic lights; tune the offsets to suit each vehicle. Apply again after edits. Session only.");
                ImGui::EndTabItem();
            }
            ImGui::EndTabBar();
        }
        break;
    case 12:
        toggle("Automatic clip refill (no reload)",Action::NoReload,s.noReload);
        toggle("Unlimited equipped ammunition",Action::Ammo,v.options.ammo);
        toggle("Fast reload",Action::FastReload,a.fastReload);
        button("Read weapon inventory",Action::InventoryRead);
        ImGui::Text("Equipped weapon ID %u | clip %u / %u",s.currentWeapon,s.clipAmmo,s.maxClip);
        if(ImGui::BeginTable("weaponInventory",2,ImGuiTableFlags_RowBg|ImGuiTableFlags_BordersInnerH)) {
            ImGui::TableSetupColumn("Weapon ID");ImGui::TableSetupColumn("Ammo");ImGui::TableHeadersRow();
            for(auto w:s.inventory){ImGui::TableNextRow();ImGui::TableSetColumnIndex(0);ImGui::Text("%u",w.id);ImGui::TableSetColumnIndex(1);ImGui::Text("%u",w.ammo);}
            ImGui::EndTable();
        }
        ImGui::InputInt("Clip ammunition",&ui.clip,1,10);
        integer("Set ammunition in magazine",Action::WeaponClip,ui.clip);
        button("Holster current weapon",Action::WeaponUnequip);
        button("Drop current weapon",Action::WeaponDrop);
        button("Give complete episode loadout",Action::GiveAllWeapons);
        button("Remove all weapons",Action::RemoveWeapons);
        ImGui::TextWrapped("Save and restore complete weapon inventories in Presets.");
        break;
    case 13:
        if(ImGui::BeginTabBar("worldToolTabs")) {
            if(ImGui::BeginTabItem("Visuals")) {
                toggle("Hide HUD",Action::WorldHud,s.hudHidden);
                toggle("Hide radar",Action::WorldRadar,s.radarHidden);
                ImGui::InputTextWithHint("##timecycle","Timecycle modifier name",ui.timecycle,sizeof(ui.timecycle));
                namedCommand("Apply timecycle modifier",Action::WorldTimecycle,ui.timecycle);
                button("Clear timecycle modifier",Action::WorldTimecycleClear);
                ImGui::SliderInt("Maximum wanted level",&ui.wantedMax,0,6);
                integer("Apply maximum wanted limit",Action::WorldMaxWanted,ui.wantedMax);
                ImGui::EndTabItem();
            }
            if(ImGui::BeginTabItem("Area cleanup")) {
                ImGui::InputFloat("Radius (m)",&ui.clearRadius,10.f,50.f,"%.1f");
                choose("Entity type",ui.clearType,{"Vehicles","Pedestrians","Objects","Everything"});
                ImGui::TextWrapped("Game cleanup natives may remove ambient entities or interfere with missions. Use them in free roam.");
                ImGui::Checkbox("I want to clear this selected area",&ui.clearArmed);
                ImGui::BeginDisabled(!ui.clearArmed);
                if(ImGui::Button("Clear surrounding area",ImVec2(-1,0))) {
                    Command c{Action::WorldClear,false,u(ui.clearType)};c.number=ui.clearRadius;submit(c);ui.clearArmed=false;
                }
                ImGui::EndDisabled();
                number("Extinguish surrounding fires",Action::WorldFireClear,ui.clearRadius);
                ImGui::EndTabItem();
            }
            if(ImGui::BeginTabItem("Map markers")) {
                ImGui::InputTextWithHint("##markername","Marker name",ui.markerName,sizeof(ui.markerName));
                ImGui::InputFloat3("Coordinates",&ui.markerPosition.x);
                if(ImGui::Button("Use current position",ImVec2(-1,0)))ui.markerPosition=p.pos;
                if(ImGui::Button("Create marker",ImVec2(-1,0))) {Command c{Action::WorldMarkerAdd};c.text=ui.markerName;c.position=ui.markerPosition;submit(c);}
                if(ImGui::BeginListBox("##markers",ImVec2(-1,ImGui::GetTextLineHeightWithSpacing()*6))) {
                    for(const auto& marker:s.markers){ImGui::PushID(static_cast<int>(marker.serial));if(ImGui::Selectable(marker.name.c_str(),ui.selectedMarker==marker.serial))ui.selectedMarker=marker.serial;ImGui::PopID();}
                    ImGui::EndListBox();
                }
                if(ImGui::Button("Remove selected marker",ImVec2(-1,0)))submit({Action::WorldMarkerRemove,false,ui.selectedMarker});
                button("Remove all trainer map markers",Action::WorldMarkerClear);
                ImGui::EndTabItem();
            }
            ImGui::EndTabBar();
        }
        break;
    case 14: {
        aurora::section("Quick ambient spawn");
        choose("Pedestrian",ui.randomType,{"Random civilian","Random male","Random female"});
        ImGui::Checkbox("Wander after spawning",&ui.randomWander);
        if(ImGui::Button("Spawn random pedestrian",ImVec2(-1,0)))submit({Action::RandomPed,ui.randomWander,u(ui.randomType)});
        aurora::section("Tracked entities");
        if(ImGui::BeginListBox("##studioEntities",ImVec2(-1,ImGui::GetTextLineHeightWithSpacing()*6))) {
            for(const auto& e:a.entities) {
                const char* type=e.kind==ModelKind::Vehicle?"Vehicle":e.kind==ModelKind::Ped?"Pedestrian":"Object";
                char name[100]{};std::snprintf(name,sizeof(name),"%s #%u  %08X",type,e.serial,e.model);
                ImGui::PushID(static_cast<int>(e.serial));
                if(ImGui::Selectable(name,ui.selectedPed==e.serial))ui.selectedPed=e.serial;
                ImGui::PopID();
            }
            ImGui::EndListBox();
        }
        auto selected=std::find_if(a.entities.begin(),a.entities.end(),[&](const auto& e){return e.serial==ui.selectedPed;});
        auto entityAction=[&](const char* label,Action a,bool on=false,unsigned extra=0,unsigned third=0) {
            if(ImGui::Button(label,ImVec2(-1,0))) {Command c{a,on,ui.selectedPed,extra};c.third=third;submit(c);}
        };
        ImGui::BeginDisabled(selected==a.entities.end());
        entityAction("Duplicate model",Action::EntityClone);
        entityAction("Add entity map blip",Action::EntityBlip,true);
        entityAction("Remove entity map blip",Action::EntityBlip);
        if(selected!=a.entities.end()&&selected->kind==ModelKind::Vehicle)entityAction("Enter tracked vehicle",Action::VehicleEnterTracked);
        if(selected!=a.entities.end()&&selected->kind==ModelKind::Ped) {
            aurora::section("Companion behavior");
            entityAction("Join player group (unarmed)",Action::EntityFollow);
            entityAction("Recruit armed companion",Action::EntityGuard,true);
            entityAction("Dismiss companion",Action::EntityGuard);
            entityAction("Never leave group",Action::EntityNoLeaveGroup,true);
            entityAction("Allow leaving group",Action::EntityNoLeaveGroup);
            entityAction("Guard current position",Action::EntityGuardPosition);
            entityAction("Wander",Action::EntityWander);
            entityAction("Ignore ambient events",Action::EntityBlockEvents,true);
            entityAction("Allow ambient events",Action::EntityBlockEvents);
            ImGui::InputInt("Task duration (ms)",&ui.pedDuration,500,1000);
            entityAction("Stand still",Action::EntityStand,false,u(ui.pedDuration));
            entityAction("Hands up",Action::EntityHandsUp,false,u(ui.pedDuration));
            entityAction("Clear tasks",Action::EntityClearTasks);
            ImGui::InputInt("Passenger seat index",&ui.pedSeat);
            entityAction("Enter my current vehicle",Action::EntityEnterCar,false,u(ui.pedSeat));
            entityAction("Leave vehicle",Action::EntityExitCar);
            aurora::section("Companion properties");
            ImGui::InputInt("Health",&ui.pedHealth,10,100);entityAction("Set health",Action::EntityHealth,false,u(ui.pedHealth));
            ImGui::InputInt("Armour",&ui.pedArmour,10,100);entityAction("Add armour",Action::EntityArmour,false,u(ui.pedArmour));
            ImGui::SliderInt("Accuracy",&ui.pedAccuracy,0,100);entityAction("Apply accuracy",Action::EntityAccuracy,false,u(ui.pedAccuracy));
            ImGui::InputInt("Weapon ID",&ui.pedWeapon);
            ImGui::InputInt("Weapon ammunition",&ui.pedAmmo,10,100);
            entityAction("Give weapon",Action::EntityWeapon,false,u(ui.pedWeapon),u(ui.pedAmmo));
            entityAction("Disarm",Action::EntityDisarm);
        }
        ImGui::EndDisabled();
        aurora::section("Bulk cleanup");
        choose("Tracked category",ui.massType,{"Vehicles","Pedestrians","Objects","All"});
        ImGui::Checkbox("Confirm bulk cleanup",&ui.massArmed);
        ImGui::BeginDisabled(!ui.massArmed);
        if(ImGui::Button("Delete selected tracked category",ImVec2(-1,0))){submit({Action::EntityMassDelete,false,0,u(ui.massType)});ui.massArmed=false;}
        if(ImGui::Button("Release selected tracked category",ImVec2(-1,0))){submit({Action::EntityMassRelease,false,0,u(ui.massType)});ui.massArmed=false;}
        ImGui::EndDisabled();
        break;
    }
    case 15: {
        if(s.trainDriverSerial) {
            aurora::section("Manual train driving");
            ImGui::Text("Train #%u  |  %s",s.trainDriverSerial,s.trainDriverReverse?"Reverse":"Forward");
            ImGui::Text("Requested speed %.1f km/h",std::abs(s.trainDriverCommand)*3.6f);
            ImGui::Text("Camera: %s",s.trainDriverChase?"Chase":"Cab");
            ImGui::TextWrapped("Close the menu to drive. W accelerate, S brake, Space emergency stop, R reverse while stopped, C switch camera, F exit.");
            ImGui::TextDisabled("Opening the menu or losing focus applies the brake.");
            button("Switch cab / chase camera",Action::TrainDriverCamera);
            button("Exit manual driving",Action::TrainDriverExit);
            break;
        }
        aurora::section("Create subway train");
        ImGui::InputFloat3("Track coordinates",&ui.trainPosition.x);
        if(ImGui::Button("Use known track point"))ui.trainPosition={1402.1f,810.9f,47.8f};
        ImGui::SameLine();if(ImGui::Button("Use current position"))ui.trainPosition=p.pos;
        aurora::switchRow("Reverse direction at creation",&ui.trainDirection);
        ImGui::BeginDisabled(s.trainPending||a.modelPending||v.spawnPending||v.waypointPending);
        if(ImGui::Button("Create subway train (stopped)",ImVec2(-1,0))){Command c{Action::TrainSpawn,ui.trainDirection};c.position=ui.trainPosition;submit(c);}
        ImGui::EndDisabled();
        if(s.trainPending)button("Cancel train model request",Action::TrainCancel);
        ImGui::TextWrapped("Choose a clear point on a subway track. New trains request a stop hold immediately.");
        aurora::section("Tracked trains");
        // Select the newest train automatically if no valid selection remains.
        if(std::none_of(s.trains.begin(),s.trains.end(),[&](const auto& t){return t.serial==ui.selectedTrain;}))
            ui.selectedTrain=s.trains.empty()?0:s.trains.back().serial;
        if(ImGui::BeginListBox("##trains",ImVec2(-1,ImGui::GetTextLineHeightWithSpacing()*4))) {
            for(const auto& t:s.trains) {
                char name[128]{};
                if(t.measured)std::snprintf(name,sizeof(name),"Train #%u | %.1f km/h | %s##train%u",t.serial,std::abs(*t.measured)*3.6f,trainModeLabel(t.motion.mode),t.serial);
                else std::snprintf(name,sizeof(name),"Train #%u | Speed unavailable | %s##train%u",t.serial,trainModeLabel(t.motion.mode),t.serial);
                if(ImGui::Selectable(name,ui.selectedTrain==t.serial))ui.selectedTrain=t.serial;
            }
            ImGui::EndListBox();
        }
        const auto selected=std::find_if(s.trains.begin(),s.trains.end(),[&](const auto& t){return t.serial==ui.selectedTrain;});
        const bool hasTrain=selected!=s.trains.end();
        aurora::section("Driving controls");
        if(hasTrain) {
            const auto& t=*selected;
            ImGui::Text("Model %08X  |  %s",t.model,trainModeLabel(t.motion.mode));
            if(t.measured)ImGui::TextColored(aurora::accent(),"Live speed %.1f km/h  (%.2f m/s)",std::abs(*t.measured)*3.6f,std::abs(*t.measured));
            else ImGui::TextDisabled("Live speed unavailable; targets are requests, not confirmed speeds.");
            if(t.motion.mode==TrainMode::Transition||t.motion.mode==TrainMode::Cruise||t.motion.mode==TrainMode::Hold)
                ImGui::Text("Target %.2f m/s   |   Commanded %.2f m/s",t.motion.target,t.motion.commanded);
            if(t.motion.mode==TrainMode::Hold&&t.measured)
                ImGui::TextDisabled("%s",std::abs(*t.measured)<=.15f?"Reported speed near zero":"Stop hold active; waiting for speed to reach zero");
            if(t.motion.mode==TrainMode::Fault)ImGui::TextWrapped("A train native failed; repeated updates stopped. Retry a control to recover.");
        } else ImGui::TextDisabled("Create or select a tracked train.");
        ImGui::BeginDisabled(!hasTrain);
        auto drive=[&](Action action,float value=0.f,bool flag=false) {
            Command c{action,flag,ui.selectedTrain};c.number=value;c.trainRates={ui.trainAccel,ui.trainBrake};submit(c);
        };
        ImGui::InputFloat("Target speed (m/s)",&ui.trainSpeed,2.f,10.f,"%.1f");
        ImGui::InputFloat("Acceleration (m/s²)",&ui.trainAccel,.5f,2.f,"%.1f");
        ImGui::InputFloat("Braking (m/s²)",&ui.trainBrake,.5f,2.f,"%.1f");
        ImGui::InputFloat("Speed step (m/s)",&ui.trainStep,1.f,5.f,"%.1f");
        const bool ratesOk=TrainMotion::validRates(ui.trainAccel,ui.trainBrake);
        ImGui::BeginDisabled(!ratesOk||v.spawnPending||v.waypointPending||a.modelPending||s.trainPending);
        if(ImGui::Button("Board and drive selected train",ImVec2(-1,0)))drive(Action::TrainDriverEnter);
        ImGui::EndDisabled();
        ImGui::TextWrapped("Stand near a stopped train. Scripted cab mode attaches your character; exiting returns to your boarding position.");
        ImGui::BeginDisabled(!ratesOk||!std::isfinite(ui.trainSpeed));
        if(ImGui::Button("Apply target gradually",ImVec2(-1,0)))drive(Action::TrainSpeed,ui.trainSpeed);
        ImGui::EndDisabled();
        ImGui::BeginDisabled(!ratesOk||!std::isfinite(ui.trainStep)||ui.trainStep<=0);
        const float half=std::max(1.f,(ImGui::GetContentRegionAvail().x-ImGui::GetStyle().ItemSpacing.x)*.5f);
        if(ImGui::Button("Slow down",{half,0}))drive(Action::TrainAdjust,-ui.trainStep);
        ImGui::SameLine();if(ImGui::Button("Speed up",{-1,0}))drive(Action::TrainAdjust,ui.trainStep);
        ImGui::EndDisabled();
        ImGui::BeginDisabled(!ratesOk);
        if(ImGui::Button("Brake gradually to stop",ImVec2(-1,0)))drive(Action::TrainBrake);
        if(ImGui::Button("Resume last nonzero target",ImVec2(-1,0)))drive(Action::TrainResume);
        ImGui::EndDisabled();
        if(ImGui::Button("Stop immediately / hold",ImVec2(-1,0)))drive(Action::TrainStop);
        if(ImGui::Button("Release speed control",ImVec2(-1,0)))drive(Action::TrainNative);
        ImGui::TextWrapped("Speed values are m/s. Negative targets request reverse motion; changes of direction pass through zero. The engine may cap speeds.");
        aurora::section("Station behaviour");
        if(hasTrain&&selected->stationStopsKnown) {
            bool enabled=selected->stationStops;
            if(aurora::switchRow("Native station stops",&enabled))drive(Action::TrainStationStops,0,enabled);
        } else {
            if(ImGui::Button("Enable station stops",ImVec2(-1,0)))drive(Action::TrainStationStops,0,true);
            if(ImGui::Button("Disable station stops",ImVec2(-1,0)))drive(Action::TrainStationStops,0,false);
        }
        ImGui::TextWrapped("Station stops are a native game request. Ramping or stop hold takes priority; release speed control for native operation.");
        aurora::section("Ownership");
        if(ImGui::Button("Release train",ImVec2(-1,0)))submit({Action::TrainRelease,false,ui.selectedTrain});
        if(ImGui::Button("Delete train",ImVec2(-1,0)))submit({Action::TrainDelete,false,ui.selectedTrain});
        ImGui::EndDisabled();
        break;
    }
    case 16:
        ImGui::TextDisabled("%s",s.presetsLoaded?"Local preset file loaded":"Preset file not loaded");
        button("Reload preset file",Action::PresetReload);
        ImGui::InputTextWithHint("##presetName","Name for new or replacement preset",ui.presetName,sizeof(ui.presetName));
        if(ImGui::BeginTabBar("presetsTabs")) {
            if(ImGui::BeginTabItem("Vehicles")) {
                ImGui::BeginDisabled(!p.car||!s.presetsLoaded||!ui.presetName[0]);namedCommand("Save / replace current vehicle preset",Action::VehiclePresetSave,ui.presetName);ImGui::EndDisabled();
                presetList("##vehiclePresets",s.presets.vehicles,ui.selectedVehiclePreset);
                ImGui::BeginDisabled(ui.selectedVehiclePreset.empty());
                ImGui::Checkbox("Enter driver seat when spawned",&ui.presetEnter);
                namedCommand("Spawn saved vehicle",Action::VehiclePresetSpawn,ui.selectedVehiclePreset,ui.presetEnter);
                ImGui::BeginDisabled(!p.car);namedCommand("Apply to matching driven vehicle",Action::VehiclePresetApply,ui.selectedVehiclePreset);ImGui::EndDisabled();
                namedCommand("Delete vehicle preset",Action::VehiclePresetDelete,ui.selectedVehiclePreset);
                ImGui::EndDisabled();ImGui::EndTabItem();
            }
            if(ImGui::BeginTabItem("Outfits")) {
                ImGui::BeginDisabled(!s.presetsLoaded||!ui.presetName[0]);namedCommand("Save / replace current outfit",Action::OutfitPresetSave,ui.presetName);ImGui::EndDisabled();
                presetList("##outfitPresets",s.presets.outfits,ui.selectedOutfitPreset);
                ImGui::BeginDisabled(ui.selectedOutfitPreset.empty());
                namedCommand("Switch to saved character model",Action::OutfitPresetModel,ui.selectedOutfitPreset);
                namedCommand("Apply saved outfit",Action::OutfitPresetApply,ui.selectedOutfitPreset);
                namedCommand("Delete outfit preset",Action::OutfitPresetDelete,ui.selectedOutfitPreset);
                ImGui::EndDisabled();ImGui::EndTabItem();
            }
            if(ImGui::BeginTabItem("Weapon loadouts")) {
                ImGui::BeginDisabled(!s.presetsLoaded||!ui.presetName[0]);namedCommand("Save / replace current inventory",Action::LoadoutPresetSave,ui.presetName);ImGui::EndDisabled();
                presetList("##loadoutPresets",s.presets.loadouts,ui.selectedLoadoutPreset);
                ImGui::BeginDisabled(ui.selectedLoadoutPreset.empty());
                ImGui::Checkbox("Replace existing weapons",&ui.loadoutReplace);
                namedCommand("Apply saved loadout",Action::LoadoutPresetApply,ui.selectedLoadoutPreset,ui.loadoutReplace);
                namedCommand("Delete loadout preset",Action::LoadoutPresetDelete,ui.selectedLoadoutPreset);
                ImGui::EndDisabled();ImGui::EndTabItem();
            }
            ImGui::EndTabBar();
        }
        break;
    case 17:
        aurora::section("Free camera");
        toggle("Enable script camera",Action::Camera,s.camera);
        ImGui::InputFloat("Camera speed (m/s)",&ui.cameraSpeed,5.f,20.f,"%.1f");
        number("Apply camera movement speed",Action::CameraSpeed,ui.cameraSpeed);
        ImGui::SliderFloat("Field of view",&ui.fov,5.f,150.f,"%.0f degrees");
        ImGui::BeginDisabled(!s.camera);number("Apply camera FOV",Action::CameraFov,ui.fov);ImGui::EndDisabled();
        button("Restore gameplay camera",Action::CameraReset);
        if(s.camera) {
            ImGui::Text("Camera position: %.1f, %.1f, %.1f",s.cameraPos.x,s.cameraPos.y,s.cameraPos.z);
            ImGui::Text("Pitch %.1f  Yaw %.1f  FOV %.1f",s.cameraRot.x,s.cameraRot.z,s.cameraFov);
        }
        ImGui::TextWrapped("Close menu. Numpad 8/2 move, 4/6 strafe, 9/3 vertical, 7/1 rotate; Up/Down pitch and Shift boost. The player stays in the world.");
        toggle("Hide HUD",Action::WorldHud,s.hudHidden);
        toggle("Hide radar",Action::WorldRadar,s.radarHidden);
        ImGui::TextWrapped("Avoid scripted cutscenes while free camera is active. Restore before loading a save.");
        break;
    default:break;
    }
}
}

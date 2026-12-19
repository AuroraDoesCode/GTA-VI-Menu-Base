void Dashboard::draw_black_hole(bool disaster) {
    const auto state=game_->black_hole_status();
    ImGui::PushID("sandbox_black_hole");
    section(disaster?"Disasters":"Physics fields");
    {
        auto& s=disaster?disaster_settings_:black_hole_settings_;
        if(disaster){
            int choice=s.mode==black_hole::Mode::Earthquake?1:0;
            if(ImGui::Combo("Effect",&choice,"Meteor shower\0Earthquake\0"))s.mode=choice?black_hole::Mode::Earthquake:black_hole::Mode::MeteorShower;
        }else{
            constexpr black_hole::Mode modes[]={black_hole::Mode::BlackHole,black_hole::Mode::Tornado,black_hole::Mode::Telekinesis,black_hole::Mode::GravityInverter,black_hole::Mode::ForceField,black_hole::Mode::Shockwave,black_hole::Mode::LowGravityCars};
            const char* labels[]={"Black hole","Tornado","Telekinesis (fixed target)","Gravity inverter","Force field","Shockwave","Low-gravity cars"};
            int choice=0;for(int j=0;j<7;++j)if(s.mode==modes[j])choice=j;
            if(ImGui::Combo("Effect",&choice,labels,7)){s.mode=modes[choice];s.affects=s.mode==black_hole::Mode::LowGravityCars?black_hole::Affects::Vehicles:black_hole::Affects::All;}
        }
        const bool meteor=s.mode==black_hole::Mode::MeteorShower;
        const bool quake=s.mode==black_hole::Mode::Earthquake;
        if(meteor){
            ImGui::SliderFloat("Strike radius",&s.meteor_radius,20.f,120.f,"%.0f m");
            s.meteor_safe=std::min(s.meteor_safe,s.meteor_radius-1.f);
            ImGui::SliderFloat("Player exclusion radius",&s.meteor_safe,12.f,std::min(60.f,s.meteor_radius-1.f),"%.0f m");
            ImGui::SliderFloat("Strikes per second",&s.meteor_rate,.25f,3.f,"%.2f");
            ImGui::SliderFloat("Explosion size",&s.meteor_size,.1f,2.f,"%.1f");
            note("Real in-game explosions in an annulus around your player; may damage nearby game entities. Avoid active missions. Exclusion radius is not a damage guarantee.");
        }else{
        const bool hole=s.mode==black_hole::Mode::BlackHole;
        const bool v_props=hole&&is_gta_v(game_->identity().target);
        if(!hole&&!quake)note("Physics-field approximation. No persistent gravity changes.");
        ImGui::SliderFloat(quake?"Earthquake radius":"Reach",&s.reach,5.f,120.f,"%.0f m");
        if(quake){
            ImGui::SliderFloat("Strength",&s.quake_strength,.5f,10.f,"%.1f");
            ImGui::SliderFloat("Pulse rate",&s.quake_rate,2.f,8.f,"%.1f / s");
            ImGui::Checkbox("Camera shake",&s.quake_camera);
            ImGui::Checkbox("Follow player",&s.quake_follow_player);
            note("Timed ground impulses with distance falloff; airborne and recently hit entities are skipped. Camera jolts occur only inside the earthquake radius.");
        }else ImGui::SliderFloat(s.mode==black_hole::Mode::Shockwave?"Strength":s.mode==black_hole::Mode::Tornado?"Spin / attraction":"Pull speed",&s.pull,2.f,80.f,"%.0f m/s");
        if(s.mode==black_hole::Mode::Tornado){
            ImGui::SliderFloat("Swirl",&s.swirl,0.f,1.5f,"%.2f");
            ImGui::SliderFloat("Funnel radius",&s.tornado_radius,2.f,40.f,"%.0f m");
            ImGui::SliderFloat("Funnel height",&s.tornado_height,8.f,60.f,"%.0f m");
            ImGui::SliderFloat("Lift speed",&s.tornado_lift,2.f,30.f,"%.0f m/s");
            note("Ground-anchored vortex; radius is capped by reach. Entities spiral up, eject at the top and may be caught again after four seconds.");
        }
        s.core=std::min(s.core,s.reach);
        if(hole){
            if(!black_hole::singularity(s))s.core_behaviour=black_hole::CoreBehaviour::CrushAndConsume;
            int core=s.core_behaviour==black_hole::CoreBehaviour::Accumulate?1:0;
            if(ImGui::Combo("Core behaviour",&core,"Crush & consume\0Hold only\0"))s.core_behaviour=core?black_hole::CoreBehaviour::Accumulate:black_hole::CoreBehaviour::CrushAndConsume;
            ImGui::SliderFloat("Capture radius",&s.core,1.f,std::min(10.f,s.reach),"%.1f m");
            if(core==0){
                ImGui::SliderFloat("Crush duration",&s.crush_seconds,.25f,3.f,"%.2f s");
                ImGui::SliderFloat("Hold before removal",&s.hold_seconds,.5f,15.f,"%.1f s");
            }
            note(core==0?"Pull inward, contain, request damage, then remove after the hold.":"Pull inward and hold until stopped; no damage or deletion requests.");
        }
        if((!quake||!s.quake_follow_player)&&ImGui::CollapsingHeader(quake?"Epicentre placement":"Placement & appearance")) {
            int placement=static_cast<int>(s.placement);
            if(ImGui::Combo("Placement",&placement,"Camera aim\0In front of player\0"))s.placement=static_cast<black_hole::Placement>(placement);
            ImGui::SliderFloat("Fallback / forward distance",&s.placement_distance,5.f,120.f,"%.0f m");
            if(!quake&&s.mode!=black_hole::Mode::Tornado)ImGui::SliderFloat("Placement height",&s.height,0.f,40.f,"%.0f m");
            if(!hole&&!quake&&s.mode!=black_hole::Mode::Tornado)ImGui::SliderFloat("Core",&s.core,1.f,std::min(10.f,s.reach),"%.1f m");
            if(!quake){int look=s.look==black_hole::Look::Invisible?1:0;
            if(ImGui::Combo("Look",&look,"Native game effects\0Invisible\0"))s.look=look?black_hole::Look::Invisible:black_hole::Look::GameEffects;}
        }
        if(!v_props&&(s.affects==black_hole::Affects::All||s.affects==black_hole::Affects::Props))s.affects=black_hole::Affects::Both;
        if(s.mode==black_hole::Mode::LowGravityCars)s.affects=black_hole::Affects::Vehicles;
        int affects=static_cast<int>(s.affects);
        ImGui::BeginDisabled(s.mode==black_hole::Mode::LowGravityCars);
        if(ImGui::Combo("Affects",&affects,v_props?"Peds and vehicles\0Peds only\0Vehicles only\0All supported entities\0Dynamic props only\0":hole?"Peds and vehicles\0Peds only\0Vehicles only\0":"Peds and empty vehicles\0Peds only\0Empty vehicles only\0"))
            s.affects=static_cast<black_hole::Affects>(affects);
        ImGui::EndDisabled();
        if(!hole)note("Known personal vehicles are excluded. Other modes target empty vehicles; ownership of unmarked parked cars is not proven.");
        if(hole){note("Personal-car protection: current, last, remembered, map-marked, mission and driverless vehicles are excluded. Only positively NPC-driven traffic is targeted; avoid active missions.");note(v_props?"Props: spawned objects plus limited ambient model search. No full world pool.":"Props: no supported object enumeration for this edition.");}
        }
        const auto send=[&](black_hole::Operation op){
            black_hole_request_status_=game_->request_black_hole({op,s})?"Request accepted":"Request refused";
        };
        ImGui::BeginDisabled(!state.available||state.request_pending);
        if(ImGui::Button(meteor?"Start / restart meteor shower":quake?"Start / restart earthquake":state.active?"Reposition field":"Place field",{-1,0})) send(black_hole::Operation::Place);
        ImGui::BeginDisabled(!state.active);
        if(quake&&state.mode==black_hole::Mode::Earthquake){
            pair_buttons("quake_update","Apply settings","Stop earthquake",[&]{send(black_hole::Operation::Update);},[&]{send(black_hole::Operation::Stop);});
        } else if(meteor) {
            if(ImGui::Button("Apply settings",{-1,0}))send(black_hole::Operation::Update);
        } else pair_buttons("field_update","Apply settings",state.mode==black_hole::Mode::BlackHole?"Close singularity":"Collapse field",[&]{send(black_hole::Operation::Update);},[&]{send(black_hole::Operation::Collapse);});
        ImGui::EndDisabled();
        ImGui::EndDisabled();
        if(ImGui::Button("Restore defaults",{-1,0})){s={};if(disaster)s.mode=quake?black_hole::Mode::Earthquake:black_hole::Mode::MeteorShower;}
        if(state.active&&state.mode==black_hole::Mode::MeteorShower)ImGui::Text("Strikes dispatched: %u",state.affected);
        else if(state.active&&state.mode!=black_hole::Mode::Earthquake) ImGui::Text("Center: %.1f / %.1f / %.1f | Affected: %u | Removed: %u",state.center.x,state.center.y,state.center.z,state.affected,state.swallowed);
        if(state.active&&state.mode==black_hole::Mode::Tornado)ImGui::Text("Ejections: %u",state.tornado_ejected);
        if(state.active&&state.mode==black_hole::Mode::Earthquake){
            ImGui::Text("Epicentre: %.1f / %.1f / %.1f",state.center.x,state.center.y,state.center.z);
            ImGui::Text("Pulses: %u | Impulses dispatched: %u",state.quake_pulses,state.quake_impulses);
            ImGui::Text("Last pulse: %u peds / %u vehicles",state.quake_peds,state.quake_vehicles);
            ImGui::Text("Airborne: %u | Cooldown: %u | Air state unknown: %u",state.quake_airborne,state.quake_cooldown,state.quake_air_unknown);
            if(state.quake_force_failures)ImGui::Text("Force dispatch failures: %u",state.quake_force_failures);
            ImGui::Text("Camera jolts: %u | Failures: %u",state.quake_camera_jolts,state.quake_camera_failures);
            note(state.quake_camera_message);
        }
        if(state.active&&state.mode!=black_hole::Mode::MeteorShower&&state.mode!=black_hole::Mode::Earthquake){
            ImGui::Text("Particle handles: %u / %u",state.fx_handles,state.fx_expected);
            if(state.fx_moved||state.fx_move_failures||state.fx_readback_unknown)ImGui::Text("Moved: %u | Failed: %u | Unknown: %u",state.fx_moved,state.fx_move_failures,state.fx_readback_unknown);
            if(state.fx_tick_ms>0&&state.look!=black_hole::Look::Invisible)ImGui::Text("Visual tick: %.0f ms",state.fx_tick_ms);
            note(state.fx_message);
        }
        if(state.active&&state.mode==black_hole::Mode::BlackHole){
            ImGui::Text("Attracting: %u | Crushing: %u | Held: %u",state.attracting,state.crushing,state.held);
            ImGui::Text("Damage requests: %u | No damage dispatch: %u",state.damage_requests,state.damage_unavailable);
            ImGui::Text("Removal failures: %u | Released for reacquisition: %u",state.failed_removals,state.released);
        }
        if(state.active&&state.mode!=black_hole::Mode::MeteorShower&&ImGui::CollapsingHeader("Target diagnostics")){
            ImGui::Text("Selected: %u peds / %u vehicles / %u props",state.selected[0],state.selected[1],state.selected[2]);
            ImGui::Text("Scanned: %u | Skipped: %u | Budget limited: %u",state.considered,state.rejected,state.budget_limited);
            ImGui::Text("Protected: %u | Invalid/unreadable: %u | Static: %u",state.protected_skips,state.unreadable_skips,state.static_skips);
            ImGui::Text("Vehicle protection skips: %u",state.vehicle_protection_skips);
            ImGui::Text("Out of range: %u | Already held: %u | Retry delay: %u",state.range_skips,state.held_skips,state.cooldown_skips);
            if(state.scan_deferred)ImGui::Text("Discovery overflow/deferred: %u",state.scan_deferred);
        }
        ImGui::TextWrapped("%s",state.message);
        if(state.request_pending)note("Waiting for game-thread placement");
        if(state.cleanup_pending)note("Previous particles awaiting cleanup; placement remains available");
        if(*black_hole_request_status_) note(black_hole_request_status_);
        if(state.active||state.pending)note("Stop the field before unloading.");
        if(ImGui::CollapsingHeader("Effect details")) {
            note("The singularity has no physical swirl or collapse blast. Timers start independently when targets enter the core. The player, current vehicle and their attached assembly are protected; mission entities are eligible and removal can break a mission. Unreadable identities and static props are refused. Damage requests are not proof of destruction. Height applies on reposition. Closing cancels pending removals.");
            if(game_->identity().target==GameTarget::GtaVI)note("GTA VI adapter: visual behaviour requires in-game verification.");
        }
    }
    ImGui::PopID();
}

void Dashboard::draw_sandbox_burst(bool launcher_only) {
    ImGui::PushID("sandbox_burst");
    if(is_gta_v(game_->identity().target)){
        section(launcher_only?"Vehicle launcher":"Entity rain");
        const auto s=game_->snapshot();
        int type=launcher_only?0:std::clamp(sandbox_spawn_type_,1,3);
        if(!launcher_only){int choice=type-1;if(ImGui::Combo("Spawner effect",&choice,"Car rain\0Ped / animal rain\0Falling props\0")){
            type=choice+1;std::snprintf(sandbox_spawn_model_,sizeof(sandbox_spawn_model_),"%s",type==2?"a_m_m_business_01":type==3?"prop_rock_4_big2":"adder");}
        }
        if(sandbox_spawn_type_!=type){sandbox_spawn_type_=type;std::snprintf(sandbox_spawn_model_,sizeof(sandbox_spawn_model_),"%s",type==2?"a_m_m_business_01":type==3?"prop_rock_4_big2":"adder");}
        ImGui::InputTextWithHint("##sandbox_model","Model name or 0x hash",sandbox_spawn_model_,sizeof(sandbox_spawn_model_));
        uint32_t model=0;const std::string_view input(sandbox_spawn_model_);
        if(input.starts_with("0x")){auto r=std::from_chars(input.data()+2,input.data()+input.size(),model,16);if(r.ec!=std::errc{}||r.ptr!=input.data()+input.size())model=0;}
        else if(v_vehicle::valid_model_name(input))model=v_vehicle::model_hash(input);
        const bool launcher=sandbox_spawn_type_==0;
        if(launcher)ImGui::SliderFloat("Launch speed",&sandbox_launch_speed_,10.f,100.f,"%.0f m/s");
        else{ImGui::SliderFloat("Drop height",&sandbox_rain_height_,10.f,40.f,"%.0f m");ImGui::SliderInt("Drop count",&sandbox_rain_count_,1,8);}
        ImGui::BeginDisabled(!model||!s.spawn_available||s.spawn_busy||s.in_vehicle);
        if(ImGui::Button(launcher?"Launch vehicle forward":"Start drop burst",{-1,0})){
            VehicleAction a{sandbox_spawn_type_==2?VehicleKind::SpawnPed:sandbox_spawn_type_==3?VehicleKind::SpawnObject:VehicleKind::Spawn};
            a.model=model;a.ground=false;a.placement=launcher?SpawnPlacement::Launch:SpawnPlacement::Rain;a.value=launcher?sandbox_launch_speed_:sandbox_rain_height_;a.spawn_count=launcher?1u:static_cast<unsigned>(sandbox_rain_count_);
            black_hole_request_status_=game_->request_vehicle_action(a)?"Sandbox spawn queued":"Sandbox spawn refused";
        }
        ImGui::EndDisabled();
        ImGui::TextWrapped("%s | %s",black_hole_request_status_,s.vehicle_status);
        note("Stand on foot in an open area. Launcher follows player heading, not weapon fire. Rain is a bounded burst, not a persistent loop; props are physical drops, not explosions. Existing Story Mode and model checks apply.");
    }
    else note("Vehicle launcher and entity rain are not available for GTA VI yet.");
    ImGui::PopID();
}

void Dashboard::draw_sandbox() {
    const auto sample=game_->snapshot();const bool vi=game_->identity().target==GameTarget::GtaVI;
    const char* tabs[]={"Peds & animals","Vehicles","Objects","Physics","Disasters","Entities"};
    tab_row("sandbox_tabs",tabs,6,sandbox_tab_);
    const auto field=game_->black_hole_status();
    if(field.active||field.pending){
        ImGui::Text("Active field | %u affecting | %u removed",field.affected,field.swallowed);
        if(ImGui::Button("Stop active field",{-1,0}))game_->request_black_hole({black_hole::Operation::Stop,{}});
    }
    switch(sandbox_tab_){
    case ui::SandboxPeds:
        if(vi)draw_ped_catalogue();else draw_entity_hash_spawner(sample,1);
        break;
    case ui::SandboxVehicles:
        if(ImGui::Button("Open vehicle catalogue",{-1,0})){page_=2;vehicle_group_=0;v_vehicle_tab_=0;}
        draw_sandbox_burst(true);break;
    case ui::SandboxObjects:
        if(vi)draw_asset_catalogue(16);else {draw_entity_hash_spawner(sample,2);draw_object_scene(sample);}break;
    case ui::SandboxDisasters:
        draw_black_hole(true);draw_sandbox_burst(false);break;
    case ui::SandboxEntities:
        section("Spawned entity tracking");
        if(vi){ImGui::Text("Tracked spawned peds: %u / 32",sample.ped_spawned_count);ImGui::TextWrapped("%s",sample.ped_spawn_status);}
        else ImGui::TextWrapped("%s",sample.vehicle_status);
        note("Manual entity editing and deletion are not implemented in this view. The singularity handles eligible nearby entities independently.");
        section("Active physics");
        ImGui::Text("Attracting: %u | Crushing: %u | Held: %u",field.attracting,field.crushing,field.held);
        ImGui::Text("Removed: %u | Removal failures: %u",field.swallowed,field.failed_removals);
        ImGui::TextWrapped("%s",field.message);
        break;
    default:draw_black_hole();break;
    }
}

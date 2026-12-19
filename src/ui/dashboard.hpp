#pragma once
#include "platform/dx12.hpp"
#include "scripting/runtime.hpp"
#include "core/preferences.hpp"
#include "ui/hud_tools.hpp"
#include "ui/persistent_toggle.hpp"
#include "ui/session_stop.hpp"
#include "ui/quick_navigation.hpp"
#include "games/gta_vi/catalogues/asset_catalogue.hpp"
#include "games/gta_vi/features/vehicle/garage.hpp"
#include "games/gta_vi/features/player/appearance_profiles.hpp"
#include "games/gta_v_enhanced/features/common/editor_session.hpp"
#include "games/gta_v_enhanced/features/player/outfit_editor.hpp"
#include "games/gta_v_enhanced/features/vehicle/vehicle_editor.hpp"
#include "games/common/gta_v_mod_profiles.hpp"
#include "games/common/gta_v_tattoo_library.hpp"
#include "games/common/gta_v_loadout_library.hpp"
#include "games/common/gta_v_entity_catalog.hpp"
#include "games/common/object_scene.hpp"
#include <utility>
#include <unordered_map>
#include <vector>
#include <string_view>
namespace aurora {
class Dashboard {
    Dx12& graphics_;
    std::filesystem::path assets_;
    Scripts* scripts_;
    GamePort* game_;
    ui::SessionStop session_stop_;
    ImTextureID atlas_{};
    int page_ = 0;
    char navigation_search_[96]{};
    int quick_filter_=0, location_edit_=-1;
    char location_name_[97]{}, location_search_[97]{};
    std::array<float,3> location_draft_{};
    int teleport_view_=ui::TeleportCoordinates;
    bool location_favourite_=false, location_only_favourites_=false, location_verified_=false;
    const char* location_status_="";
    std::string last_destination_;
    void navigate(const ui::Destination& dest);
    std::string_view current_destination(bool vi) const;
    void draw_favourites(bool vi, bool rdr2);
    void draw_saved_locations();
    enhanced::features::EditorSession<vi::appearance::Profile, vi::appearance::Codec> vi_appearance_;
    bool vi_appearance_loaded_=false, vi_appearance_read_attempted_=false;
    char vi_appearance_name_[97]{};
    char vi_appearance_reference_query_[128]{};
    int vi_appearance_reference_kind_=0, vi_appearance_reference_gender_=0;
    bool vi_appearance_reference_dirty_=true;
    std::vector<std::size_t> vi_appearance_reference_matches_;
    const char* vi_appearance_status_="";
    std::uint32_t vi_live_wardrobe_item_=0;
    void draw_vi_appearance_profiles();
    void draw_vi_live_wardrobe();
    char vi_live_wardrobe_query_[128]{};
    int vi_live_wardrobe_gender_=0;
    int vi_live_wardrobe_category_=0;
    bool vi_live_wardrobe_dirty_=true;
    std::vector<std::size_t> vi_live_wardrobe_matches_;
    char reference_query_[128]{};
    char reference_scenario_hash_[16]{};
    bool reference_playable_only_ = true;
    const char* reference_animation_status_ = "";
    int reference_tab_ = 0, reference_key_ = -1, reference_selected_ = -1;
    std::size_t reference_category_ = 0;
    float reference_position_[3]{};
    bool reference_position_confirmed_ = false;
    std::vector<std::string_view> reference_categories_;
    std::vector<std::size_t> reference_matches_;
    int player_group_ = 0, player_tab_ = 0, vehicle_group_ = 0, vehicle_tab_ = 0, vehicle_group_filter_ = 0;
    char stat_base_[16]{};
    ImGuiTextFilter stat_filter_;
    int stat_category_ = 0;
    int lua_tab_ = 0;
    ImGuiTextFilter lua_filter_;
    bool lua_running_only_ = false, lua_follow_log_ = true;
    std::size_t lua_log_count_ = 0;
    std::string lua_last_log_;
    StatId selected_stat_{};
    StatType stat_type_ = StatType::Integer;
    StatValue stat_edit_{};
    std::uint64_t stat_loaded_token_ = 0;
    bool stat_confirm_ = false;
    const char* stat_request_status_ = "";
    float teleport_[3]{}, bookmark_[3]{};
    bool bookmark_valid_ = false;
    Preferences prefs_;
    bool autoload_done_ = false;
    bool speedometer_drawn_ = false;
    bool menu_hint_drawn_ = false;
    DrawRect script_hud_bounds_{};
    std::array<DrawRect,3> visual_regions_{};
    ui::Journey journey_;
    ui::SpeedometerState speedometer_;
    ui::SpeedTelemetryMonitor speed_telemetry_;
    ui::FrameHistory frame_history_;
    ui::PersistentToggle god_toggle_, visible_toggle_{true}, heal_toggle_, ammo_toggle_;
    ui::PersistentToggle repair_toggle_, protection_toggle_, fuel_toggle_;
    ui::PersistentToggle weather_hold_toggle_, speed_hold_toggle_;
    float selected_hold_weather_ = 0.f, selected_hold_speed_ = 1.f;
    void update_persistent_toggles(const GameSnapshot& snapshot);
    void draw_visual_hud(ImVec2 screen);
    void draw_visuals();
    void draw_journey();
    int performance_preset_ = 0, environment_preset_ = 0;
    bool weather_cycle_ = false;
    int weather_cycle_seconds_ = 30;
    std::chrono::steady_clock::time_point next_weather_{};

    void draw_script_hud();
    void draw_script_windows();
    void store_preferences();
    void draw_speedometer(ImVec2 screen);
    void draw_menu_hint(ImVec2 screen);
    float health_percent_ = 100.f, dirt_ = 0.f, heading_ = 0.f;
    enhanced::features::EditorSession<enhanced::features::player::Outfit, enhanced::features::player::OutfitCodec> enhanced_outfits_;
    enhanced::features::EditorSession<enhanced::features::vehicle::VehiclePreset, enhanced::features::vehicle::VehicleCodec> enhanced_vehicle_presets_;
    char enhanced_outfit_name_[97]{}, enhanced_vehicle_name_[97]{}, enhanced_activity_search_[128]{};
    int enhanced_activity_kind_=0, enhanced_activity_selected_=-1;
    appearance::ClipPlayback clip_playback_{};
    uint32_t v_model_target_=0, v_original_model_=0;
    char v_model_name_[97]{},v_model_search_[97]{},v_outfit_new_name_[97]{};
    bool v_outfits_loaded_=false,v_outfits_read_attempted_=false;
    int v_hair_tint_=0,v_hair_highlight_=0,v_overlay_slot_=0,v_overlay_index_=0;
    float v_overlay_opacity_=1.f,v_face_amount_=0.f;
    int v_face_feature_=0,v_eye_colour_=0;
    appearance::Heritage v_heritage_{};
    int v_overlay_primary_=0,v_overlay_secondary_=0,v_tattoo_zone_=-1,v_tattoo_selected_=-1;
    bool v_confirm_tattoo_clear_=false;
    appearance::TattooSet v_tattoo_draft_{};
    v_player::TattooLibrary v_tattoo_library_{};
    char v_tattoo_set_name_[97]{};
    bool v_tattoo_loaded_=false,v_tattoo_attempted_=false;
    const char* v_tattoo_status_="";
    int rdr_outfit_preset_=0;
    float rdr_body_scale_=1.f;
    ImGuiTextFilter v_tattoo_filter_;
    int vi_bank_account_=1;
    std::int64_t vi_bank_amount_=1000;
    bool vi_bank_refused_=false;
    int v_cash_target_=0,rdr_ammo_target_=0, rdr_cash_target_=0,rdr_rank_slot_=0,rdr_rank_target_=1;
    const char* enhanced_outfit_status_="", *enhanced_vehicle_status_="";
    void draw_enhanced_wardrobe(const GameSnapshot&);
    void draw_enhanced_customization(const GameSnapshot&);
    void draw_enhanced_activities();
    char v_spawn_search_[64]{};
    char entity_model_[64]{}, tuning_name_[97]{};
    int entity_type_=0;
    char entity_search_[64]{};
    v_vehicle::EntityCatalog entity_catalog_;
    bool entity_catalog_read_=false, entity_catalog_ok_=true;
    uint32_t selected_factory_preset_=0;
    v_vehicle::ModCatalog tuning_catalog_;
    bool tuning_loaded_=false,tuning_read_attempted_=false;
    const char* tuning_status_="";
    void draw_tuning_library(const GameSnapshot&);
    void draw_entity_hash_spawner(const GameSnapshot&,int fixed_type=-1);
    int v_spawn_class_=-1, v_spawn_update_=-1, v_spawn_scope_=0;
    bool v_spawn_current_reference_only_=true;
    int v_spawn_selected_=0, v_vehicle_tab_=0, v_mod_slot_=11, v_mod_index_=0;
    int v_tint_=0, v_wheel_type_=0, v_livery_=0;
    bool v_turbo_=true, v_custom_tyres_=false, v_extra_on_=true, v_smoke_=false, v_xenon_=false;
    int v_plate_=0, v_primary_=0, v_secondary_=0, v_pearl_=0, v_wheel_colour_=0, v_extra_id_=1;
    int enhanced_health_percent_ = 100, enhanced_dirt_percent_ = 0;
    float v_run_multiplier_=1.f,v_swim_multiplier_=1.f;
    int v_weapon_index_=0; ImGuiTextFilter v_weapon_filter_;
    char v_weapon_component_[97]{},v_loadout_name_[97]{};
    int v_weapon_tint_=0,v_loadout_ammo_=0,v_loadout_entry_=0;
    appearance::Loadout v_loadout_draft_{};
    v_player::LoadoutLibrary v_loadout_library_{};
    bool v_loadout_loaded_=false,v_loadout_attempted_=false;
    const char* v_loadout_status_="";
    float v_launch_speed_=5.f;
    int v_ammo_=100,v_ped_camera_=0,v_vehicle_camera_=0;
    int v_armour_=100,v_wanted_=0,v_clothing_slot_=0,v_clothing_draw_=0,v_clothing_texture_=0;
    std::uint32_t selected_weapon_hash_ = 0;
    char live_weapon_search_[64]{};
    black_hole::Settings black_hole_settings_{};
    int sandbox_spawn_type_=0,sandbox_rain_count_=4;
    float sandbox_launch_speed_=60.f,sandbox_rain_height_=25.f;
    char sandbox_spawn_model_[64]="adder";
    const char* black_hole_request_status_="";
    void draw_sandbox();
    void draw_black_hole(bool disaster=false);
    void draw_sandbox_burst(bool launcher_only);
    int sandbox_tab_=ui::SandboxPhysics;
    black_hole::Settings disaster_settings_=[] {black_hole::Settings s;s.mode=black_hole::Mode::MeteorShower;return s;}();
    void draw_auto_drive();
    int auto_drive_mode_=0, auto_drive_style_=0;
    std::array<float,3> auto_drive_coords_{};
    const char* auto_drive_request_status_="";
    object_scene::Scene object_scene_;
    object_scene::Object object_draft_{};
    char object_model_[65]="prop_barrier_work05";
    int object_selected_=-1;
    std::array<float,3> object_anchor_{};
    bool object_anchor_valid_=false;
    const char* object_scene_status_="";
    void draw_object_scene(const GameSnapshot&);
    int world_hour_ = 12, world_minute_ = 0, world_weather_ = 0;
    float world_rain_ = 0.f, world_speed_ = 1.f;
    int vehicle_door_ = 0;
    char vehicle_model_[32]{};
    std::vector<std::uint64_t> favourite_models_, recent_models_;
    std::uint64_t last_spawned_model_ = 0;
    ImGuiTextFilter vehicle_filter_;
    vi::garage::Collection garage_;
    vi::garage::Build garage_draft_;
    char garage_name_[97]{}, garage_plate_[9]{}, garage_notes_[161]{}, garage_search_[97]{};
    int garage_selected_ = -1;
    bool garage_loaded_ = false;
    const char* garage_status_ = "";
    void draw_garage(const GameSnapshot& s);
    bool warp_spawn_ = false, ground_spawn_ = true;
    float vehicle_speed_ = 25.f, vehicle_power_ = 1.f, vehicle_top_ = 0.f;
    float vehicle_grip_ = 2.f, vehicle_jump_height_ = 3.f, vehicle_cruise_speed_ = 90.f;
    float vehicle_neon_colour_[3]{0.65f, 0.2f, 0.9f};
    bool vehicle_neon_channels_[4]{true, true, true, true};
    bool vehicle_neon_illuminate_ = true;
    std::uint64_t vehicle_neon_owner_low_=0, vehicle_neon_owner_high_=0;
    int vehicle_custom_tab_=3;
    vehicle_tuning::Target vehicle_scope_{}, tuning_ui_target_{};
    std::uint32_t tuning_ui_slot_=0,tuning_ui_item_=0;
    int tuning_ui_group_=0;
    bool tuning_names_loaded_=false,tuning_auto_inspect_=false;
    char tuning_search_[96]{};
    float tuning_paint_[3]{.65f,.2f,.9f};
    std::unordered_map<std::uint32_t,std::string> tuning_names_;
    void draw_vi_mod_shop(const GameSnapshot& s);
    custom_underglow::Settings custom_underglow_draft_{};
    float custom_underglow_rgb_[3]{.65f,.2f,.9f};
    bool custom_underglow_channels_[4]{true,true,true,true};
    int custom_underglow_effect_=0;
    const char* custom_underglow_request_="";
    int vehicle_lights_ = 0;
    const char* player_request_status_ = "";
    const char* vehicle_request_status_ = "";
    bool visible_ = true, purple_ = true, in_game_ = false;
    std::filesystem::path selected_;
    std::string asset_error_;
    Notifications local_notifications_;
    bool notices_enabled_ = true, notice_animations_ = true, native_ready_notified_ = false;
    bool counters_initialized_ = false;
    std::uint64_t ped_done_=0,ped_failed_=0,wardrobe_completion_=0,field_applied_=0,item_completion_=0;
    unsigned field_removed_=0;
    std::uint64_t player_done_ = 0, player_failed_ = 0, vehicle_done_ = 0, vehicle_failed_ = 0, stat_token_ = 0;
    Notifications& notices() { return scripts_ ? scripts_->notifications() : local_notifications_; }
    void poll_notifications();
    void draw_notifications(ImVec2 origin, float width, float height);
    std::size_t drawn_notice_count_ = 0;
    std::chrono::steady_clock::time_point start_ = std::chrono::steady_clock::now();

    void draw_overview(ImU32 accent);
    void draw_player(const GameSnapshot& snapshot, ImU32 accent);
    void draw_vi_banking();
    void draw_vehicles(const GameSnapshot& snapshot, ImU32 accent);
    void draw_reference_catalogue(int catalogue_page=-1);
    void draw_ped_catalogue();
    const char* ped_request_status_="";
    char ped_query_[128]{};
    std::size_t ped_category_=0;
    int ped_selected_=-1;
    bool ped_dirty_=true;
    std::vector<std::size_t> ped_matches_;
    void draw_asset_catalogue(int catalogue_page=-1);
    int asset_page_=-1;
    char asset_query_[128]{};
    vi::asset_catalogue::Catalogue asset_catalogue_;
    std::size_t asset_category_=0;
    int asset_selected_=-1;
    int item_quantity_=1;
    bool item_request_refused_=false;
    std::vector<std::size_t> asset_matches_;
    bool asset_read_ok_=false;
    void draw_world(const GameSnapshot& snapshot, ImU32 accent);
    void draw_diagnostics();
    void draw_stats();
    void draw_scripts();
    void draw_settings();
    void draw_unavailable();

  public:
    Dashboard(Dx12&, Scripts*, std::filesystem::path assets, bool in_game = false, GamePort* game = nullptr);
    Dashboard(Dx12& g, Scripts& scripts, std::filesystem::path assets, bool in_game = false)
        : Dashboard(g, &scripts, std::move(assets), in_game) {}
    void draw();
    void enable_session_stop() noexcept { session_stop_.enable(); }
    bool session_stop_requested() const noexcept { return session_stop_.requested(); }
    DrawRect script_hud_bounds() const { return script_hud_bounds_; }
    const std::array<DrawRect,3>& visual_regions() const { return visual_regions_; }
    bool speedometer_drawn() const { return speedometer_drawn_; }
    bool menu_hint_drawn() const { return menu_hint_drawn_; }
    std::size_t drawn_notice_count() const { return drawn_notice_count_; }
    bool visible() const {
        return visible_;
    }
};
}

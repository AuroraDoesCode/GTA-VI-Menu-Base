#pragma once
#include "platform/dx12.hpp"
#include "scripting/runtime.hpp"
#include "core/preferences.hpp"
#include "ui/vi_hud_tools.hpp"
#include "games/gta_vi/features/vehicle/garage.hpp"
#include "games/gta_v_enhanced/features/common/editor_session.hpp"
#include "games/gta_v_enhanced/features/player/outfit_editor.hpp"
#include "games/gta_v_enhanced/features/vehicle/vehicle_editor.hpp"
#include <utility>
#include <vector>
#include <string_view>
namespace aurora {
class Dashboard {
    Dx12& graphics_;
    std::filesystem::path assets_;
    Scripts* scripts_;
    GamePort* game_;
    ImTextureID atlas_{};
    int page_ = 0;
    char navigation_search_[96]{};
    int quick_filter_=0, location_tab_=0, location_edit_=-1;
    char location_name_[97]{}, location_search_[97]{};
    std::array<float,3> location_draft_{};
    bool location_favourite_=false, location_only_favourites_=false, location_verified_=false;
    const char* location_status_="";
    std::string last_destination_;
    void navigate(const ui::Destination& dest);
    std::string_view current_destination(bool vi) const;
    void draw_favourites(bool vi);
    void draw_saved_locations();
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
    const char* enhanced_outfit_status_="", *enhanced_vehicle_status_="";
    void draw_enhanced_wardrobe(const GameSnapshot&);
    void draw_enhanced_customization(const GameSnapshot&);
    void draw_enhanced_activities();
    int enhanced_health_percent_ = 100, enhanced_dirt_percent_ = 0;
    std::uint32_t selected_weapon_hash_ = 0;
    char live_weapon_search_[64]{};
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
    int vehicle_lights_ = 0;
    const char* player_request_status_ = "";
    const char* vehicle_request_status_ = "";
    bool visible_ = true, purple_ = true, in_game_ = false;
    std::filesystem::path selected_;
    std::string asset_error_;
    Notifications local_notifications_;
    bool notices_enabled_ = true, notice_animations_ = true, native_ready_notified_ = false;
    bool counters_initialized_ = false;
    std::uint64_t player_done_ = 0, player_failed_ = 0, vehicle_done_ = 0, vehicle_failed_ = 0, stat_token_ = 0;
    Notifications& notices() { return scripts_ ? scripts_->notifications() : local_notifications_; }
    void poll_notifications();
    void draw_notifications(ImVec2 origin, float width, float height);
    std::size_t drawn_notice_count_ = 0;
    std::chrono::steady_clock::time_point start_ = std::chrono::steady_clock::now();

    void draw_overview(ImU32 accent);
    void draw_player(const GameSnapshot& snapshot, ImU32 accent);
    void draw_vehicles(const GameSnapshot& snapshot, ImU32 accent);
    void draw_reference_catalogue();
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

#pragma once
#include "dx12.hpp"
#include "scripts.hpp"
#include "preferences.hpp"
#include <utility>
#include <vector>
namespace aurora {
class Dashboard {
    Dx12& graphics_;
    std::filesystem::path assets_;
    Scripts* scripts_;
    GamePort* game_;
    ImTextureID atlas_{};
    int page_ = 0;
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
    DrawRect script_hud_bounds_{};
    void draw_script_hud();
    void draw_script_windows();
    void store_preferences();
    void draw_speedometer(ImVec2 screen);
    float health_percent_ = 100.f, dirt_ = 0.f, heading_ = 0.f;
    int weapon_set_ = 0;
    int wheel_preview_category_ = 0;
    int wheel_browser_category_ = -1;
    bool wheel_reference_enabled_ = true, wheel_balance_filtered_ = false;
    char wheel_search_[96]{};
    char wheel_preview_names_[6][512]{};
    int world_hour_ = 12, world_minute_ = 0, world_weather_ = 0;
    float world_rain_ = 0.f, world_speed_ = 1.f;
    int vehicle_door_ = 0;
    char vehicle_model_[32]{};
    std::vector<std::uint64_t> favourite_models_, recent_models_;
    std::uint64_t last_spawned_model_ = 0;
    ImGuiTextFilter vehicle_filter_;
    bool warp_spawn_ = false, ground_spawn_ = true;
    float vehicle_speed_ = 25.f, vehicle_power_ = 1.f, vehicle_top_ = 0.f;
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
    // Page rendering is separate from window layout and the native bridge.
    void draw_overview(ImU32 accent);
    void draw_player(const GameSnapshot& snapshot, ImU32 accent);
    void draw_vehicles(const GameSnapshot& snapshot, ImU32 accent);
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
    bool speedometer_drawn() const { return speedometer_drawn_; }
    std::size_t drawn_notice_count() const { return drawn_notice_count_; }
    bool visible() const {
        return visible_;
    }
};
} // namespace aurora

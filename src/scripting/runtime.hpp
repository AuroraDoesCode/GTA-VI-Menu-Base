#pragma once
#include "core/game_api.hpp"
#include "core/notifications.hpp"
#include "scripting/script_draw.hpp"
#include "plugins/plugin_port.hpp"
#include <chrono>
#include <filesystem>
#include <memory>
#include <string>
#include <vector>
struct lua_State;
namespace aurora {

class UiPort {
  public:
    virtual ~UiPort() = default;
    virtual void text(const char*) = 0;
    virtual bool button(const char*) = 0;
    virtual bool checkbox(const char*, bool value) = 0;
    virtual float slider(const char*, float value, float min, float max) = 0;
    virtual bool image(const char*, float w, float h) = 0;
    virtual void stable_ids(bool) {}
    virtual void heading(const char* value) { text(value); }
    virtual void separator() {}
    virtual void same_line() {}
    virtual void input_text(const char*, char*, std::size_t) {}
    virtual int input_int(const char*, int value, int, int) { return value; }
    virtual void progress(float, const char*) {}
    virtual void spacing() {}
    virtual void dummy(float, float) {}
    virtual void text_colored(const char* text_, DrawColor) { text(text_); }
    virtual void item_width(float) {}
    virtual bool selectable(const char*,bool) { return false; }
    virtual int combo(const char*,int value,const char* const*,int) { return value; }
    virtual void color_edit3(const char*,float*) {}
    virtual int slider_int(const char* label, int value, int lo, int hi) { return input_int(label,value,lo,hi); }
    virtual bool begin_child(const char*, float, float) { return false; }
    virtual void end_child() {}
    virtual bool begin_table(const char*, int) { return false; }
    virtual void end_table() {}
    virtual bool table_next_column() { return false; }
    virtual bool begin_window(const char*, const char*, float, float, bool&) { return false; }
    virtual void end_window() {}
};
class Scripts {
  public:
    struct Entry {
        std::filesystem::path file;
        bool running;
        std::string status;
        std::size_t tasks = 0, memory_bytes = 0;
    };
    explicit Scripts(std::filesystem::path directory, GamePort* game = nullptr, PluginPort* plugins = nullptr);
    ~Scripts();
    Scripts(const Scripts&) = delete;
    Scripts& operator=(const Scripts&) = delete;
    std::vector<Entry> entries() const;
    bool load(const std::filesystem::path& file);
    void unload(const std::filesystem::path& file);
    void unload_all();
    void tick();
    void draw(const std::filesystem::path& file, UiPort& ui);
    void draw_windows(UiPort& ui);
    void draw_hud(DrawPort& draw);
    const std::vector<std::string>& logs() const {
        return logs_;
    }
    Notifications& notifications() { return notifications_; }
    void clear_logs() {
        logs_.clear();
    }
    std::size_t running_count() const {
        return active_.size();
    }

  private:
    struct Instance;
    std::filesystem::path directory_;
    GamePort* game_ = nullptr;
    PluginPort* plugins_ = nullptr;
    std::vector<std::unique_ptr<Instance>> active_;
    std::vector<std::string> logs_;
    Notifications notifications_;
    std::filesystem::path resolve(const std::filesystem::path&) const;
    void log(const std::string&);
};
}

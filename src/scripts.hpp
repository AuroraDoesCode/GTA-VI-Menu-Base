#pragma once
#include "game_api.hpp"
#include "notifications.hpp"
#include <chrono>
#include <filesystem>
#include <memory>
#include <string>
#include <vector>
struct lua_State;
namespace aurora {
// The runtime knows nothing about DirectX or the game. UI calls are supplied by the host.
class UiPort {
  public:
    virtual ~UiPort() = default;
    virtual void text(const char*) = 0;
    virtual bool button(const char*) = 0;
    virtual bool checkbox(const char*, bool value) = 0;
    virtual float slider(const char*, float value, float min, float max) = 0;
    virtual bool image(const char*, float w, float h) = 0;
};
class Scripts {
  public:
    struct Entry {
        std::filesystem::path file;
        bool running;
        std::string status;
    };
    explicit Scripts(std::filesystem::path directory, GamePort* game = nullptr);
    ~Scripts();
    Scripts(const Scripts&) = delete;
    Scripts& operator=(const Scripts&) = delete;
    std::vector<Entry> entries() const;
    bool load(const std::filesystem::path& file);
    void unload(const std::filesystem::path& file);
    void unload_all();
    void tick();
    void draw(const std::filesystem::path& file, UiPort& ui);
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
    std::vector<std::unique_ptr<Instance>> active_;
    std::vector<std::string> logs_;
    Notifications notifications_;
    std::filesystem::path resolve(const std::filesystem::path&) const;
    void log(const std::string&);
};
} // namespace aurora

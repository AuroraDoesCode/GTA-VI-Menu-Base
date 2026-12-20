#pragma once
#include "core/trainer.hpp"
#include <filesystem>
#include <memory>
#include <mutex>
#include <chrono>
#include <vector>
#include <string>

namespace iv {
enum class LuaAction { Scan, Start, Stop, Reload, StopAll };
struct LuaRequest {LuaAction action{};std::string name;};
struct LuaEntry {std::string name, status;bool running{};};
struct LuaView {std::vector<LuaEntry> entries;std::vector<std::string> messages;std::string directory,status="Lua has not been initialized.";};
// Separate control plane. UI uses only request and snapshot, never lua_State.
class LuaControl {
public:
    bool submit(LuaRequest);
    std::vector<LuaRequest> drain();
    LuaView view() const;
    void publish(const LuaView&);
private:
    mutable std::mutex mutex_;
    std::vector<LuaRequest> requests_;
    LuaView view_;
};
class LuaEngine {
public:
    LuaEngine(Bridge&,LuaControl&);
    ~LuaEngine();
    LuaEngine(const LuaEngine&)=delete;
    LuaEngine& operator=(const LuaEngine&)=delete;
    void initialize(std::filesystem::path scripts);
    void tick(const View&,Clock::time_point now=Clock::now());
    void shutdown(); // script thread only; no game natives
private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};
}

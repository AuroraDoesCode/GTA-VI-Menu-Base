#pragma once
#include <cstdint>
namespace aurora {
// Render-side API: requests and snapshots only. Never executes engine code here.
struct GameSnapshot {
    const char* status = "unavailable";
    std::uint64_t ticks = 0;
    bool calls_enabled = false;
    bool result_valid = false;
    std::uint32_t mission_hash = 0;
    std::uint64_t native_count = 0;
    std::uint64_t ambiguous_count = 0;
};
class GamePort {
public:
    virtual ~GamePort() = default;
    virtual GameSnapshot snapshot() const noexcept = 0;
    virtual bool request_mission_hash() noexcept = 0;
};
}

#include "core/game_bridge.hpp"
#include "games/gta_v_enhanced/entry.hpp"
namespace aurora {
GamePort& game_bridge() noexcept { return enhanced_game_bridge(); }
void initialise_game_bridge(const char* mode, void (*log)(const char*) noexcept) noexcept { initialise_enhanced_game_bridge(mode, log); }
void stop_game_bridge() noexcept { stop_enhanced_game_bridge(); }
}

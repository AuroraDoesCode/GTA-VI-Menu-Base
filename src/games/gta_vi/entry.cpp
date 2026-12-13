#include "core/game_bridge.hpp"
#include "games/gta_vi/entry.hpp"
namespace aurora {
GamePort& game_bridge() noexcept { return vi_game_bridge(); }
void initialise_game_bridge(const char* mode, void (*log)(const char*) noexcept) noexcept { initialise_vi_game_bridge(mode, log); }
void stop_game_bridge() noexcept { stop_vi_game_bridge(); }
}

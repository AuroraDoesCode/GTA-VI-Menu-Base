#pragma once
#include "game_api.hpp"
namespace aurora {
GamePort& game_bridge() noexcept;
// Called once from the independent window-probe worker, never DllMain or Present.
void stop_game_bridge() noexcept;
void initialise_game_bridge(const char* mode, void (*log)(const char*) noexcept) noexcept;
} // namespace aurora

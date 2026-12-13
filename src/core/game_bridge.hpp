#pragma once
#include "core/game_api.hpp"
namespace aurora {
GamePort& game_bridge() noexcept;

void stop_game_bridge() noexcept;
void initialise_game_bridge(const char* mode, void (*log)(const char*) noexcept) noexcept;
}

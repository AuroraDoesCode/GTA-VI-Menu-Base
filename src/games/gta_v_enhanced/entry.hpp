#pragma once
#include "core/game_api.hpp"
namespace aurora {
GamePort& enhanced_game_bridge() noexcept;
void initialise_enhanced_game_bridge(const char*, void (*)(const char*) noexcept) noexcept;
void stop_enhanced_game_bridge() noexcept;
}

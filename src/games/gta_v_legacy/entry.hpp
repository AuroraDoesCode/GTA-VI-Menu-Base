#pragma once
#include "core/game_api.hpp"
namespace aurora {
GamePort& legacy_game_bridge() noexcept;
void initialise_legacy_game_bridge(const char*, void (*)(const char*) noexcept) noexcept;
void stop_legacy_game_bridge() noexcept;
}

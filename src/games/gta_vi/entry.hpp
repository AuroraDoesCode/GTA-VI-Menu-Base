#pragma once
#include "core/game_api.hpp"
namespace aurora {
GamePort& vi_game_bridge() noexcept;
void initialise_vi_game_bridge(const char*, void (*)(const char*) noexcept) noexcept;
void stop_vi_game_bridge() noexcept;
}

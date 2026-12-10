#pragma once
#include "game_identity.hpp"
namespace aurora {
// One-way selection, before any UI or game initialisation. Never switches live.
bool select_game_backend(GameTarget target) noexcept;
}

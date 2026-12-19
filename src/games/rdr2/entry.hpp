#pragma once
#include "core/game_api.hpp"
namespace aurora {
namespace rdr2 { class Backend; enum class Session; namespace typed { struct Resolver; } }

rdr2::Backend& rdr2_backend() noexcept;
GamePort& rdr2_game_bridge() noexcept;
void initialise_rdr2_game_bridge(const char*, void (*log)(const char*) noexcept) noexcept;
void stop_rdr2_game_bridge() noexcept;

bool bind_rdr2_native_provider(const rdr2::typed::Resolver&, rdr2::Session (*probe)() noexcept) noexcept;
void tick_rdr2_native_provider() noexcept;

void set_rdr2_stop_hook(void (*hook)() noexcept) noexcept;
}

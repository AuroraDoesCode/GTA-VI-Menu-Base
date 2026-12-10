#pragma once
#include "backend.hpp"
#include "games/gta_v_enhanced/native_invoker.hpp"
// Source: https://github.com/YimMenu/YimMenuV2/blob/enhanced/src/game/gta/invoker/crossmap.txt
// Narrow allowlist: the only natives the NativePort (backend sampling and actions) may dispatch. The handler
// table is the full generated crossmap; these rows are policy plus an independent regression oracle, and are
// verified against that crossmap at compile time below.
namespace aurora::enhanced {
struct NativeMapping { uint64_t original, translated; };
inline constexpr NativeMapping native_mappings[] = {
    {hash::network_game, 0x76CD105BCAC6EB9FULL}, // NETWORK_IS_GAME_IN_PROGRESS
    {hash::network_session, 0x7B3F26F5D11BF3BEULL}, // NETWORK_IS_SESSION_ACTIVE
    {hash::network_in_session, 0xBF52D447C795492BULL}, // NETWORK_IS_IN_SESSION
    {hash::network_started, 0x2312C61FB9082621ULL}, // NETWORK_IS_SESSION_STARTED
    {hash::switching, 0x3555462DB47B7AB1ULL}, // IS_PLAYER_SWITCH_IN_PROGRESS
    {hash::player_id, 0x259BE71D8A81D4FAULL}, // PLAYER_ID
    {hash::playing, 0x75EAB09F5E974116ULL}, // IS_PLAYER_PLAYING
    {hash::ped_id, 0x4A8C381C258A124DULL}, // PLAYER_PED_ID
    {hash::exists, 0xFC8BFE4B41177C22ULL}, // DOES_ENTITY_EXIST
    {hash::is_player, 0x501EBB0523078750ULL}, // IS_PED_A_PLAYER
    {hash::dead, 0x1C2F771CDC87A3A5ULL}, // IS_ENTITY_DEAD
    {hash::health, 0x8D91ADE44AC79BC9ULL}, // GET_ENTITY_HEALTH
    {hash::max_health, 0xF8A78594664D23A6ULL}, // GET_ENTITY_MAX_HEALTH
    {hash::coords, 0xD1A6A821F5AC81DBULL}, // GET_ENTITY_COORDS
    {hash::heading, 0xCFC0C995455A6204ULL}, // GET_ENTITY_HEADING
    {hash::model, 0x4B423FAA24E8ABF0ULL}, // GET_ENTITY_MODEL
    {hash::visible, 0xE5E2AE8B19267B8AULL}, // IS_ENTITY_VISIBLE
    {hash::wanted, 0xE7B45027762DEFE7ULL}, // GET_PLAYER_WANTED_LEVEL
    {hash::invincible, 0xCF59B5FEF38A9930ULL}, // GET_PLAYER_INVINCIBLE
    {hash::frame, 0x8034325BF6D6E41FULL}, // GET_FRAME_COUNT
    {hash::timer, 0x1DD05E817C89C737ULL}, // GET_GAME_TIMER
    {hash::hour, 0x5295501D0862870DULL}, // GET_CLOCK_HOURS
    {hash::minute, 0x18E502A71E28968CULL}, // GET_CLOCK_MINUTES
    {hash::in_vehicle, 0x7F420695E3F776FBULL}, // IS_PED_IN_ANY_VEHICLE
    {hash::vehicle, 0x6EF03BE64E058E2FULL}, // GET_VEHICLE_PED_IS_IN
    {hash::is_vehicle, 0x55B80B6E7AB61270ULL}, // IS_ENTITY_A_VEHICLE
    {hash::driver, 0xFD5C5BBD1FE92BB7ULL}, // GET_PED_IN_VEHICLE_SEAT
    {hash::speed, 0xDF93B3CFAC96698FULL}, // GET_ENTITY_SPEED
    {hash::engine, 0x4C7724D572378B05ULL}, // GET_VEHICLE_ENGINE_HEALTH
    {hash::body, 0x3B5692CB240DBC2FULL}, // GET_VEHICLE_BODY_HEALTH
    {hash::dirt, 0xF04E476AE02C4646ULL}, // GET_VEHICLE_DIRT_LEVEL
    {hash::set_health, 0xD25E9BDC14A0B649ULL}, // SET_ENTITY_HEALTH
    {hash::set_visible, 0x4285E11B28063EE0ULL}, // SET_ENTITY_VISIBLE
    {hash::set_invincible, 0x2B52F77101390E6FULL}, // SET_PLAYER_INVINCIBLE
    {hash::clear_wanted, 0x3C482AC51A8E85DCULL}, // CLEAR_PLAYER_WANTED_LEVEL
    {hash::set_heading, 0x5C96CEA06531AB03ULL}, // SET_ENTITY_HEADING
    {hash::fix, 0xF698038C13845696ULL}, // SET_VEHICLE_FIXED
    {hash::set_dirt, 0x9452FE4900245259ULL}, // SET_VEHICLE_DIRT_LEVEL
    {hash::set_clock, 0xCBE10A13619B9FAAULL}, // SET_CLOCK_TIME
};
// Index of an allowlisted native in the generated crossmap, or nothing for any other hash.
constexpr std::optional<std::size_t> allowed_native(uint64_t original) noexcept {
    for (const auto& m : native_mappings)
        if (m.original == original) {
            const auto index = native_index(original);
            if (index)
                return static_cast<std::size_t>(*index);
        }
    return {};
}
constexpr bool allowlist_matches_crossmap() noexcept {
    for (const auto& m : native_mappings) {
        const auto index = allowed_native(m.original);
        if (!index || crossmap[*index] != m.translated)
            return false;
    }
    return true;
}
static_assert(allowlist_matches_crossmap(), "allowlist disagrees with the generated crossmap");
}

#pragma once
#include "backend.hpp"
#include "games/gta_v_enhanced/native_invoker.hpp"

// Reference set: the natives the bundled backend itself calls (original hash -> translated hash).
// Informational only. It neither restricts which natives NativePort may dispatch nor gates provider readiness:
// any native present in the generated crossmap can be dispatched once its handler has been classified usable.
namespace aurora::enhanced {
struct NativeMapping { uint64_t original, translated; };
inline constexpr NativeMapping native_mappings[] = {
    {hash::network_game, 0x76CD105BCAC6EB9FULL},
    {hash::network_session, 0x7B3F26F5D11BF3BEULL},
    {hash::network_in_session, 0xBF52D447C795492BULL},
    {hash::network_started, 0x2312C61FB9082621ULL},
    {hash::switching, 0x3555462DB47B7AB1ULL},
    {hash::player_id, 0x259BE71D8A81D4FAULL},
    {hash::playing, 0x75EAB09F5E974116ULL},
    {hash::ped_id, 0x4A8C381C258A124DULL},
    {hash::exists, 0xFC8BFE4B41177C22ULL},
    {hash::is_player, 0x501EBB0523078750ULL},
    {hash::dead, 0x1C2F771CDC87A3A5ULL},
    {hash::health, 0x8D91ADE44AC79BC9ULL},
    {hash::max_health, 0xF8A78594664D23A6ULL},
    {hash::coords, 0xD1A6A821F5AC81DBULL},
    {hash::heading, 0xCFC0C995455A6204ULL},
    {hash::model, 0x4B423FAA24E8ABF0ULL},
    {hash::visible, 0xE5E2AE8B19267B8AULL},
    {hash::wanted, 0xE7B45027762DEFE7ULL},
    {hash::invincible, 0xCF59B5FEF38A9930ULL},
    {hash::frame, 0x8034325BF6D6E41FULL},
    {hash::timer, 0x1DD05E817C89C737ULL},
    {hash::hour, 0x5295501D0862870DULL},
    {hash::minute, 0x18E502A71E28968CULL},
    {hash::in_vehicle, 0x7F420695E3F776FBULL},
    {hash::vehicle, 0x6EF03BE64E058E2FULL},
    {hash::is_vehicle, 0x55B80B6E7AB61270ULL},
    {hash::driver, 0xFD5C5BBD1FE92BB7ULL},
    {hash::speed, 0xDF93B3CFAC96698FULL},
    {hash::engine, 0x4C7724D572378B05ULL},
    {hash::body, 0x3B5692CB240DBC2FULL},
    {hash::dirt, 0xF04E476AE02C4646ULL},
    {hash::set_health, 0xD25E9BDC14A0B649ULL},
    {hash::set_visible, 0x4285E11B28063EE0ULL},
    {hash::set_invincible, 0x2B52F77101390E6FULL},
    {hash::clear_wanted, 0x3C482AC51A8E85DCULL},
    {hash::set_heading, 0x5C96CEA06531AB03ULL},
    {hash::fix, 0xF698038C13845696ULL},
    {hash::set_dirt, 0x9452FE4900245259ULL},
    {hash::set_clock, 0xCBE10A13619B9FAAULL},
};

// How many reference natives currently resolve to a usable handler. Diagnostic only; never gates anything.
inline std::size_t reference_usable() noexcept {
    std::size_t count = 0;
    for (const auto& m : native_mappings) {
        const auto index = native_index(m.original);
        if (index && NativeTable::usable(*index))
            ++count;
    }
    return count;
}
}

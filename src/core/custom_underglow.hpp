#pragma once
#include <array>
#include <cstdint>
namespace aurora::custom_underglow {
enum class Effect : unsigned { Static, Rainbow, Pulse, Breathing };
enum class Density : unsigned { Sparse, Smooth, Dense };
inline constexpr unsigned max_lights=40;
inline constexpr unsigned side_count(Density d) noexcept {return d==Density::Sparse?3u:d==Density::Smooth?9u:13u;}
inline constexpr unsigned end_count(Density d) noexcept {return d==Density::Sparse?1u:d==Density::Smooth?5u:7u;}
inline constexpr unsigned light_count(Density d,unsigned mask) noexcept {return side_count(d)*((mask&1u?1u:0u)+(mask&2u?1u:0u))+end_count(d)*((mask&4u?1u:0u)+(mask&8u?1u:0u));}
struct Settings {
    std::array<std::uint8_t,3> rgb{165,51,230};
    unsigned mask=15;
    float intensity=350.f, radius=12.f, height=.45f, width_scale=.9f, length_scale=1.f, speed=1.f;
    Effect effect=Effect::Static;
    Density density=Density::Smooth;
};
struct Cadence {
    std::uint64_t submitted=0, skipped=0, duplicates=0, paused=0, wrong_thread=0, max_gap_ms=0;
    std::uint64_t last_submit_ms=0;
    std::uint32_t last_frame=0;
    bool have_frame=false;
    void submitted_frame(int frame,std::uint64_t now) noexcept {
        const auto current=static_cast<std::uint32_t>(frame);
        if(have_frame){
            const auto delta=current-last_frame;
            if(delta>1&&delta<100000)skipped+=delta-1;
            if(now>=last_submit_ms&&now-last_submit_ms>max_gap_ms)max_gap_ms=now-last_submit_ms;
        }
        have_frame=true;last_frame=current;last_submit_ms=now;++submitted;
    }
};
struct Status {
    bool available=false, active=false, measured_dimensions=false;
    unsigned lights=0;
    unsigned requested_lights=0;
    const char* message="Custom underglow unavailable";
    Cadence cadence{};
};
}

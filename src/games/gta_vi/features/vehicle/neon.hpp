#pragma once
#include <array>
#include <cstdint>
#include <optional>
namespace aurora::vi_neon {
using Channels = std::array<bool,4>;
using Rgb = std::array<std::uint8_t,3>;
constexpr Channels channels(unsigned mask) noexcept { return {bool(mask&1),bool(mask&2),bool(mask&4),bool(mask&8)}; }
constexpr std::uint8_t mask(const Channels& c) noexcept {
    return std::uint8_t(unsigned(c[0]) | (unsigned(c[1])<<1) | (unsigned(c[2])<<2) | (unsigned(c[3])<<3));
}
constexpr std::uint64_t pack(unsigned m, Rgb rgb) noexcept {
    return (std::uint64_t(m)<<24)|(std::uint64_t(rgb[0])<<16)|(std::uint64_t(rgb[1])<<8)|rgb[2];
}
constexpr bool valid(std::uint64_t packed) noexcept {return packed<=0x0fffffffULL;}
constexpr Rgb colour(std::uint64_t packed) noexcept {return {std::uint8_t(packed>>16),std::uint8_t(packed>>8),std::uint8_t(packed)};}
constexpr std::optional<std::uint8_t> read_mask(const std::array<std::uint8_t,4>& b) noexcept {
    for(auto v:b) if(v>1) return std::nullopt;
    return mask({b[0]!=0,b[1]!=0,b[2]!=0,b[3]!=0});
}

struct alignas(16) LightingBuffer { std::array<std::uint8_t,48> bytes{}; };
constexpr void edit_channels(LightingBuffer& b, Channels c, bool illuminate = false) noexcept {


    if (illuminate && mask(c) && b.bytes[0] == 0) b.bytes[0] = 1;
    for(unsigned i=0;i<4;++i)b.bytes[8+i]=std::uint8_t(c[i]);
}
struct Result { bool flags=false, channels=false, colour=false, lighting=false; std::optional<std::uint8_t> actual; std::optional<bool> unsuppressed; };

template<class Flags,class SetChannels,class SetColour,class Lights,class Unsuppress,class Read>
Result apply(std::uint64_t packed,bool illuminate,Flags flags,SetChannels set,SetColour rgb,Lights lights,Unsuppress unsuppress,Read read) {
    Result r{};
    if(!valid(packed))return r;
    const auto m=std::uint8_t(packed>>24);const auto c=channels(m);
    r.flags=flags(c);
    if(r.flags)r.channels=set(c);
    if(r.channels && m)r.colour=rgb(colour(packed));
    if(r.channels && m && r.colour && illuminate)r.lighting=lights();


    if(m && r.flags && r.channels && r.colour && (!illuminate || r.lighting))
        r.unsuppressed=unsuppress();
    r.actual=read();
    return r;
}
constexpr bool complete(const Result& r,unsigned m,bool illuminate) noexcept {
    return r.flags&&r.channels&&(!m||r.colour)&&(!m||!illuminate||r.lighting);
}
constexpr bool confirmed(const Result& r,unsigned m) noexcept {return r.actual&&*r.actual==m;}
}

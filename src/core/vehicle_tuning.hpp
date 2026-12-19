#pragma once
#include <array>
#include <algorithm>
#include <cstdint>
#include <cstddef>
namespace aurora::vehicle_tuning {
struct Target {
    std::uint64_t ped_low=0,ped_high=0,low=0,high=0,model=0;
    constexpr bool valid() const noexcept {return (ped_low||ped_high)&&(low||high)&&model;}
    constexpr bool operator==(const Target&) const = default;
};
template<std::size_t N> struct HashList {
    std::array<std::uint32_t,N> values{};
    std::size_t count=0;
    bool known=false;
    bool contains(std::uint32_t value) const noexcept {
        return known&&value&&count<=N&&std::find(values.begin(),values.begin()+count,value)!=values.begin()+count;
    }
};
using Slots=HashList<256>;
using Parts=HashList<2048>;
struct View {
    Target target{};
    Slots slots{};
    Parts parts{};
    std::uint32_t slot=0,item=0,original=0;
    bool current_known=false,original_known=false,busy=false;
    unsigned batch_completed=0,batch_total=0,batch_failed=0,paint_checked=0,paint_total=0;
    const char* message="Read the vehicle's modification slots";
};
constexpr std::uint64_t selection(std::uint32_t slot,std::uint32_t item) noexcept {
    return (std::uint64_t(slot)<<32)|item;
}
constexpr std::uint32_t slot_of(std::uint64_t value) noexcept {return std::uint32_t(value>>32);}
constexpr std::uint32_t item_of(std::uint64_t value) noexcept {return std::uint32_t(value);}
}

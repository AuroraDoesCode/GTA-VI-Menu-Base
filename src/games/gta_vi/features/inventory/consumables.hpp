#pragma once
#include <array>
#include <algorithm>
#include <cstdint>
#include <charconv>
#include <string_view>
namespace aurora::vi::inventory {

inline constexpr std::array<std::uint32_t,95> consumables{{
    0x11B52F05u,
    0xBFD0C5C4u,
    0x083E46A4u,
    0xD2801C3Fu,
    0x38586BE1u,
    0x5D2BDB2Eu,
    0xA6D437AFu,
    0x06210773u,
    0x40E3C482u,
    0xB01C5EE2u,
    0xFFB8AD1Bu,
    0x3C9C3511u,
    0x86C4F67Du,
    0xDBECA8C0u,
    0xA1DE5A95u,
    0x2C9435B6u,
    0xD8FFFDE9u,
    0x8C89F165u,
    0xF7680B7Au,
    0xEF98FD0Eu,
    0xA73AAF14u,
    0x590FF684u,
    0xF196D11Cu,
    0x016F1802u,
    0x084E4017u,
    0xC62E4529u,
    0xFC90AFCDu,
    0x6DBAEA0Eu,
    0x835296DDu,
    0x71368DCFu,
    0x97F6C5F7u,
    0xC2AF49A0u,
    0xAEBD5B84u,
    0x2BEDA44Au,
    0xB8399391u,
    0x9ACF60DCu,
    0x9323DAC4u,
    0x342C6FB4u,
    0x5CFD3336u,
    0xF3B3957Bu,
    0x306775F6u,
    0x36E74621u,
    0xAAFF362Cu,
    0x98C9086Du,
    0x1BFBEE46u,
    0x469217FCu,
    0xE4679774u,
    0x368F81F6u,
    0xB34B51F9u,
    0xFB46C2FDu,
    0x2D06662Eu,
    0x24E8FFC5u,
    0xB6332257u,
    0x08C43C79u,
    0x422829A1u,
    0x980A7E5Eu,
    0xBDB678BCu,
    0xEB2F2D22u,
    0xF6F998E4u,
    0xD36B5C2Bu,
    0x74D97430u,
    0x8657F47Fu,
    0xAA685F49u,
    0x140FB29Au,
    0x24B65DFAu,
    0x559C7B9Fu,
    0x69BC5388u,
    0x258B0101u,
    0xA1874BB6u,
    0x3324B79Cu,
    0xC16EC68Au,
    0xF1141769u,
    0x3F9C09B6u,
    0x557E7E91u,
    0xE7DB948Fu,
    0x9A004546u,
    0x12D0B68Bu,
    0x2F757AA2u,
    0x507F402Du,
    0xA3E67035u,
    0xDD0AC33Au,
    0x1B91FBFBu,
    0xA8B4C17Au,
    0xAEF4A2D2u,
    0x1B00D542u,
    0x2A91A3B2u,
    0x0C6E5DB4u,
    0x367DE062u,
    0x5377EBC6u,
    0x644970A6u,
    0xA97B9828u,
    0x6CE9804Cu,
    0xF6267653u,
    0x2E232A99u,
    0xBD76596Eu,
}};
inline constexpr unsigned max_quantity=10;
inline constexpr bool allowed(std::uint32_t hash,unsigned quantity) noexcept {
    return quantity>=1 && quantity<=max_quantity && std::find(consumables.begin(),consumables.end(),hash)!=consumables.end();
}
inline std::uint32_t parse_hash(std::string_view row) noexcept {
    auto pos=row.rfind(" | 0x");
    if(pos==std::string_view::npos)return 0;
    row.remove_prefix(pos+5);
    if(row.size()!=8)return 0;
    std::uint32_t h=0;
    auto r=std::from_chars(row.data(),row.data()+row.size(),h,16);
    return r.ec==std::errc{} && r.ptr==row.data()+row.size()?h:0;
}

}

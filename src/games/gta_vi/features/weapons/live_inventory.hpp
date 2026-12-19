#pragma once

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <span>
#include <vector>
#include <unordered_set>

namespace aurora::vi::weapons::live_inventory {


inline constexpr std::uint32_t supported_build_timestamp = 1794606036;
inline constexpr std::uintptr_t inventory_of_rva = 0x050AB0D0;
inline constexpr std::uintptr_t weapon_info_rva = 0x00081790;
inline constexpr std::uintptr_t can_add_rva = 0x02EC72C0;
inline constexpr std::uintptr_t add_rva = 0x02EE4C60;
inline constexpr std::uintptr_t registry_rva = 0x0ABB75A0;
inline constexpr std::size_t entity_id_offset = 0x9C;
inline constexpr std::size_t inventory_part_offset = 0x190;
inline constexpr std::size_t registry_records_offset = 0x58;
inline constexpr std::size_t registry_count_offset = 0x60;
inline constexpr std::size_t registry_record_first_offset = 8;
inline constexpr std::size_t registry_record_size = 104;
inline constexpr std::size_t registry_record_hash_offset = 0x08;
inline constexpr std::size_t registry_record_type_offset = 0x10;
inline constexpr std::uint32_t weapon_item_type = 0xE68A4A98;
inline constexpr std::array<std::uint32_t, 3> hidden_weapon_hashes{
    0x86C4F67D, 0x06210773, 0x38586BE1};
inline constexpr std::size_t max_catalogue_items = 2048;
inline constexpr std::size_t max_registry_records = 65535;
inline constexpr std::size_t max_queue_items = max_catalogue_items;
inline constexpr std::size_t per_tick_grant_limit = 4;
inline constexpr std::size_t request_size = 0x88;
inline constexpr std::size_t callbacks_size = 0x70;
inline constexpr std::size_t request_weapon_offset = 0x64;
inline constexpr std::size_t request_source_offset = 0x70;
inline constexpr std::size_t request_ammo_offset = 0x74;
inline constexpr std::size_t request_slot_offset = 0x78;
inline constexpr std::uint32_t source_pickup = 0xBC93F7C8;
inline constexpr std::uint32_t any_slot = 0xA1212100;
inline constexpr std::uint32_t default_ammo = 9999;
inline constexpr std::uint64_t give_count_one = 1ull | (0xFFFFFFFFull << 32);
inline constexpr std::uint64_t give_reason_default = 0xE4DF46D5ull << 32;
inline constexpr std::uint64_t give_store_in_inventory = 2ull;
inline constexpr std::uint64_t give_replace_without_drop = 1ull | (2ull << 32);
inline constexpr std::uint64_t give_task_type = 0xB160382E3F59FF92ull;
inline constexpr std::uint64_t give_native_hash = 0xF6B90B9A3B4F8493ull;
inline constexpr std::uintptr_t give_native_rva = 0x04A87F20;
inline constexpr std::uintptr_t pin_task_rva = 0x0381A110;
inline constexpr std::uintptr_t unpin_task_rva = 0x0205D410;


inline constexpr std::array<std::uint64_t, 10> make_give_item_args(
    std::uint64_t ped_low, std::uint64_t ped_high, std::uint32_t item_hash,
    std::uint64_t landing, std::uint32_t task_token) noexcept {
    return {ped_low, ped_high, 0, 0, item_hash, give_count_one,
            give_reason_default, landing, 0, task_token};
}




inline constexpr std::uint64_t counted_quantity_cell(unsigned quantity) noexcept {
    return 1ull | (std::uint64_t(quantity)<<32);
}

struct Prologue {
    std::uintptr_t rva;
    std::array<std::uint8_t, 16> bytes;
    std::size_t size;
};
inline constexpr std::array<Prologue, 4> function_prologues{{
    {inventory_of_rva,
     {0x48, 0x83, 0xEC, 0x28, 0xE8, 0x17, 0x00, 0x00, 0x00, 0x48, 0x85, 0xC0}, 12},
    {weapon_info_rva,
     {0x41, 0x57, 0x41, 0x56, 0x41, 0x54, 0x56, 0x57, 0x53, 0x48, 0x83, 0xEC, 0x28}, 13},
    {can_add_rva,
     {0x41, 0x57, 0x41, 0x56, 0x56, 0x57, 0x55, 0x53, 0x48, 0x83, 0xEC, 0x48}, 12},
    {add_rva,
     {0x41, 0x57, 0x41, 0x56, 0x41, 0x55, 0x41, 0x54, 0x56, 0x57, 0x55, 0x53, 0x48, 0x81, 0xEC, 0xD8}, 16},
}};

template <std::size_t N> struct NativeBlock {
    std::array<std::uint8_t, N> bytes{};
};
using GrantRequest = NativeBlock<request_size>;
using GrantCallbacks = NativeBlock<callbacks_size>;
static_assert(sizeof(GrantRequest) == request_size);
static_assert(sizeof(GrantCallbacks) == callbacks_size);

inline void write_u32(std::array<std::uint8_t, request_size>& dst,
                      std::size_t offset, std::uint32_t value) noexcept {
    if (offset + sizeof(value) <= dst.size())
        std::memcpy(dst.data() + offset, &value, sizeof(value));
}
inline GrantRequest make_grant_request(std::uint32_t weapon_hash,
                                       std::uint32_t ammo = default_ammo) noexcept {
    GrantRequest request{};
    write_u32(request.bytes, request_weapon_offset, weapon_hash);
    write_u32(request.bytes, request_source_offset, source_pickup);
    write_u32(request.bytes, request_ammo_offset, ammo);
    write_u32(request.bytes, request_slot_offset, any_slot);
    return request;
}


inline std::vector<std::uint32_t> parse_weapon_records(std::span<const std::uint8_t> bytes,
                                                       std::size_t count) {
    std::vector<std::uint32_t> result;
    if (count == 0 || count > max_registry_records)
        return result;
    constexpr std::size_t minimum = registry_record_first_offset;
    if (count > (static_cast<std::size_t>(-1) - minimum) / registry_record_size ||
        bytes.size() < minimum + count * registry_record_size)
        return result;
    const auto capacity = std::min(count, max_catalogue_items);
    result.reserve(capacity);
    std::unordered_set<std::uint32_t> seen;
    seen.reserve(capacity);
    for (std::size_t i = 0; i < count && result.size() < max_catalogue_items; ++i) {
        const auto at = minimum + i * registry_record_size;
        std::uint32_t hash = 0, type = 0;
        std::memcpy(&hash, bytes.data() + at + registry_record_hash_offset, sizeof(hash));
        std::memcpy(&type, bytes.data() + at + registry_record_type_offset, sizeof(type));
        if (type != weapon_item_type || hash == 0 ||
            std::find(hidden_weapon_hashes.begin(), hidden_weapon_hashes.end(), hash) != hidden_weapon_hashes.end() ||
            !seen.insert(hash).second)
            continue;
        result.push_back(hash);
    }
    return result;
}

}

#include "games/gta_vi/features/weapons/live_inventory.hpp"
#include <array>
#include <cstdlib>
#include <cstring>
#include <iostream>
using namespace aurora::vi::weapons::live_inventory;
void check(bool value) { if (!value) std::abort(); }
static void put(std::vector<std::uint8_t>& bytes, std::size_t at, std::uint32_t value) {
    std::memcpy(bytes.data() + at, &value, sizeof(value));
}
int main() {
    check(weapon_item_type == 0xE68A4A98);
    check(request_size == 0x88 && callbacks_size == 0x70);
    check(sizeof(GrantRequest) == 0x88 && sizeof(GrantCallbacks) == 0x70);
    const std::array<std::pair<std::uint32_t, std::uint32_t>, 6> rows{{
        {0x11111111, weapon_item_type},
        {0x22222222, 0x12345678},
        {hidden_weapon_hashes[0], weapon_item_type},
        {0x33333333, weapon_item_type},
        {0x11111111, weapon_item_type},
        {0x44444444, weapon_item_type},
    }};
    std::vector<std::uint8_t> records(registry_record_first_offset + rows.size() * registry_record_size);
    for (std::size_t i = 0; i < rows.size(); ++i) {
        const auto at = registry_record_first_offset + i * registry_record_size;
        put(records, at + registry_record_hash_offset, rows[i].first);
        put(records, at + registry_record_type_offset, rows[i].second);
    }
    const auto hashes = parse_weapon_records(records, rows.size());
    check(hashes.size() == 3);
    check(hashes[0] == 0x11111111 && hashes[1] == 0x33333333 && hashes[2] == 0x44444444);
    check(parse_weapon_records(records, 0).empty());
    check(parse_weapon_records(std::span<const std::uint8_t>(records.data(), 10), rows.size()).empty());
    check(parse_weapon_records(records, max_registry_records + 1).empty());

    std::vector<std::uint8_t> many_records(registry_record_first_offset +
        (max_catalogue_items + 2) * registry_record_size);
    for (std::size_t i = 0; i < max_catalogue_items + 2; ++i) {
        const auto at = registry_record_first_offset + i * registry_record_size;
        put(many_records, at + registry_record_hash_offset, static_cast<std::uint32_t>(0x50000000u + i));
        put(many_records, at + registry_record_type_offset, weapon_item_type);
    }
    const auto capped = parse_weapon_records(many_records, max_catalogue_items + 2);
    check(capped.size() == max_catalogue_items);
    check(capped.front() == 0x50000000u);
    check(capped.back() == 0x50000000u + max_catalogue_items - 1);

    const auto request = make_grant_request(0xAABBCCDD);
    auto read_word = [&](std::size_t at) {
        std::uint32_t value = 0;
        std::memcpy(&value, request.bytes.data() + at, sizeof(value));
        return value;
    };
    check(read_word(request_weapon_offset) == 0xAABBCCDD);
    check(read_word(request_source_offset) == source_pickup);
    check(read_word(request_ammo_offset) == default_ammo);
    check(read_word(request_slot_offset) == any_slot);
    check(request.bytes[0] == 0 && request.bytes[request_size - 1] == 0);

    const auto selected = make_give_item_args(0x1122334455667788ull, 0x8877665544332211ull,
                                               0xAABBCCDD, give_replace_without_drop, 0x1234);
    check(selected[0] == 0x1122334455667788ull && selected[1] == 0x8877665544332211ull);
    check(selected[2] == 0 && selected[3] == 0 && selected[4] == 0xAABBCCDD);
    check(selected[5] == give_count_one && selected[6] == give_reason_default);
    check(selected[7] == give_replace_without_drop && selected[8] == 0 && selected[9] == 0x1234);
    const auto store = make_give_item_args(1, 2, 3, give_store_in_inventory, 4);
    check(store[7] == 2 && store[9] == 4);
    std::cout << "GTA VI live weapon registry and async give argument layout passed\n";
}

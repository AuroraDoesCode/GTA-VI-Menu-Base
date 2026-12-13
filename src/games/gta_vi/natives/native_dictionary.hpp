#pragma once
#include "core/game_identity.hpp"
#include <span>
#include <string_view>

namespace aurora::native_dictionary {
struct NativeEntry {
    const char* name_space;
    const char* name;
    const char* hash;
    const char* return_type;
    const char* parameters;
    const char* wrapper_of;
};
std::span<const NativeEntry> entries(GameTarget target) noexcept;
const char* source(GameTarget target) noexcept;
bool equal(std::string_view a, std::string_view b) noexcept;
bool name_matches(const NativeEntry& entry, std::string_view query) noexcept;
bool hash_matches(const NativeEntry& entry, std::string_view query) noexcept;
bool search_matches(const NativeEntry& entry, std::string_view query) noexcept;
}

#pragma once
#include "read_only.hpp"
#include <cstdint>
namespace aurora::native {


inline constexpr bool candidate_image(std::uint32_t timestamp, std::uint32_t size, bool x64) noexcept {
    return x64 && timestamp == expected_build && size >= (64u << 20);
}
struct ModuleSelection {
    std::uintptr_t base{};
    bool ambiguous{};
    constexpr void consider(std::uintptr_t address, std::uint32_t timestamp, std::uint32_t size,
                            bool x64) noexcept {
        if (!address || !candidate_image(timestamp, size, x64))
            return;
        if (!base)
            base = address;
        else if (base != address)
            ambiguous = true;
    }
    constexpr std::uintptr_t selected() const noexcept {
        return ambiguous ? 0 : base;
    }
};
}

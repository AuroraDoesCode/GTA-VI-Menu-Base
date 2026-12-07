#pragma once
#include "context.hpp"
#include <span>
#include <optional>
#include <unordered_map>
#include <unordered_set>
#include <vector>
#include <algorithm>
namespace aurora::native {
struct FunctionRange {
    std::uint32_t begin{}, end{};
};
struct Discovery {
    std::unordered_map<Hash, std::uint32_t> unique;
    std::unordered_set<Hash> ambiguous;
    std::size_t examined{};
    std::optional<std::uint32_t> find(Hash h) const noexcept {
        auto it = unique.find(h);
        if (it == unique.end())
            return {};
        return it->second;
    }
};
// Detect the reference handler's negative-argc identification branch. This is
// a heuristic on x64 bytes, not an instruction decoder or proof of a callable ABI.
inline std::optional<Hash> candidate(std::span<const std::uint8_t> text, std::size_t begin,
                                     std::size_t end) noexcept {
    if (begin >= end || end > text.size() || end - begin < 16)
        return {};
    const auto limit = begin + std::min<std::size_t>(end - begin, 80);
    for (auto o = begin; o + 4 <= limit; ++o) {
        if (text[o] != 0x83 || text[o + 1] != 0x79 || text[o + 2] != 0x10 || text[o + 3] != 0)
            continue;
        for (auto k = o + 4; k < o + 16 && k < limit; ++k) {
            std::int64_t rel = 0;
            std::size_t after = 0;
            if (text[k] == 0x78 && k + 2 <= end) {
                rel = static_cast<std::int8_t>(text[k + 1]);
                after = k + 2;
            } else if (k + 6 <= end && text[k] == 0x0f && text[k + 1] == 0x88) {
                std::int32_t d{};
                std::memcpy(&d, text.data() + k + 2, 4);
                rel = d;
                after = k + 6;
            } else
                continue;
            const auto target = static_cast<std::int64_t>(after) + rel;
            if (target < 0 || static_cast<std::uint64_t>(target) >= text.size())
                return {};
            // Cold blocks may be outside the original unwind range, but must be inside .text.
            const auto t = static_cast<std::size_t>(target);
            for (std::size_t j = 0; j < 14 && t + j + 10 <= text.size(); ++j) {
                auto p = t + j;
                if ((text[p] == 0x48 || text[p] == 0x49) && text[p + 1] >= 0xb8 && text[p + 1] <= 0xbf) {
                    Hash h{};
                    std::memcpy(&h, text.data() + p + 2, 8);
                    if (h)
                        return h;
                    return {};
                }
            }
            return {};
        }
        return {};
    }
    return {};
}
inline Discovery discover(std::span<const std::uint8_t> text, std::uint32_t text_rva,
                          std::span<const FunctionRange> ranges) {
    Discovery out;
    out.unique.reserve(7000);
    for (auto r : ranges) {
        if (r.begin < text_rva || r.end <= r.begin || std::uint64_t(r.end) - text_rva > text.size())
            continue;
        ++out.examined;
        auto h = candidate(text, r.begin - text_rva, r.end - text_rva);
        if (!h || out.ambiguous.contains(*h))
            continue;
        auto [it, inserted] = out.unique.emplace(*h, r.begin);
        if (!inserted && it->second != r.begin) {
            out.unique.erase(it);
            out.ambiguous.insert(*h);
        }
    }
    return out;
}
} // namespace aurora::native

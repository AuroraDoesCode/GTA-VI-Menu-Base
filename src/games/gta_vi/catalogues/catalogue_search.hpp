#pragma once
#include "ui/quick_navigation.hpp"
#include <array>
#include <cstdint>
#include <string_view>
#include <initializer_list>

namespace aurora::vi::catalogue_search {

inline bool matches(std::string_view query, std::initializer_list<std::string_view> fields) noexcept {
    while (!query.empty()) {
        while (!query.empty() && ui::space(query.front())) query.remove_prefix(1);
        std::size_t n = 0;
        while (n < query.size() && !ui::space(query[n])) ++n;
        if (!n) break;
        const auto term = query.substr(0, n);
        bool found = false;
        for (auto field : fields) if (ui::contains(field, term)) { found = true; break; }
        if (!found) return false;
        query.remove_prefix(n);
    }
    return true;
}

inline std::array<char,19> hex_key(std::uint64_t key, bool wide = true) noexcept {
    std::array<char,19> text{};
    text[0]='0'; text[1]='x';
    const int digits = wide ? 16 : 8;
    for (int i=0;i<digits;++i) text[2+i]="0123456789ABCDEF"[(key >> (4*(digits-i-1))) & 15];
    return text;
}
}

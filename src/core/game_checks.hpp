#pragma once
#include <cstdint>
#include <array>
#include <initializer_list>
#include <optional>

namespace aurora::rdr2 {
enum class Session { Unknown, Story, Other };
}

namespace aurora {




class GameChecks final {
public:
    static constexpr std::uint64_t network_game = 0x10FAB35428CCC9D7ULL;
    static constexpr std::uint64_t network_session = 0xD83C2B94E7508980ULL;
    static constexpr std::uint64_t network_in_session = 0xCA97246103B63917ULL;
    static constexpr std::uint64_t network_started = 0x9DE624D2FC4B603FULL;

    static constexpr bool is_story(rdr2::Session session) noexcept {
        return session == rdr2::Session::Story;
    }

    template<class Index>
    static constexpr auto rdr2_session_natives() noexcept {
        return std::array{Index::NETWORK_IS_GAME_IN_PROGRESS,
                          Index::NETWORK_IS_SESSION_ACTIVE,
                          Index::NETWORK_IS_IN_SESSION};
    }

    template<class Index, class Query>
    static rdr2::Session rdr2_native_session(rdr2::Session host, Query&& query) noexcept {
        using S = rdr2::Session;
        const auto a = query.template operator()<Index::NETWORK_IS_GAME_IN_PROGRESS>();
        const auto b = query.template operator()<Index::NETWORK_IS_SESSION_ACTIVE>();
        const auto c = query.template operator()<Index::NETWORK_IS_IN_SESSION>();
        if (!a || !b || !c) return S::Unknown;
        return (a.value || b.value || c.value) ? S::Other : S::Story;
    }

    template<class MainThreadPresent>
    static rdr2::Session rdr2_host_session(std::optional<std::uint8_t> started,
                                          MainThreadPresent&& main_thread_present) noexcept {
        using S = rdr2::Session;
        if (!started || *started > 1) return S::Unknown;
        if (*started) return S::Other;
        return main_thread_present() ? S::Story : S::Unknown;
    }
};
}

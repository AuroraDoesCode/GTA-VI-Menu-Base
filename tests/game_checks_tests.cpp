#include "core/game_checks.hpp"
#include <cassert>
#include <array>
#include <optional>
#include <cstdint>

using aurora::GameChecks;
using aurora::rdr2::Session;

struct Port {
    int calls = 0;
    int fail_at = -1;
    int deny_at = -1;
    std::optional<std::array<std::uint64_t,3>> invoke(
        std::uint64_t, std::initializer_list<std::uint64_t> args, unsigned cells) noexcept {
        assert(args.size() == 0 && cells == 1);
        const int i = calls++;
        if (i == fail_at) return {};
        return std::array<std::uint64_t,3>{i == deny_at ? 1ULL : 0ULL,0,0};
    }
};

enum class Index { NETWORK_IS_GAME_IN_PROGRESS, NETWORK_IS_SESSION_ACTIVE, NETWORK_IS_IN_SESSION };
struct Response {
    bool ok;
    int value;
    explicit operator bool() const noexcept { return ok; }
};

int main() {
    Port p;
    assert( p.calls == 4);
    for (int i=0;i<4;++i) {
        Port failed; failed.fail_at=i;
        assert(failed.calls==i+1);
        Port denied; denied.deny_at=i;
        assert( denied.calls==i+1);
    }
    int queries=0;
    int deny=-1, fail=-1;
    auto query=[&]<Index I>() noexcept {
        ++queries;
        const auto i=static_cast<int>(I);
        return Response{i!=fail, i==deny};
    };
    assert(GameChecks::rdr2_native_session<Index>(Session::Unknown,query)==Session::Unknown && queries==0);
    assert(GameChecks::rdr2_native_session<Index>(Session::Other,query)==Session::Other && queries==0);
    assert(GameChecks::rdr2_native_session<Index>(Session::Story,query)==Session::Story && queries==3);
    for(int i=0;i<3;++i) {
        deny=i; fail=-1;
        assert(GameChecks::rdr2_native_session<Index>(Session::Story,query)==Session::Other);
        deny=-1; fail=i;
        assert(GameChecks::rdr2_native_session<Index>(Session::Story,query)==Session::Unknown);
    }
    int main_calls=0;
    auto main_present=[&]{++main_calls;return true;};
    assert(GameChecks::rdr2_host_session(std::nullopt,main_present)==Session::Unknown);
    assert(GameChecks::rdr2_host_session(7,main_present)==Session::Unknown);
    assert(GameChecks::rdr2_host_session(1,main_present)==Session::Other);
    assert(main_calls==0);
    assert(GameChecks::rdr2_host_session(0,main_present)==Session::Story && main_calls==1);
    assert(GameChecks::rdr2_host_session(0,[]{return false;})==Session::Unknown);
}

#include "games/rdr2/backend.hpp"
#include <cstdlib>
#include <iostream>
using namespace aurora;
using namespace aurora::rdr2;
namespace {
Clock::time_point instant{};
Clock::time_point fake_now() noexcept { return instant; }
void check(bool ok, int line) { if (!ok) { std::cerr << "Failed at line " << line << '\n'; std::abort(); } }
#define CHECK(x) check(bool(x), __LINE__)
class FakeAdapter final : public GameplayAdapter {
public:
    Sample data{Session::Story, PlayerState{10, {50,100,40.f,30.f}, 1,2,3,90, MountState{20,{30,100,20.f,{}}}}, WorldClock{11,30}};
    Capabilities caps{true,true,true,true,true,true};
    int executed = 0;
    Result outcome = Result::Confirmed;
    Request last{};
    Capabilities capabilities() const noexcept override { return caps; }
    Sample sample() noexcept override { return data; }
    Result execute(Request r, std::uint64_t player, std::uint64_t mount) noexcept override {
        CHECK(data.session == Session::Story && data.player && data.player->id == player);
        if (mount) CHECK(data.player->mount && data.player->mount->id == mount);
        ++executed; last = r; return outcome;
    }
};
}
int main() {
    Backend b(&fake_now); auto a = std::make_shared<FakeAdapter>();
    CHECK(!b.attach(a)); b.start(); CHECK(!b.attach(a)); b.start(true); CHECK(b.attach(a)); CHECK(!b.attach(a));
    CHECK(!b.snapshot().player_valid); CHECK(!b.request({Operation::RestoreHealth}));
    b.tick(); CHECK(b.identity().backend == BackendKind::Native); CHECK(b.snapshot().health == 50 && b.snapshot().clock_valid);
    CHECK(std::string_view(b.snapshot().status) == "Player ready");
    CHECK(b.view().sample.player->mount->id == 20); CHECK(supports(&b,"player.read"));
    CHECK(b.request_player_action({ActionKind::Heal})); CHECK(!b.request({Operation::RestoreStamina})); CHECK(a->executed == 0);
    b.tick(); CHECK(a->executed == 1 && b.view().result == Result::Confirmed);
    CHECK(b.request({Operation::RestoreStamina})); a->outcome = Result::Returned; b.tick(); CHECK(b.view().result == Result::Returned);
    CHECK(b.request({Operation::RestoreDeadEye})); a->outcome = Result::Failed; b.tick(); CHECK(b.view().result == Result::Failed);
    a->outcome = Result::Confirmed;
    CHECK(b.request({Operation::RestoreMountHealth})); a->data.player->mount->id = 21; b.tick(); CHECK(b.view().result == Result::Cancelled && a->executed == 3);
    CHECK(b.request({Operation::RestoreMountStamina})); b.tick(); CHECK(a->executed == 4);
    CHECK(!b.request({Operation::SetClock,{24,0}})); CHECK(b.request_player_action({ActionKind::SetClock,false,8,15})); b.tick(); CHECK(a->last.clock.hour == 8 && a->last.clock.minute == 15);
    CHECK(b.request({Operation::RestoreHealth})); a->data.session = Session::Other; b.tick(); CHECK(!b.snapshot().player_valid && !b.snapshot().writes_enabled && b.view().result == Result::Cancelled);
    CHECK(!b.request({Operation::RestoreHealth})); a->data.session = Session::Story; b.tick();
    CHECK(b.request({Operation::RestoreHealth})); instant += std::chrono::milliseconds(501); CHECK(!b.snapshot().player_valid && !b.view().fresh); b.tick(); CHECK(b.view().result == Result::Cancelled && a->executed == 5);
    a->data.player->vitals.stamina = -1.f; b.tick(); CHECK(!b.view().sample.player->vitals.stamina && !b.request({Operation::RestoreStamina}));
    a->caps.restore_health = false; b.tick(); CHECK(!b.request({Operation::RestoreHealth}));
    a->caps.restore_health = true; b.tick(); CHECK(b.request({Operation::RestoreHealth})); a->data.player->id++; b.tick(); CHECK(b.view().result == Result::Cancelled);
    CHECK(b.request({Operation::RestoreHealth})); b.detach(); CHECK(!b.view().attached && !b.snapshot().player_valid); b.tick(); CHECK(a->executed == 5);
    CHECK(b.attach(a)); b.tick(); b.stop(); CHECK(!b.started() && !b.view().attached); CHECK(!b.request({Operation::RestoreHealth}));
    std::cout << "RDR2 typed adapter and lifecycle tests passed\n";
}

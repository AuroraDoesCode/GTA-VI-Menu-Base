#include "ui/session_stop.hpp"
#include <cassert>
using namespace aurora;
struct Mock final : GamePort {
    GameSnapshot state{};
    auto_drive::Status drive{};
    black_hole::Status field{};
    vi::wardrobe::Status clothing{};
    GameSnapshot snapshot() const noexcept override {return state;}
    bool request_mission_hash() noexcept override {return false;}
    auto_drive::Status auto_drive_status() const noexcept override {return drive;}
    black_hole::Status black_hole_status() const noexcept override {return field;}
    vi::wardrobe::Status vi_wardrobe_status() const noexcept override {return clothing;}
};
int main() {
    Mock m;
    ui::SessionStop stop;
    assert(!stop.available() && !stop.request(&m));
    stop.enable();
    assert(stop.available() && !stop.requested());
    for (auto field : {&GameSnapshot::inventory_task_busy, &GameSnapshot::teleport_busy, &GameSnapshot::spawn_busy, &GameSnapshot::player_stream_busy, &GameSnapshot::vehicle_cruise_active}) {
        m.state.*field = true;
        assert(ui::session_stop_blocker(&m) && !stop.request(&m));
        m.state.*field = false;
    }
    m.state.mod_restore_remaining=1; assert(!stop.request(&m)); m.state.mod_restore_remaining=0;
    m.state.weapon_queue_remaining=1; assert(!stop.request(&m)); m.state.weapon_queue_remaining=0;
    m.drive.active=true; assert(!stop.request(&m)); m.drive.active=false;
    m.drive.pending=true; assert(!stop.request(&m)); m.drive.pending=false;
    m.clothing.busy=true; assert(!stop.request(&m)); m.clothing.busy=false;
    for (auto field : {&black_hole::Status::active,&black_hole::Status::pending,&black_hole::Status::request_pending,&black_hole::Status::cleanup_pending}) {
        m.field.*field=true; assert(!stop.request(&m)); m.field.*field=false;
    }
    assert(!ui::session_stop_blocker(&m));
    assert(stop.request(&m) && stop.requested());
    assert(!stop.available() && !stop.request(&m));
}

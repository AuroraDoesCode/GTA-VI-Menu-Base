#include "games/gta_vi/ui/maintenance.hpp"
#include <array>
#include <cassert>
#include <iostream>
using namespace aurora;
using namespace aurora::ui;
struct Mock final : GamePort {
    GameSnapshot s{};
    GameTarget target = GameTarget::GtaVI;
    unsigned calls = 0;
    int reject = -1, change = -1;
    std::array<int,3> kinds{};
    GameIdentity identity() const noexcept override { return {target, BackendKind::Native, nullptr}; }
    GameSnapshot snapshot() const noexcept override { return s; }
    bool request_mission_hash() noexcept override { return false; }
    bool record(int kind) noexcept {
        const auto n = calls++;
        if (n < kinds.size()) kinds[n] = kind;
        if (static_cast<int>(n) == change) ++s.vehicle_low;
        return static_cast<int>(n) != reject;
    }
    bool request_player_action(PlayerAction a) noexcept override { return record(100+static_cast<int>(a.kind)); }
    bool request_vehicle_action(VehicleAction a) noexcept override { return record(static_cast<int>(a.kind)); }
};
Mock ready() {
    Mock m;
    m.s.player_valid = m.s.vehicle_valid = m.s.in_vehicle = m.s.vehicle_controls = m.s.writes_enabled = true;
    m.s.vehicle_fuel_available = true;
    m.s.ped_low = 1; m.s.vehicle_low = 2;
    return m;
}
int main() {
    auto m = ready();
    auto r = request_maintenance(m,m.snapshot(),Maintenance::Recover);
    assert(r.queued==3 && r.requested==3 && m.calls==3);
    assert(m.kinds[0]==100+static_cast<int>(ActionKind::Heal));
    assert(m.kinds[1]==static_cast<int>(VehicleKind::Repair) && m.kinds[2]==static_cast<int>(VehicleKind::Wash));
    m=ready(); r=request_maintenance(m,m.snapshot(),Maintenance::Service);
    assert(r.queued==2 && r.requested==2 && m.calls==2);
    m=ready(); r=request_maintenance(m,m.snapshot(),Maintenance::ServiceWithFuel);
    assert(r.queued==3 && m.kinds[2]==static_cast<int>(VehicleKind::Refuel));
    m=ready(); m.s.vehicle_fuel_available=false;
    assert(request_maintenance(m,m.snapshot(),Maintenance::ServiceWithFuel).queued==0 && m.calls==0);
    assert(request_maintenance(m,m.snapshot(),Maintenance::Service).queued==2);
    m=ready(); m.reject=1;
    assert(request_maintenance(m,m.snapshot(),Maintenance::ServiceWithFuel).queued==1 && m.calls==2);
    m=ready(); m.reject=0;
    assert(request_maintenance(m,m.snapshot(),Maintenance::Recover).queued==0 && m.calls==1);
    m=ready(); m.change=0;
    assert(request_maintenance(m,m.snapshot(),Maintenance::Recover).queued==1 && m.calls==1);
    m=ready(); const auto old=m.snapshot(); ++m.s.vehicle_high;
    assert(request_maintenance(m,old,Maintenance::Service).queued==0 && m.calls==0);
    m=ready(); m.s.writes_enabled=false;
    assert(request_maintenance(m,m.snapshot(),Maintenance::Service).queued==0 && m.calls==0);
    m=ready(); m.s.in_vehicle=false;
    assert(request_maintenance(m,m.snapshot(),Maintenance::Recover).queued==0 && m.calls==0);
    m=ready(); m.target=GameTarget::GtaVEnhanced;
    assert(request_maintenance(m,m.snapshot(),Maintenance::Service).queued==0 && m.calls==0);
    std::cout << "Maintenance request tests passed\n";
}

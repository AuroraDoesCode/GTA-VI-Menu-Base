#pragma once
#include "ui/vi_vehicle_controls.hpp"

namespace aurora::ui {
// User-triggered requests only. Existing backend validation remains authoritative.
enum class Maintenance { Recover, Service, ServiceWithFuel };
struct MaintenanceResult {
    unsigned queued = 0;
    unsigned requested = 0;
};
inline bool maintenance_ready(const GameSnapshot& s, Maintenance mode) noexcept {
    return performance_ready(s) && (mode != Maintenance::ServiceWithFuel || s.vehicle_fuel_available);
}
inline MaintenanceResult request_maintenance(GamePort& port, const GameSnapshot& displayed,
                                              Maintenance mode) noexcept {
    MaintenanceResult result{0, mode == Maintenance::Service ? 2u : 3u};
    if (port.identity().target != GameTarget::GtaVI || !maintenance_ready(displayed, mode)) return result;
    const auto still_ready = [&] {
        const auto current = port.snapshot();
        return same_vehicle_target(displayed, current) && maintenance_ready(current, mode);
    };
    const auto vehicle = [&](VehicleKind action) {
        if (!still_ready() || !port.request_vehicle_action({action})) return false;
        ++result.queued;
        return true;
    };
    if (mode == Maintenance::Recover) {
        if (!still_ready() || !port.request_player_action({ActionKind::Heal})) return result;
        ++result.queued;
    }
    if (!vehicle(VehicleKind::Repair) || !vehicle(VehicleKind::Wash)) return result;
    if (mode == Maintenance::ServiceWithFuel) vehicle(VehicleKind::Refuel);
    return result;
}
inline const char* maintenance_message(MaintenanceResult r) noexcept {
    if (!r.queued) return "Maintenance request rejected";
    if (r.queued == r.requested) return "All maintenance requests queued";
    return "Partial maintenance requests queued; check action status";
}
}

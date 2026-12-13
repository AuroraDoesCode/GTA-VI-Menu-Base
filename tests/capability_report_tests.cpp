#include "ui/capability_report.hpp"
#include <string_view>
using namespace aurora;
using namespace aurora::ui;
int main() {
    GameSnapshot s{};
    StatsSnapshot stats{};
    auto rows = capability_report(s, stats);
    if (rows[0].state != ReportState::NoData || rows[2].state != ReportState::NotReported || rows[5].state != ReportState::NotReported) return 1;
    s.player_valid = true;
    s.vehicle_controls = true;
    s.spawn_available = true;
    s.spawn_busy = true;
    stats.busy = true;
    rows = capability_report(s, stats);
    if (rows[0].state != ReportState::Reported || rows[2].state != ReportState::NotReported || rows[3].state != ReportState::Reported || rows[4].state != ReportState::NoData || rows[5].state != ReportState::Busy || rows[8].state != ReportState::NotReported) return 2;
    s.spawn_busy = false;
    stats.available = true;
    rows = capability_report(s, stats);
    if (rows[5].state != ReportState::Reported || rows[8].state != ReportState::Busy) return 3;
    stats.busy = false;
    if (capability_report(s, stats)[8].state != ReportState::Reported) return 4;
    for (const auto& row : vi_catalogue_scope) {
        if (row.state != ReportState::LocalOnly && row.state != ReportState::NotImplemented && row.state != ReportState::Reported) return 5;
        if (std::string_view(report_state_label(row.state)).empty()) return 6;
    }
    return 0;
}

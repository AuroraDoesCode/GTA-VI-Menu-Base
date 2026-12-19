#include "games/gta_vi/natives/vehicle_tracker_watch.hpp"
#include <cstdlib>
#include <iostream>
using namespace aurora::native;
using namespace aurora::native::tracker;
using TrackerResult = aurora::native::tracker::Result;
#define check(expr) do { if (!(expr)) { std::cerr << "FAIL line " << __LINE__ << ": " << #expr << '\n'; std::abort(); } } while(false)
int main() {

    const std::uint32_t ordinary[] = {0x12345678};
    const std::uint32_t with_tracker[] = {0x12345678, tracker_items[2]};
    check(observe(false, 0).presence == Presence::Unknown);
    check(observe(false, 0, ordinary).presence == Presence::Unknown);
    check(observe(true, tracker_slot, ordinary).presence == Presence::Unknown);
    check(observe(true, ordinary[0]).presence == Presence::Unknown);
    check(observe(true, 0, ordinary).presence == Presence::Clear);
    check(observe(false, 0, with_tracker).item == tracker_items[2]);
    check(observe(true, 0, with_tracker).presence == Presence::Fitted);
    for (auto item : tracker_items) check(observe(true, item).presence == Presence::Fitted);
    int removed = 0, swapped = 0;
    auto remove = [&] { ++removed; return true; };
    auto fallback = [&] { ++swapped; return true; };
    const Observation clear{Presence::Clear, 0}, fitted{Presence::Fitted, tracker_items[0]}, unknown{};
    Watch existing;
    existing.start(100, false);
    existing.tick(100, fitted, remove, fallback);
    check(removed == 1 && swapped == 0 && existing.active());
    existing.tick(101, clear, remove, fallback);
    check(!existing.clear_seen);
    existing.tick(600, clear, remove, fallback);
    existing.tick(2100, clear, remove, fallback);
    existing.tick(3600, clear, remove, fallback);
    existing.tick(5100, clear, remove, fallback);
    check(existing.active());
    existing.tick(5600, clear, remove, fallback);
    check(existing.result == TrackerResult::Clear && removed == 1 && swapped == 0);
    Watch already;
    already.start(0, false);
    for (auto t : {0,1500,3000,4500,5000}) already.tick(t, clear, remove, fallback);
    check(already.result == TrackerResult::Clear && already.attempts == 0);

    Watch late;
    late.start(0, false);
    late.tick(0, clear, remove, fallback);
    late.tick(1500, fitted, remove, fallback);
    check(late.attempts == 1 && !late.clear_seen && swapped == 0);
    for (auto t : {2000,3500,5000,6500}) late.tick(t, clear, remove, fallback);
    check(late.active());
    late.tick(7000, clear, remove, fallback);
    check(late.result == TrackerResult::Clear);

    Watch unreadable;
    unreadable.start(0, false);
    for (unsigned t = 0; t <= 5000; t += 500) unreadable.tick(t, unknown, remove, fallback);
    check(unreadable.result == TrackerResult::Unconfirmed && unreadable.attempts == 4 && swapped == 0);
    Watch refused;
    refused.start(0, false);
    for (unsigned t = 0; t <= 5000; t += 500) refused.tick(t, fitted, remove, fallback);
    check(refused.result == TrackerResult::StillFitted && refused.attempts == 4 && swapped == 0);
    Watch spawned;
    spawned.start(0, true);
    spawned.tick(0, fitted, remove, fallback);
    check(spawned.attempts == 0);
    spawned.tick(250, fitted, remove, fallback);
    spawned.tick(750, fitted, remove, fallback);
    spawned.tick(1250, fitted, remove, fallback);
    check(spawned.attempts == 2 && swapped == 1);
    for (auto t : {1750,3250,4750,6250,6750}) spawned.tick(t, clear, remove, fallback);
    check(spawned.result == TrackerResult::Clear);
    Watch unknown_spawn;
    unknown_spawn.start(0, true);
    for (unsigned t = 250; t <= 5250; t += 500) unknown_spawn.tick(t, unknown, remove, fallback);
    check(unknown_spawn.result == TrackerResult::Unconfirmed && swapped == 1);
    Watch resumed;
    resumed.start(0, false);
    resumed.tick(0, clear, remove, fallback);
    resumed.tick(6000, clear, remove, fallback);
    check(resumed.active());
    resumed.tick(6500, clear, remove, fallback);
    check(resumed.result == TrackerResult::Clear);
    Watch expired;
    expired.start(0, false);
    expired.tick(0, clear, remove, fallback);
    expired.tick(1500, clear, remove, fallback);
    expired.tick(13000, clear, remove, fallback);
    check(expired.result == TrackerResult::Unconfirmed);
    Watch fault;
    fault.start(0, false);
    fault.tick(0, fitted, [] { return false; }, fallback);
    check(fault.result == TrackerResult::Fault);
    Watch cancelled;
    cancelled.start(0, false);
    cancelled.result = TrackerResult::Cancelled;
    const auto previous = removed;
    cancelled.tick(10000, fitted, remove, fallback);
    check(removed == previous && cancelled.result == TrackerResult::Cancelled);
    std::cout << "VI tracker observation, bounded removal, refit and verification tests passed\n";
}

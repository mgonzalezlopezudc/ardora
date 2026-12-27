// SPDX-License-Identifier: LGPL-3.0-or-later
#include "ardora/applications/observatoryv/Fleet.h"
#include <array>
#include <cassert>
#include <cmath>
#include <iostream>
#include <stdexcept>

int main() {
    // Two paths exchange endpoints: endpoints alone miss the collision.
    assert(obv::Fleet::separation(-100, 0, 200, 0) == 0);
    assert(obv::Fleet::separation(-100, 30, 200, 0) == 30);
    obv::Fleet baseline(4);
    std::array<int, 16> baselineUrgency{};
    baselineUrgency[4] = 9;
    for (int tick = 0; tick < 3; ++tick) {
        baseline.step(tick, baselineUrgency, false);
        for (int i = 0; i < 16; ++i) assert(baseline.vehicles[i].task == i);
    }
    assert(baseline.dispatches == 0);
    obv::Fleet noVehicles(5);
    for (auto& v : noVehicles.vehicles) v.failedUntil = 2;
    noVehicles.step(0, baselineUrgency, true);
    assert(noVehicles.dispatches == 0);
    obv::Fleet failed(3);
    std::array<int, 16> alarm{};
    alarm[0] = 10;
    failed.vehicles[0].failedUntil = 2;
    failed.step(0, alarm, true);
    bool reassigned = false;
    for (int i = 1; i < 16; ++i) reassigned |= failed.vehicles[i].task == 0;
    assert(reassigned && !failed.vehicles[0].available);
    failed.step(1, alarm, true);
    failed.step(2, alarm, true);
    assert(failed.recoveries == 1 && failed.vehicles[0].available);
    obv::Fleet fleet(17), repeat(17);
    std::array<int, 16> urgency{};
    int uncovered = 0, unavailable = 0;
    for (int tick = 0; tick < 12960; ++tick) {
        urgency.fill(0);
        urgency[(tick / 12) % 16] = 3;
        fleet.step(tick, urgency, true);
        repeat.step(tick, urgency, true);
        assert(std::count_if(fleet.vehicles.begin(), fleet.vehicles.end(),
                             [](const auto& v) { return v.dock >= 0; }) <= 2);
        for (int s = 0; s < 16; ++s) {
            bool covered = false;
            for (const auto& v : fleet.vehicles)
                if (v.available && std::hypot(v.x - 300. * (s % 8), v.y - 300. * (s / 8)) < 250) covered = true;
            if (!covered) ++uncovered;
        }
        for (int i = 0; i < 16; ++i) {
            const auto& v = fleet.vehicles[i];
            assert(v.uncertainty >= .5 && v.uncertainty <= 5);
            for (int j = 0; j < i; ++j) {
                assert(v.dock < 0 || fleet.vehicles[j].dock != v.dock);
                assert(v.task < 0 || fleet.vehicles[j].task != v.task);
            }
            unavailable += !v.available;
            assert(std::isfinite(v.x) && std::isfinite(v.y));
            assert(std::hypot(v.vx, v.vy) <= .600001);
            assert(v.energy >= 0 && v.energy <= 10000000);
            assert(v.x == repeat.vehicles[i].x && v.y == repeat.vehicles[i].y);
        }
    }
    assert(fleet.recoveries == 5);
    assert(fleet.joules > 0 && fleet.minimum >= 20);
    assert(unavailable > 0);
    assert(uncovered < 12960 * 16 / 5);
    bool threw = false;
    try { fleet.step(12961, urgency, true); } catch (const std::invalid_argument&) { threw = true; }
    assert(threw);
    std::cout << "uncovered=" << uncovered << " unavailable=" << unavailable << " minimum=" << fleet.minimum
              << " dispatches=" << fleet.dispatches << " recoveries=" << fleet.recoveries << " joules=" << fleet.joules << '\n';
}

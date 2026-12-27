// SPDX-License-Identifier: LGPL-3.0-or-later
#pragma once
#include <algorithm>
#include <cmath>

namespace obvi {
constexpr double sampleJ = .002;
constexpr double transmitReserveJ = .005;
struct Budget {
    long double generated = 0, conversion = 0, idle = 0, spill = 0, service = 0;
    long starts = 0, stops = 0, visits = 0, deferred = 0;
};

struct Battery {
    double joules = 0, capacity = 40, cutoff = 0;
    bool running = true;
    // Open-circuit voltage with a steeper knee near the empty state.
    double voltage() const {
        double f = joules / capacity;
        return 2.8 + .6*f + .2*(1 - std::exp(-20*f));
    }
    void condition(double waterC, int day, Budget& budget) {
        capacity = 40 * (1 - .0003*day);
        // Cold makes some of the stored charge inaccessible, without destroying it.
        cutoff = capacity * (.025 + .01*std::clamp(15-waterC,0.,10.));
        if (joules > capacity) {
            budget.spill += joules-capacity;
            joules = capacity;
        }
    }
    void update(Budget& budget) {
        if (running && (joules < cutoff + sampleJ || voltage() < 2.94)) {
            running = false;
            budget.stops++;
        }
        else if (!running && joules >= cutoff + 2) {
            running = true;
            budget.starts++;
        }
    }
    bool canSpend(double cost) const { return running && joules >= cutoff + cost; }
    // Forecast a fortnight under today's input and normal duty.
    double projection(double watts) const {
        return joules - cutoff + 14*86400*(.82*watts - 25e-6);
    }
    void replenish(Budget& budget) {
        double amount = std::min(capacity-joules,20.);
        joules += amount;
        budget.service += amount;
        budget.visits++;
    }
    void close(double watts, double idleWatts, Budget& budget) {
        double source = watts*1200;
        budget.generated += source;
        budget.conversion += source*.18;
        double used = std::min(joules + .82*source,1200*idleWatts);
        budget.idle += used;
        joules += .82*source - used;
        if (joules > capacity) {
            budget.spill += joules-capacity;
            joules = capacity;
        }
        update(budget);
    }
};

// Ration for a scheduled sample and a bounded retry allowance before increasing
// the background load. Low input can force a longer observation interval.
struct Duty {
    int period;
    double idle;
};
inline Duty chooseDuty(const Battery& cell, double watts, bool managed) {
    if (!cell.running)
        return {0, 1e-6};
    if (!managed || cell.projection(watts) >= 5)
        return {6,24e-6};
    double available = .82*watts - 4e-6;
    for (int period : {6,9,18,36})
        if (available * period * 1200 >= sampleJ + 2*transmitReserveJ)
            return {period,4e-6};
    return {36,4e-6};
}
} // namespace obvi

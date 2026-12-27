// SPDX-License-Identifier: LGPL-3.0-or-later
#pragma once
#include "ardora/applications/observatoryfleet/Mission.h"
#include <array>
#include <limits>

namespace inet::autonomy
{
constexpr int period = 10800, day = 86400, cycle = 30 * day;
constexpr double sense = .0048, transmit = .025, standby = .000036;
inline int forcingTime(int t) { return t % cycle; }

// Self-discharge and calendar fade are distinct. Here only the usable
// capacity declines. Lost capacity costs stored energy only when full.
struct Cell {
    double initial, stored, limit, generation = 0, spill = 0, load = 0, last = 0;
    explicit Cell(double capacity = 100) : initial(capacity), stored(capacity), limit(capacity)
    {
        if (!std::isfinite(initial) || initial <= 0)
            throw std::invalid_argument("Invalid initial storage");
    }
    void advance(double end, double harvest, double demand)
    {
        if (!std::isfinite(end + harvest + demand) || end < last || harvest < 0 || demand < 0)
            throw std::invalid_argument("Invalid energy interval");
        double dt = end - last;
        generation += harvest * dt;
        stored += harvest * dt;
        last = end;
        consume(demand * dt);
        limit = initial * std::max(.7, 1 - .001 * end / day);
        spill += std::max(0., stored - limit);
        stored = std::min(stored, limit);
    }
    bool consume(double amount)
    {
        if (!std::isfinite(amount) || amount < 0)
            throw std::invalid_argument("Invalid load");
        double used = std::min(amount, stored);
        load += used;
        stored -= used;
        return used == amount;
    }
    bool balanced() const
    {
        return stored >= 0 && stored <= limit && std::abs(initial + generation - load - spill - stored) < 1e-7;
    }
};

struct Advertisement {
    double at, available, cost;
    double lifetime(double now) const
    {
        if (!std::isfinite(at + available + cost + now) || at > now || now - at >= period || available < cost ||
            cost <= 0)
            return -1;
        return available / cost;
    }
};
inline int choose(const std::array<Advertisement, 2> &peers, double now, bool managed)
{
    double a = peers[0].lifetime(now), b = peers[1].lifetime(now);
    if (managed && b > a)
        return 1;
    return a >= 1 ? 0 : -1;
}

inline bool allowed(double energy, double plannedSeconds)
{
    return std::isfinite(energy + plannedSeconds) && plannedSeconds > 0 &&
           energy >= 12000 + 40 * plannedSeconds + survey::Battery::hotel * period + 100;
}

// Use the actual taper equation to forecast when to disconnect. The
// remainder of the reserved window stays available as a timing guard.
inline double chargingSeconds(double joules, double target)
{
    using B = survey::Battery;
    const double knee = .8 * B::capacity;
    return std::max(0., std::min(target, knee) - joules) / (195.8 * B::efficiency - B::hotel) +
           std::max(0., target - std::max(joules, knee)) / (97.9 * B::efficiency - B::hotel);
}
} // namespace inet::autonomy

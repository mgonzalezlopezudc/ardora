// SPDX-License-Identifier: LGPL-3.0-or-later
#pragma once
#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <tuple>

namespace inet::survey
{

// Input is measured on the supply side of the DC converter. The hotel
// load continues during charging, even after the battery reaches capacity.
struct Battery {
    static constexpr double capacity = 240000, efficiency = .865, hotel = .6;
    double joules = capacity, load = 0, input = 0, rejected = 0, conversion = 0, accepted = 0;
    double time = 0;
    bool charging = false, moving = false;
    bool spend(double amount)
    {
        if (!(amount >= 0))
            throw std::invalid_argument("Negative load");
        double used = std::min(amount, joules);
        load += used;
        joules -= used;
        return used == amount;
    }
    void advance(double now)
    {
        if (!(now >= time) || (charging && moving))
            throw std::logic_error("Invalid battery state");
        double dt = now - time;
        time = now;
        if (!charging) {
            spend(dt * (hotel + (moving ? 40 : 0)));
            return;
        }
        // Split at the taper threshold so results do not depend on the
        // number of intervening events.
        auto supply = [&](double power, double seconds) {
            double draw = seconds * hotel, dc = std::min(power * efficiency * seconds, capacity - joules + draw);
            load += draw;
            accepted += dc;
            input += power * seconds;
            conversion += dc * (1 / efficiency - 1);
            rejected += std::max(0., power * seconds - dc / efficiency);
            joules = std::min(capacity, joules + dc - draw);
        };
        double first = std::clamp((.8 * capacity - joules) / (195.8 * efficiency - hotel), 0., dt);
        supply(195.8, first);
        supply(97.9, dt - first);
    }
    bool balanced() const
    {
        return joules >= 0 && joules <= capacity && std::abs(capacity + accepted - load - joules) < 1e-5 &&
               std::abs(input - accepted - conversion - rejected) < 1e-5;
    }
};

enum class Occupancy { Unknown, Clear, Occupied };
struct Berth {
    int owner = -1, generation = 0;
    double end = 0;
    Occupancy sensor = Occupancy::Unknown;
    bool powered = false, healthy = true;
    int request(int vehicle, double now, double until)
    {
        if (!healthy || powered || sensor != Occupancy::Clear || now >= until || (owner >= 0 && now < end))
            return 0;
        owner = vehicle;
        end = until;
        return ++generation;
    }
    bool valid(int vehicle, int token, double now) const
    {
        return healthy && owner == vehicle && token == generation && now < end;
    }
    bool confirm(int vehicle, int token, double now, bool aligned)
    {
        if (!valid(vehicle, token, now) || !aligned || sensor != Occupancy::Occupied || powered)
            return false;
        return powered = true;
    }
    void observe(Occupancy value, double now)
    {
        sensor = value;
        if (now >= end || !healthy || sensor != Occupancy::Occupied)
            powered = false;
    }
    void release(int vehicle, int token)
    {
        if (vehicle == owner && generation == token) {
            powered = false;
            owner = -1;
        }
    }
};

struct Lease {
    int owner = -1, epoch = 0;
    double end = 0;
    bool done = false;
    bool award(int vehicle, double now, double until)
    {
        if (done || now < end || until <= now)
            return false;
        owner = vehicle;
        epoch++;
        end = until;
        return true;
    }
    bool valid(int vehicle, int version, double now) const
    {
        return !done && owner == vehicle && epoch == version && now < end;
    }
    bool complete(int vehicle, int version, double now)
    {
        if (!valid(vehicle, version, now))
            return false;
        return done = true;
    }
};

struct Bid {
    int vehicle;
    double age, travel, reserve, window, error, berthWait;
    double cost() const
    {
        if (reserve < 24000 || window < 90 || error > 2)
            return INFINITY;
        return travel + .05 * berthWait + 100 * error - .001 * reserve - .01 * age;
    }
    auto order() const { return std::make_pair(cost(), vehicle); }
};

struct CellularService {
    virtual ~CellularService() = default;
    virtual bool covered(double begin, double end) const = 0;
    virtual double seconds(int bytes) const = 0;
};

struct CoastalCell final : CellularService {
    double loss = INFINITY, restored = INFINITY;
    bool covered(double begin, double end) const override { return end < loss || begin >= restored; }
    double seconds(int bytes) const override { return .04 + bytes * 8 / 256000.; }
};

enum class Link { Optical, Induction, Acoustic };
inline Link select(double range, bool aligned, bool clear)
{
    if (range <= 25 && aligned && clear)
        return Link::Optical;
    return range <= 2 ? Link::Induction : Link::Acoustic;
}
} // namespace inet::survey

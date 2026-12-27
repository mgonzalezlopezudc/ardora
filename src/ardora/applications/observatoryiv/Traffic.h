// SPDX-License-Identifier: LGPL-3.0-or-later
#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "ardora/applications/oceannavigation/Navigation.h"
#include "ardora/physicallayer/wireless/coastal/CoastalChannel.h"

namespace inet::traffic
{
// Only vector arithmetic is shared with navigation. These coordinates
// follow CoastalChannel (east, south, depth below SRVH, in metres).
using navigation::Point;

inline Point target(int sector)
{
    return {-140. + 360. * sector / 7, -630. - 45. * (sector % 4), 7};
}

inline Point instrument(int site)
{
    return target(site % 8) + Point{5. * (site / 8 % 8) - 17.5, 5. * (site / 64) - 17.5, 3};
}

inline Point station(int berth) { return {-140. + 360. * berth, 0, 5}; }
inline Point gateway(int berth) { return station(berth) + Point{0, 20, 0}; }

struct Segment {
    Point from, to;
    double start, end;

    Point at(double t) const { return from + (to - from) * std::clamp((t - start) / (end - start), 0., 1.); }
};

inline double dot(Point a, Point b) { return a.x * b.x + a.y * b.y + a.z * b.z; }

// Relative position is r + u*d over the closed overlap, 0 <= u <= 1.
// Include a single shared endpoint and zero relative velocity.
inline double closest(const Segment& a, const Segment& b)
{
    double first = std::max(a.start, b.start), last = std::min(a.end, b.end);
    if (first > last)
        return std::numeric_limits<double>::infinity();
    Point r = a.at(first) - b.at(first);
    Point d = a.at(last) - b.at(last) - r;
    double squared = dot(d, d);
    double u = squared == 0 ? 0 : std::clamp(-dot(r, d) / squared, 0., 1.);
    return norm(r + d * u);
}

// E4CO-v3 cells are wider than 11 m. Each subsegment's padded box
// spans at most 4 + 2*3 m in either axis, so its corners enumerate
// every touched cell. The deepest endpoint bounds the entire box.
inline void checkWater(const CoastalChannel& chart, Point a, Point b)
{
    constexpr double radius = 3; // 1 m exclusion radius plus up to 2 m position error
    if (std::min(a.z, b.z) <= radius)
        throw std::domain_error("Traffic envelope reaches the surface");
    chart.validateRoute(a.x, a.y, a.z, b.x, b.y, b.z);
    int count = std::max(1, int(std::ceil(distance(a, b) / 4)));
    Point p = a;
    for (int i = 1; i <= count; ++i) {
        Point q = a + (b - a) * (double(i) / count);
        for (double x : {std::min(p.x, q.x) - radius, std::max(p.x, q.x) + radius})
            for (double y : {std::min(p.y, q.y) - radius, std::max(p.y, q.y) + radius})
                if (std::max(p.z, q.z) + radius >= chart.depth(x, y))
                    throw std::domain_error("Traffic envelope reaches the seabed");
        p = q;
    }
}

enum class Hold { None, Idle, Navigation, Current, NoSlot };

struct Trip {
    bool launched = false, emergency = false;
    Hold hold = Hold::Idle;
    int berth = -1, conflicts = 0;
    double depart = 0, arrive = 0, leave = 0, returned = 0, chargeStart = 0, ready = 0;
    double distance = 0, underway = 0, margin = std::numeric_limits<double>::infinity();
    std::vector<Segment> legs;
};

using Wave = std::array<Trip, 8>;

inline double separation(const Trip& a, const Trip& b)
{
    double result = std::numeric_limits<double>::infinity();
    for (const auto& x : a.legs)
        for (const auto& y : b.legs)
            result = std::min(result, closest(x, y));
    return result;
}

class Traffic
{
    static constexpr double waveSeconds = 10800, approach = 20, step = 10;

    // Solve |groundSpeed * direction - current| = 1.5 m/s.
    static double duration(Point a, Point b, Point current)
    {
        double length = distance(a, b);
        double along = dot(b - a, current) / length;
        double speed = along + std::sqrt(1.5 * 1.5 - dot(current, current) + along * along);
        return length / speed;
    }

    static Trip route(int berth, Point turn, Point current, double depart, double dwell, double recharge)
    {
        Point home = station(berth);
        double out = duration(home, turn, current), back = duration(turn, home, current);
        Trip t;
        t.launched = true;
        t.hold = Hold::None;
        t.berth = berth;
        t.depart = depart;
        t.arrive = depart + out;
        t.leave = t.arrive + dwell;
        t.chargeStart = t.returned = t.leave + back;
        t.ready = t.returned + recharge;
        t.underway = out + back;
        t.distance = 2 * distance(home, turn);
        t.legs.push_back({home, turn, t.depart, t.arrive});
        if (dwell > 0)
            t.legs.push_back({turn, turn, t.arrive, t.leave});
        t.legs.push_back({turn, home, t.leave, t.returned});
        t.legs.push_back({home, home, t.returned, t.ready});
        return t;
    }

    // Reserve the first 20 s of egress and final 20 s of approach as
    // well as actual occupancy. Skip over forbidden times in one jump.
    static double delay(const Trip& candidate, const Wave& wave, double required)
    {
        double wait = 0;
        for (const auto& other : wave) {
            if (!other.launched || other.berth != candidate.berth)
                continue;
            auto check = [&](double start, double end) {
                if (start < other.depart + approach && end > other.depart)
                    wait = std::max(wait, other.depart + approach - start);
                if (start < other.ready && end > other.returned - approach)
                    wait = std::max(wait, other.ready - start);
            };
            check(candidate.depart, candidate.depart + approach);
            check(candidate.returned - approach, candidate.ready);
        }
        if (wait > 0)
            return std::ceil(wait / step) * step;
        for (const auto& other : wave)
            if (other.launched && separation(candidate, other) < required)
                return step;
        return 0;
    }

    // The alarm is revealed halfway out. Keep every other commitment
    // fixed. If a reversal would be unsafe even after waiting, retain
    // the already cleared route and skip collection at the sector.
    static void recover(Wave& wave, int vehicle, Point current, double recharge, double required)
    {
        Trip original = std::move(wave[vehicle]);
        wave[vehicle] = {};
        Point turn = (original.legs.front().from + original.legs.front().to) * .5;
        int conflicts = original.conflicts;
        double dwell = 0;
        for (;;) {
            auto t = route(original.berth, turn, current, original.depart, dwell, recharge);
            if (t.returned > original.returned) {
                original.emergency = true;
                original.conflicts = conflicts;
                wave[vehicle] = std::move(original);
                return;
            }
            double wait = delay(t, wave, required);
            if (wait == 0) {
                t.emergency = true;
                t.conflicts = conflicts;
                wave[vehicle] = std::move(t);
                return;
            }
            dwell += wait;
            ++conflicts;
        }
    }

  public:
    explicit Traffic(const std::string& path)
    {
        CoastalChannel chart(path);
        // All trips and emergency reversals are subsets of these tracks.
        for (int berth = 0; berth < 2; ++berth)
            for (int sector = 0; sector < 8; ++sector)
                checkWater(chart, station(berth), target(sector));
        for (int site = 0; site < 512; ++site) {
            Point p = instrument(site);
            if (chart.depth(p.x, p.y) <= p.z)
                throw std::domain_error("Instrument outside water column");
        }
    }

    Wave plan(double start, const std::array<int, 8>& sectors, Point current, double uncertainty,
              int emergency = -1, double service = 600, double recharge = 600) const
    {
        double cutoff = start + waveSeconds;
        if (!(start >= 0 && cutoff + 1 > cutoff && cutoff + service > cutoff &&
              std::isfinite(service) && cutoff + recharge > cutoff && std::isfinite(recharge) && uncertainty >= 0 &&
              navigation::finite(current) && current.z == 0 && emergency >= -1 && emergency < 8))
            throw std::invalid_argument("Invalid wave input");
        Wave wave;
        std::array<bool, 8> assigned{};
        double required = 2 + 2 * uncertainty;
        for (int i = 0; i < 8; ++i) {
            int sector = sectors[i];
            if (sector == -1)
                continue;
            if (sector < 0 || sector >= 8 || assigned[sector])
                throw std::invalid_argument("Invalid or duplicate sector");
            assigned[sector] = true;
            auto& trip = wave[i];
            if (uncertainty > 2 || norm(current) > .5) {
                trip.hold = uncertainty > 2 ? Hold::Navigation : Hold::Current;
                continue;
            }
            trip.hold = Hold::NoSlot;
            double depart = start;
            for (;;) {
                auto candidate = route(i / 4, target(sector), current, depart, service, recharge);
                if (candidate.ready >= cutoff)
                    break;
                double wait = delay(candidate, wave, required);
                if (wait == 0) {
                    candidate.conflicts = trip.conflicts;
                    trip = std::move(candidate);
                    break;
                }
                depart += wait;
                ++trip.conflicts;
            }
        }
        if (emergency >= 0 && wave[emergency].launched)
            recover(wave, emergency, current, recharge, required);
        for (int i = 0; i < 8; ++i)
            for (int j = 0; j < i; ++j) {
                if (!wave[i].launched || !wave[j].launched)
                    continue;
                double margin = separation(wave[i], wave[j]) - required;
                wave[i].margin = std::min(wave[i].margin, margin);
                wave[j].margin = std::min(wave[j].margin, margin);
            }
        return wave;
    }
};

} // namespace inet::traffic

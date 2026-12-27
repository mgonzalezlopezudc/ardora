// SPDX-License-Identifier: LGPL-3.0-or-later
#pragma once
#include "ardora/applications/observatoryfleet/FleetEnvironment.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <deque>
#include <stdexcept>
#include <vector>

namespace obv {
using inet::fleet::draw;
constexpr int sites = 1024, slots = 72;
constexpr double sampleCost = .002;
inline int row(int i) { return i / 8 % 8; }
inline int col(int i) { return i % 8; }
inline double east(int i) { return 300 * (i / 64 % 8) + 32 * col(i) - 112; }
inline double north(int i) { return 300 * (i / 512) + 32 * row(i) - 112; }

struct Event {
    int onset, sector, x, y;
    bool matched = false;
    bool contains(int i, int t) const {
        return t >= onset && t < onset + 3 && i / 64 == sector &&
               std::abs(col(i)-x) <= 1 && std::abs(row(i)-y) <= 1;
    }
};
inline Event forcing(int seed, int day) {
    return {day * slots + 6 + int(54 * draw(seed,101,0,day)), int(16 * draw(seed,102,0,day)),
            1 + int(6 * draw(seed,103,0,day)), 1 + int(6 * draw(seed,104,0,day))};
}
struct Report { int site, tick; bool hot; };
struct Sensor {
    double energy = 0;
    int depleted = 0;
    int awakeUntil = -1;
    std::deque<Report> queue;
    int expire(int t) {
        int n = 0;
        while (!queue.empty() && t - queue.front().tick >= 9) {
            queue.pop_front();
            ++n;
        }
        return n;
    }
    bool sample(int seed, int i, int t, bool adaptive, const Event& event) {
        bool due = adaptive ? (i + t) % 5 == 0 || t <= awakeUntil : t % 9 == 0;
        depleted += due && energy < sampleCost;
        if (!due || energy < sampleCost)
            return false;
        energy -= sampleCost;
        double temperature = 14 + 2 * draw(seed,105,i,t);
        if (event.contains(i,t) || draw(seed,106,i,t) < .00015)
            temperature += 4;
        bool hot = temperature >= 17;
        if (hot)
            awakeUntil = t + 2;
        if (queue.size() >= 9)
            throw std::logic_error("queue lifetime bound");
        queue.push_back({i,t,hot});
        return true;
    }
};

struct Shore {
    std::array<int,sites> latest, high;
    std::array<int,16> last;
    Shore() { latest.fill(-100); high.fill(-100); last.fill(-100); }
    // FIFO at each source. A second path may carry the same sample.
    bool receive(Report r) {
        if (latest[r.site] >= r.tick)
            return false;
        latest[r.site] = r.tick;
        if (r.hot)
            high[r.site] = r.tick;
        return true;
    }
    // Report ages and warning times are measured at the slot's closing boundary.
    int witness(Report r, int end, bool corroborate) {
        int i = r.site;
        if (!r.hot || end-r.tick > 2 || end <= r.tick || end-last[i/64] < 6)
            return -1;
        if (!corroborate) {
            last[i/64] = end;
            return i;
        }
        for (int j = i/64*64; j < i/64*64 + 64; ++j)
            if (j != i && end-high[j] <= 2 && std::abs(row(i)-row(j)) <= 1 && std::abs(col(i)-col(j)) <= 1) {
                last[i/64] = end;
                return j;
            }
        return -1;
    }
};
inline bool score(std::vector<Event>& events, Report a, Report b, int end) {
    for (auto& e : events)
        if (!e.matched && end > e.onset && end <= e.onset + 12 &&
            (e.contains(a.site,a.tick) || e.contains(b.site,b.tick))) {
            e.matched = true;
            return true;
        }
    return false;
}
} // namespace obv

// SPDX-License-Identifier: LGPL-3.0-or-later
#pragma once

#include <algorithm>
#include <cmath>
#include <vector>

namespace inet {

// MU-Sync section 4.2, shared by the UDP and native acoustic services.
struct MuSyncFit
{
    struct Exchange { double t1, t2, t3, t4; };
    struct Pair { double x, y; };
    struct Fit { double rate, offset, residual; };
    static Fit regress(const std::vector<Pair>& points)
    {
        double x = 0, y = 0;
        for (auto p : points) {
            x += p.x;
            y += p.y;
        }
        x /= points.size();
        y /= points.size();
        double xx = 0, xy = 0;
        for (auto p : points) {
            xx += (p.x - x) * (p.x - x);
            xy += (p.x - x) * (p.y - y);
        }
        if (!(xx > 0))
            return {0, 0, INFINITY};
        double rate = xy / xx, offset = y - rate * x, residual = 0;
        for (auto p : points)
            residual = std::max(residual, std::abs(rate * p.x + offset - p.y));
        return {rate, offset, residual};
    }

    static Fit estimateFit(const std::vector<Exchange>& exchanges)
    {
        if (exchanges.size() < 3)
            return {0, 0, INFINITY};
        std::vector<Pair> points;
        for (auto e : exchanges)
            points.push_back({e.t1, e.t2});
        double rough = regress(points).rate;
        if (!(rough > 0))
            return {0, 0, INFINITY};
        points.clear();
        for (auto e : exchanges) {
            // MU-Sync Eq. 2 removes the responder's turnaround in reference seconds.
            double delay = (e.t4 - e.t1 - (e.t3 - e.t2) / rough) / 2;
            if (delay >= 0)
                points.push_back({e.t1 + delay, e.t2});
        }
        return points.size() >= 3 ? regress(points) : Fit{0, 0, INFINITY};
    }
};

} // namespace inet

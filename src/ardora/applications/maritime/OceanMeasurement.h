// SPDX-License-Identifier: LGPL-3.0-or-later
#ifndef __ARDORA_OCEANMEASUREMENT_H
#define __ARDORA_OCEANMEASUREMENT_H

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace inet::ocean {

// Raw simulation ticks preserve equality at the age boundary.
struct Latest {
    int64_t acquired = -1;
    double value = 0;

    void accept(int64_t timestamp, double reading)
    {
        if (timestamp > acquired) {
            acquired = timestamp;
            value = reading;
        }
    }

    bool covered(int64_t now, int64_t limit) const
    {
        return acquired >= 0 && acquired <= now && now - acquired < limit;
    }
};

// The fixed station sees up to two discontinuities between acquisitions.
// A zero-width pulse denotes a persistent step. Times are in seconds.
inline double response(double previous, double from, double until, double background,
                       double inside, double arrival, double duration, double tau)
{
    double end = duration == 0 ? INFINITY : arrival + duration;
    if (tau == 0)
        return until >= arrival && until < end ? inside : background;
    auto advance = [&](double right, double target) {
        if (right > from) {
            previous += (target - previous) * -std::expm1(-(right - from) / tau);
            from = right;
        }
    };
    advance(std::min(until, arrival), background);
    advance(std::min(until, end), inside);
    advance(until, background);
    return previous;
}

} // namespace inet::ocean

#endif

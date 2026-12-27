// SPDX-License-Identifier: LGPL-3.0-or-later
#ifndef __ARDORA_ARRAY_H
#define __ARDORA_ARRAY_H

#include <array>
#include "Navigation.h"

namespace inet::navigation {

// L-shaped, level, far-field array. Element 0 is at the origin, the
// remaining elements lie one baseline along body x and y.
struct ArraySample {
    std::array<double, 3> arrival;
    std::array<double, 3> phase;
};

struct Array {
    double baseline, yaw, frequency, soundSpeed;
    static constexpr double tau = 6.283185307179586;

    // Physical observation, independent of any power-only channel taps.
    ArraySample observe(Point toSource, double referenceArrival) const
    {
        auto body = rotate(toSource, -yaw) * (1 / norm(toSource));
        ArraySample result{{referenceArrival, referenceArrival - body.x * baseline / soundSpeed,
                            referenceArrival - body.y * baseline / soundSpeed}, {}};
        for (size_t i = 1; i < 3; ++i)
            result.phase[i] = std::remainder(tau * frequency * (result.arrival[i] - referenceArrival), tau);
        return result;
    }

    // The survey supplies the hemisphere (+1 below, -1 above). Coplanar
    // sensors alone cannot distinguish the two mirror solutions.
    bool direction(const ArraySample& sample, bool usePhase, int hemisphere, Point& result) const
    {
        if ((hemisphere != 1 && hemisphere != -1) || !(baseline > 0) || !(soundSpeed > 0) ||
            !(frequency > 0) || (usePhase && baseline * frequency >= soundSpeed / 2))
            return false;
        auto component = [&](size_t i) {
            double dt = usePhase ? (sample.phase[i] - sample.phase[0]) / (tau * frequency)
                                 : sample.arrival[i] - sample.arrival[0];
            return -soundSpeed * dt / baseline;
        };
        double x = component(1), y = component(2), zz = 1 - x * x - y * y;
        if (!(zz >= -1e-10))
            return false;
        result = rotate({x, y, hemisphere * std::sqrt(std::max(0., zz))}, yaw);
        return finite(result);
    }
};

} // namespace inet::navigation
#endif

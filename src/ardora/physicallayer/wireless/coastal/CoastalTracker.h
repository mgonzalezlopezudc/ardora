// SPDX-License-Identifier: LGPL-3.0-or-later
#ifndef __ARDORA_COASTALTRACKER_H
#define __ARDORA_COASTALTRACKER_H

#include <cmath>
#include <stdexcept>

namespace inet {

/**
 * One receiver's causal phase tracker for a single peer. Observe frames in
 * arrival order. Only a completed detection supplies a slope for a later
 * frame. Positive radial speed means increasing separation.
 */
class CoastalTracker
{
  private:
    double previousEnd = -1;
    double predictedHz = 0;
    bool locked = false;

  public:
    double observe(double start, double radialMps, double duration, bool detected,
                   bool track = true, double carrierHz = 11520, double soundMps = 1500)
    {
        if (!(start >= 0 && start >= previousEnd && duration > 0 && std::isfinite(start + duration) &&
              std::abs(radialMps) < soundMps && soundMps >= 1400 && soundMps <= 1600 &&
              carrierHz >= 9440 && carrierHz <= 13600))
            throw std::invalid_argument("Invalid or overlapping coastal tracking interval");
        // The channel supplies actual phase rate. The estimator only knows
        // the slope from the preceding detection, for at most one second.
        double offsetHz = -carrierHz * radialMps / soundMps;
        double correction = track && locked && start - previousEnd <= 1 ? predictedHz : 0;
        previousEnd = start + duration;
        locked = detected;
        predictedHz = detected ? offsetHz : 0;
        if (!detected)
            return 0;
        double phase = std::acos(-1.0) * (offsetHz - correction) * duration;
        double amplitude = phase == 0 ? 1 : std::sin(phase) / phase;
        return amplitude * amplitude;
    }
};

} // namespace inet

#endif

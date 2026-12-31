// SPDX-License-Identifier: LGPL-3.0-or-later
#pragma once

#include <vector>
#include "ardora/physicallayer/wireless/janus/JanusBroadband.h"
#include "inet/physicallayer/wireless/common/contract/packetlevel/ITransmission.h"
#include "inet/physicallayer/wireless/common/signal/Arrival.h"

namespace inet::physicallayer {

struct JanusRayPoint {
    double emission; // Seconds after transmission start.
    double arrival; // Seconds after direct-path arrival start.
    double amplitude;
};

struct JanusSampleRay {
    simtime_t delay; // Relative to the direct-path arrival start.
    double scale;
    double amplitude; // Signed pressure relative to the direct path.
    std::vector<JanusRayPoint> points; // Empty selects the legacy affine path.
    JanusCurve frequencyGain; // Signed pressure gain versus emitted frequency in Hz.
    JanusCurve attenuation; // dB/km versus frequency; empty disables absorption.
    double pathLength = 0; // m
};

// The static broadband model specifies a real pressure response at each tone.
inline double janusRayGain(const JanusSampleRay& ray, double frequency)
{
    double gain = ray.amplitude;
    if (!ray.frequencyGain.empty())
        gain *= janusInterpolate(ray.frequencyGain, frequency);
    if (!ray.attenuation.empty())
        gain *= std::pow(10.0, -janusInterpolate(ray.attenuation, frequency) * ray.pathLength / 20000.0);
    return gain;
}

// Translate a path's observation window onto the dimensional direct-path
// timeline. Incompatible sample grids contribute incoherent path energies.
template<typename Integral>
inline double janusRayEnergy(const JanusSampleRay& ray, simtime_t start, simtime_t end,
        simtime_t directStart, simtime_t directEnd, double frequency, Integral integral)
{
    const auto first = std::max(start - ray.delay, directStart);
    const auto last = std::min(end - ray.delay, directEnd);
    if (last <= first)
        return 0;
    const double gain = janusRayGain(ray, frequency);
    return gain * gain * integral(first, last);
}

struct JanusSampleArrival : Arrival {
    const double scale;
    const simtime_t tail;
    const simtime_t channelTail;
    const std::vector<JanusSampleRay> rays;

    JanusSampleArrival(const ITransmission *tx, simtime_t delay, simtime_t duration,
            double scale, simtime_t tail, simtime_t channelTail, std::vector<JanusSampleRay> rays,
            const Coord& position, const Quaternion& orientation) :
        Arrival(delay, delay + duration + tail - tx->getDuration(), tx->getStartTime() + delay,
                tx->getStartTime() + delay + duration + tail, tx->getPreambleDuration() / scale,
                SIMTIME_ZERO, duration + tail - tx->getPreambleDuration() / scale,
                position, position, orientation, orientation), scale(scale), tail(tail),
        channelTail(channelTail), rays(std::move(rays)) {}
};

} // namespace inet::physicallayer

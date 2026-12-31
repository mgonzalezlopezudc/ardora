// SPDX-License-Identifier: LGPL-3.0-or-later
#pragma once

#include <vector>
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
};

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

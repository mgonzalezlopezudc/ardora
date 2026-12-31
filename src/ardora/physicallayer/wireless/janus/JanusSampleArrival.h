// SPDX-License-Identifier: LGPL-3.0-or-later
#pragma once

#include "inet/physicallayer/wireless/common/contract/packetlevel/ITransmission.h"
#include "inet/physicallayer/wireless/common/signal/Arrival.h"

namespace inet::physicallayer {

struct JanusSampleArrival : Arrival {
    const double scale;
    const simtime_t tail;

    JanusSampleArrival(const ITransmission *tx, simtime_t delay, simtime_t duration,
            double scale, simtime_t tail, const Coord& position, const Quaternion& orientation) :
        Arrival(delay, delay + duration + tail - tx->getDuration(), tx->getStartTime() + delay,
                tx->getStartTime() + delay + duration + tail, tx->getPreambleDuration() / scale,
                SIMTIME_ZERO, duration + tail - tx->getPreambleDuration() / scale,
                position, position, orientation, orientation), scale(scale), tail(tail) {}
};

} // namespace inet::physicallayer

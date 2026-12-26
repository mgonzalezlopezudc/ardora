// SPDX-License-Identifier: LGPL-3.0-or-later

#include "ardora/linklayer/acoustic/AcousticSlottedAlohaMac.h"

#include <cmath>

namespace inet {

Define_Module(AcousticSlottedAlohaMac);

void AcousticSlottedAlohaMac::initialize(int stage)
{
    AcousticSlottedMac::initialize(stage);
    if (stage == INITSTAGE_LOCAL) {
        probability = par("probability").doubleValue();
        if (!std::isfinite(probability) || probability < 0 || probability > 1)
            throw cRuntimeError("Invalid slotted acoustic access configuration");
    }
}

void AcousticSlottedAlohaMac::scheduleAccess()
{
    if (probability > 0)
        scheduleSlot(1, 0);
}

bool AcousticSlottedAlohaMac::transmitInSlot()
{
    return probability == 1 || uniform(0, 1) < probability;
}

} // namespace inet

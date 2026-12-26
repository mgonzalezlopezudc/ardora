// SPDX-License-Identifier: LGPL-3.0-or-later

#include "ardora/linklayer/acoustic/AcousticTdmaMac.h"

namespace inet {

Define_Module(AcousticTdmaMac);

void AcousticTdmaMac::initialize(int stage)
{
    AcousticSlottedMac::initialize(stage);
    if (stage == INITSTAGE_LOCAL) {
        slots = par("slotCount").intValue();
        slot = par("assignedSlot").intValue();
        if (slots <= 0 || slot < 0 || slot >= slots)
            throw cRuntimeError("Invalid slotted acoustic access configuration");
    }
}

void AcousticTdmaMac::scheduleAccess()
{
    scheduleSlot(slots, slot);
}

} // namespace inet

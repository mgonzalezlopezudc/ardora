// SPDX-License-Identifier: LGPL-3.0-or-later
#pragma once

#include "ardora/physicallayer/wireless/janus/JanusTransmitter.h"
#include "inet/physicallayer/wireless/common/contract/packetlevel/IRadio.h"
#include "inet/physicallayer/wireless/common/contract/packetlevel/IAntenna.h"
#include "inet/mobility/contract/IMobility.h"

// Test peer for malformed frames. Keep the production duration, analog model
// and propagation path, but bypass local packet admission at the injector.
class JanusRawTransmitter : public inet::physicallayer::JanusTransmitter
{
    const inet::physicallayer::ITransmission *createTransmission(const inet::physicallayer::IRadio *radio,
            const inet::Packet *packet, omnetpp::simtime_t startTime) const override
    {
        using namespace inet;
        using namespace inet::physicallayer;
        auto mobility = radio->getAntenna()->getMobility();
        std::unique_ptr<const ITransmissionAnalogModel> analog(getAnalogModel()->createAnalogModel(
            preambleDuration, SIMTIME_ZERO, dataDuration, Hz(NaN), Hz(NaN), W(NaN)));
        return createBaselineTransmission(radio, packet, startTime, mobility->getCurrentPosition(),
                mobility->getCurrentAngularPosition(), std::move(analog));
    }
};

Define_Module(JanusRawTransmitter);

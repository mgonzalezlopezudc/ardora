// SPDX-License-Identifier: LGPL-3.0-or-later
#pragma once

#include "ardora/physicallayer/wireless/janus/JanusTransmitter.h"
#include "inet/physicallayer/wireless/common/contract/packetlevel/IRadio.h"
#include "inet/physicallayer/wireless/common/contract/packetlevel/IAntenna.h"
#include "inet/mobility/contract/IMobility.h"
#include "inet/physicallayer/wireless/generic/GenericTransmission.h"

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
        // An intentionally truncated packet has no valid 176-chip codeword.
        // Inject the supplied bytes directly, bypassing the encoder as well.
        auto position = mobility->getCurrentPosition();
        auto orientation = mobility->getCurrentAngularPosition();
        return new GenericTransmission(radio, packet, startTime, startTime + preambleDuration + dataDuration,
            preambleDuration, SIMTIME_ZERO, dataDuration, position, position, orientation, orientation,
            nullptr, nullptr, nullptr, nullptr, analog.release());
    }
};

Define_Module(JanusRawTransmitter);

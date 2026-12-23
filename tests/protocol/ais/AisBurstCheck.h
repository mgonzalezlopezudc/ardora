// SPDX-License-Identifier: LGPL-3.0-or-later
#pragma once

#include "AisCheck.h"
#include "ardora/linklayer/ais/AisFrameCodec.h"
#include "inet/common/ModuleAccess.h"
#include "inet/physicallayer/wireless/common/contract/packetlevel/IRadio.h"
#include "inet/physicallayer/wireless/common/contract/packetlevel/IRadioMedium.h"
#include "inet/physicallayer/wireless/common/contract/packetlevel/ITransmission.h"

namespace inet::aistest {

// These fixtures use a zero-phase UTC grid. Compare transmitter times, before propagation.
class BinaryBurstCheck : public cListener
{
    cModule *station = nullptr;
    int functionId = -1;
    std::vector<std::pair<simtime_t, int>> allocations;
    std::vector<std::pair<simtime_t, simtime_t>> bursts;

    void receiveSignal(cComponent *source, simsignal_t, cObject *value, cObject *) override
    {
        const auto tx = check_and_cast<const physicallayer::ITransmission *>(value);
        auto medium = check_and_cast<physicallayer::IRadioMedium *>(source);
        const auto radio = dynamic_cast<const cModule *>(medium->getRadio(tx->getTransmitterRadioId()));
        if (findContainingNode(radio) != station)
            return;
        const auto report = ais::decodeAisFrame(*tx->getPacket());
        AIS_CHECK(report);
        const auto binary = dynamicPtrCast<const ais::AisBinaryBroadcast>(report);
        if (binary && (functionId < 0 || binary->getFi() == functionId)) {
            AIS_CHECK(binary->getMmsi() == 250000001);
            bursts.emplace_back(tx->getStartTime(), tx->getEndTime());
        }
    }

  public:
    void watch(cModule *sender, int fi = -1)
    {
        station = sender;
        functionId = fi;
        sender->getParentModule()->getSubmodule("radioMedium")->subscribe(physicallayer::IRadioMedium::signalAddedSignal, this);
    }

    void expect(simtime_t start, int span)
    {
        allocations.emplace_back(start, span);
    }

    void verify() const
    {
        AIS_CHECK(bursts.size() == allocations.size());
        for (size_t i = 0; i < bursts.size(); ++i) {
            const auto [start, end] = bursts[i];
            const auto [scheduled, span] = allocations[i];
            const auto slot = std::llround(scheduled.dbl() * 2250 / 60);
            const auto slotStart = SimTime(slot * 60.0 / 2250);
            // The rational slot period may round by one simulation tick.
            AIS_CHECK(std::abs((start - slotStart).raw()) <= 1);
            const auto boundary = SimTime((slot + span) * 60.0 / 2250);
            if (start != scheduled || end <= start || end > boundary)
                throw cRuntimeError("Message 8 RF interval %s to %s outside %d slots starting at %s and ending at %s",
                        start.str().c_str(), end.str().c_str(), span, scheduled.str().c_str(), boundary.str().c_str());
        }
    }
};

} // namespace inet::aistest

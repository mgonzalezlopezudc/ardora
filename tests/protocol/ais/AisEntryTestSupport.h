// SPDX-License-Identifier: LGPL-3.0-or-later
#pragma once

#include "AisTestSupport.h"
#include "inet/physicallayer/wireless/common/analogmodel/scalar/ScalarTransmissionAnalogModel.h"
#include "ardora/linklayer/ais/AisFrameCodec.h"
#include "inet/common/ModuleAccess.h"
#include "inet/physicallayer/wireless/common/contract/packetlevel/IRadio.h"
#include "inet/physicallayer/wireless/common/contract/packetlevel/IRadioMedium.h"
#include "inet/physicallayer/wireless/common/contract/packetlevel/ITransmission.h"

namespace inet::aistest {

class EntryProbe : public ObservationProbe
{
    physicallayer::IRadioMedium *medium = nullptr;

  protected:
    std::map<simtime_t, Ptr<const ais::AisMessage>> shipFrames;
    std::vector<simtime_t> shoreStarts;
    std::map<simtime_t, int> shipFrequencies;

    void initialize() override
    {
        ObservationProbe::initialize();
        medium = check_and_cast<physicallayer::IRadioMedium *>(getParentModule()->getSubmodule("radioMedium"));
        getParentModule()->getSubmodule("radioMedium")->subscribe(physicallayer::IRadioMedium::signalAddedSignal, this);
    }

    void receiveSignal(cComponent *source, simsignal_t signal, cObject *value, cObject *details) override
    {
        if (signal != physicallayer::IRadioMedium::signalAddedSignal) {
            ObservationProbe::receiveSignal(source, signal, value, details);
            return;
        }
        const auto tx = check_and_cast<const physicallayer::ITransmission *>(value);
        const auto radio = dynamic_cast<const cModule *>(medium->getRadio(tx->getTransmitterRadioId()));
        const auto node = findContainingNode(radio);
        if (node == getParentModule()->getSubmodule("ship")) {
            const auto analog = check_and_cast<const physicallayer::ScalarTransmissionAnalogModel *>(tx->getAnalogModel());
            shipFrequencies.emplace(tx->getStartTime(), analog->getCenterFrequency().get());
            const auto frame = ais::decodeAisFrame(*tx->getPacket());
            if (!frame || !shipFrames.emplace(tx->getStartTime(), frame).second)
                throw cRuntimeError("Undecodable or simultaneous ship transmissions");
        }
        else if (node == getParentModule()->getSubmodule("shore"))
            shoreStarts.push_back(tx->getStartTime());
        else
            throw cRuntimeError("Unexpected AIS transmitter");
    }

    Observation checkEntry(simtime_t watchFrom, simtime_t ready) const
    {
        const auto first = shipFrames.lower_bound(watchFrom);
        if (first == shipFrames.end() || first->first < ready)
            throw cRuntimeError("Missing or premature Class A radio start after %s", watchFrom.str().c_str());
        if (first->second->getMessageId() != 3 || first->second->getMmsi() != 244001001)
            throw cRuntimeError("First ship frame must be Message 3 from 244001001");
        const auto reports = select("ship", true, 0, 63);
        const auto entry = std::find_if(reports.begin(), reports.end(), [&](const auto& event) { return event.time >= watchFrom; });
        if (entry == reports.end() || entry->time != first->first || entry->report->getMessageId() != 3 ||
            entry->report->getMmsi() != 244001001)
            throw cRuntimeError("First ship radio start did not match its Message 3");
        return *entry;
    }
};

} // namespace inet::aistest

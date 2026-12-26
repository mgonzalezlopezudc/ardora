// SPDX-License-Identifier: LGPL-3.0-or-later
#pragma once

#include "../protocol/ProtocolCheck.h"

#include "inet/physicallayer/wireless/common/contract/packetlevel/IRadioMedium.h"
#include "inet/physicallayer/wireless/common/contract/packetlevel/IRadio.h"

using namespace inet;
using namespace inet::physicallayer;
using namespace inet::units::values;

class Probe : public cSimpleModule, public cListener
{
    const IRadioMedium *medium = nullptr;
    const IRadio *receiver = nullptr;
    const IRadio *transmitter = nullptr;
    unsigned transmissions = 0;
    unsigned deliveries = 0;

    void initialize() override
    {
        const auto network = getParentModule();
        medium = check_and_cast<const IRadioMedium *>(network->getSubmodule("radioMedium"));
        network->getSubmodule("radioMedium")->subscribe(IRadioMedium::signalAddedSignal, this);
        const auto port = network->getSubmodule("ship", 0)->getSubmodule("radio");
        receiver = check_and_cast<const IRadio *>(port->getSubmodule("receiver", 0));
        transmitter = check_and_cast<const IRadio *>(port->getSubmodule("transmitter"));
        network->getSubmodule("shore")->getSubmodule("reporting")->subscribe("reportReceived", this);
    }

    void receiveSignal(cComponent *source, simsignal_t signal, cObject *value, cObject *) override
    {
        if (signal != IRadioMedium::signalAddedSignal) {
            deliveries++;
            return;
        }
        const auto transmission = check_and_cast<const ITransmission *>(value);
        if (transmission->getTransmitterRadioId() != transmitter->getId())
            return;
        PROTOCOL_CHECK(std::isnan(medium->getMediumLimitCache()->getMaxInterferenceRange().get()));
        const auto arrival = medium->getArrival(receiver, transmission);
        PROTOCOL_CHECK(arrival && transmission->getStartPosition() == arrival->getStartPosition());
        const auto pathLoss = medium->getPathLoss()->computeReceptionPathLoss(receiver, transmission, arrival);
        PROTOCOL_CHECK(pathLoss->computePathLoss(Hz(162e6)) == 1);
        transmissions++;
    }

    using cListener::finish;

    void finish() override
    {
        PROTOCOL_CHECK(transmissions > 0 && deliveries > 0);
        EV << "Reception path checks passed\n";
    }

  public:
    ~Probe() override { unsubscribeAll(); }
};

Define_Module(Probe);

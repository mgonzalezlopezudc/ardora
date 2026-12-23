// SPDX-License-Identifier: LGPL-3.0-or-later
#pragma once

#include "ardora/applications/dtn/BundleRequest_m.h"

// Observe the registered endpoint gate independently of the BPA's counters.
class BundleDeliveryProbe : public omnetpp::cSimpleModule
{
    int deliveries = 0;

    void handleMessage(omnetpp::cMessage *msg) override
    {
        if (const auto delivery = dynamic_cast<const inet::dtn::BundleDelivery *>(msg)) {
            if (++deliveries > 1 || delivery->getAduArraySize() != 1 || delivery->getAdu(0) != 0xaa ||
                std::string(delivery->getSource()) != "dtn://sensor/")
                throw omnetpp::cRuntimeError("Wrong or repeated application delivery");
        }
        send(msg, "out");
    }

    void finish() override
    {
        if (deliveries != par("expected").intValue())
            throw omnetpp::cRuntimeError("Expected %d application deliveries, got %d", int(par("expected")), deliveries);
    }
};

Define_Module(BundleDeliveryProbe);

// SPDX-License-Identifier: LGPL-3.0-or-later
#pragma once

#include <optional>
#include <omnetpp.h>

namespace inet::test {

// Before interruption the expected wake must be pending. After interruption
// the MAC must own no scheduled self-message, even one due after restart.
// In-flight messages from other modules can legitimately still arrive.
inline void checkMacTimers(const omnetpp::cModule *mac, std::optional<omnetpp::simtime_t> expected)
{
    const auto events = mac->getSimulation()->getFES();
    for (int i = 0; i < events->getLength(); ++i) {
        const auto msg = dynamic_cast<const omnetpp::cMessage *>(events->get(i));
        if (msg && msg->isSelfMessage() && msg->getArrivalModuleId() == mac->getId()) {
            if (!expected)
                throw omnetpp::cRuntimeError("MAC timer %s survived stop at %s", msg->getName(), mac->getFullPath().c_str());
            if (msg->getArrivalTime() == *expected)
                return;
        }
    }
    if (expected)
        throw omnetpp::cRuntimeError("Missing MAC wake at %s for %s", expected->str().c_str(), mac->getFullPath().c_str());
}

} // namespace inet::test

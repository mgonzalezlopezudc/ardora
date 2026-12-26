// SPDX-License-Identifier: LGPL-3.0-or-later

#ifndef __INET_COOPERATIVEFLEET_H
#define __INET_COOPERATIVEFLEET_H

#include <algorithm>
#include <vector>

#include "inet/common/ModuleAccess.h"
#include "inet/networklayer/common/L3AddressResolver.h"
#include "inet/power/contract/IEpEnergyStorage.h"

namespace inet {

inline double fleetResidualEnergy(power::IEpEnergyStorage *storage)
{
    // SimpleEpEnergyStorage updates the charge inside this getter. If depleted,
    // the battery must be the current module when it initiates a node crash.
    cContextSwitcher context(check_and_cast<cModule *>(storage));
    return storage->getResidualEnergyCapacity().get();
}

inline simtime_t nextFleetRound(simtime_t epoch, simtime_t period, simtime_t now)
{
    if (now <= epoch)
        return epoch;
    const auto elapsed = (now - epoch).raw();
    return epoch + period * (elapsed / period.raw() + (elapsed % period.raw() != 0));
}

inline int resolveFleetRoster(cModule *app, std::vector<L3Address>& roster, const char *invalidAddress, const char *missingNode)
{
    roster.clear();
    for (const auto& name : cStringTokenizer(app->par("roster").stringValue()).asVector()) {
        auto address = L3AddressResolver().resolve(name.c_str());
        if (address.isUnspecified() || std::find(roster.begin(), roster.end(), address) != roster.end())
            throw cRuntimeError("%s", invalidAddress);
        roster.push_back(address);
    }
    auto ownAddress = L3AddressResolver().addressOf(getContainingNode(app));
    auto own = std::find(roster.begin(), roster.end(), ownAddress);
    if (own == roster.end())
        throw cRuntimeError("%s", missingNode);
    return own - roster.begin();
}

} // namespace inet

#endif

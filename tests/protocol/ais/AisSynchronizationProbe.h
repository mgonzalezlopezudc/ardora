// SPDX-License-Identifier: LGPL-3.0-or-later
#pragma once

#include "AisCheck.h"
#include "AisTestSupport.h"

namespace inet::aistest {

class SynchronizationProbe : public ObservationProbe
{
  protected:
    void verifyClock(const std::vector<Observation>& clocks, simtime_t start, simtime_t end, int state, uint32_t source) const
    {
        const auto reports = select("ship", true, 1, 3);
        unsigned checked = 0;
        for (const auto& event : reports) {
            if (event.time <= start || event.time >= end)
                continue;
            const auto payload = dynamicPtrCast<const ais::AisClassAPositionReport>(event.report);
            if (!payload || (payload->getCommunicationState() >> 17) != unsigned(state))
                throw cRuntimeError("Expected sync state %d at %s, actual %u", state, event.time.str().c_str(),
                    payload ? payload->getCommunicationState() >> 17 : 99);
            if (source != 0) {
                const auto clock = std::find_if(clocks.rbegin(), clocks.rend(), [&](const auto& observation) {
                    return observation.time < event.time && observation.report->getMmsi() == source;
                });
                AIS_CHECK(clock != clocks.rend());
                const auto elapsedSlots = (event.time - clock->frameStart).dbl() * 37.5;
                AIS_CHECK(std::abs(elapsedSlots - std::round(elapsedSlots)) < 0.0001);
            }
            checked++;
        }
        if (!checked)
            throw cRuntimeError("No report between %s and %s", start.str().c_str(), end.str().c_str());
    }
};

} // namespace inet::aistest

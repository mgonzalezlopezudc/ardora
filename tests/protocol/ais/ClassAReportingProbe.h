// SPDX-License-Identifier: LGPL-3.0-or-later
#pragma once

#include <algorithm>
#include "AisCheck.h"
#include "AisEntryTestSupport.h"

namespace inet::aistest {

class ClassAReportingProbe : public EntryProbe
{
  protected:
    int verifySustainedReporting(int minutes) const
    {
        using namespace inet::ais;
        constexpr int64_t frameSlots = 2250;
        const int64_t limit = minutes * frameSlots;
        const int64_t interval = par("fast").boolValue() ? 75 : 375;
        const int64_t radius = interval / 10;
        // Entry is deterministic in this fixture. Table 16 anchors all
        // subsequent selection intervals to the first actual ship slot.
        const auto origin = std::llround(shipFrames.begin()->first.dbl() * 37.5);
        const auto firstBand = shipFrequencies.at(shipFrames.begin()->first);
        AIS_CHECK(firstBand == 161975000 || firstBand == 162025000);
        const auto received = select("shore", false, 1, 3);
        size_t receipt = 0;

        // A later Message 20 can displace an advertised renewal. Use only
        // reservations that the ship actually received, on their own band.
        std::map<std::pair<int, int64_t>, simtime_t> reserved;
        for (const auto& event : select("ship", false, 20, 20)) {
            const auto report = CHK(dynamicPtrCast<const AisDataLinkManagement>(event.report));
            const auto start = std::llround(event.frameStart.dbl() * 37.5);
            for (size_t i = 0; i < report->getReservationsArraySize(); ++i) {
                const auto& block = report->getReservations(i);
                const auto step = block.increment ? block.increment : frameSlots;
                const auto end = start + block.timeoutMinutes * frameSlots;
                for (auto slot = start + block.offset; slot < end; slot += step)
                    for (unsigned j = 0; j < block.slotCount; ++j)
                        reserved.emplace(std::make_pair(event.frequency, slot + j), event.time);
            }
        }

        struct Reservation {
            simtime_t announced;
            int64_t slot;
            int timeout;
        };
        std::map<int64_t, Reservation> reservations;
        int displaced = 0;
        int voyageReports = 0;
        int64_t nominal = origin;
        int frequency = firstBand;
        for (const auto& [time, frame] : shipFrames) {
            if (frame->getMessageId() == 5)
                ++voyageReports;
            if (frame->getMessageId() < 1 || frame->getMessageId() > 3)
                continue;
            const auto slot = std::llround(time.dbl() * 37.5);
            const auto report = CHK(dynamicPtrCast<const AisClassAPositionReport>(frame));
            const bool entry = nominal < origin + frameSlots;
            if (std::abs(slot - nominal) > radius || shipFrequencies.at(time) != frequency)
                throw cRuntimeError("Expected Class A position at %lld +/- %lld slots on %d Hz, got %lld on %d Hz",
                    (long long)nominal, (long long)radius, frequency, slot, shipFrequencies.at(time));
            AIS_CHECK(std::abs((time - SimTime(2 * slot) / 75).raw()) <= 1);
            AIS_CHECK(!reserved.count({frequency, slot}));
            if (report->getMessageId() != (entry ? 3 : 1) || report->getMmsi() != 244001001)
                throw cRuntimeError("Unexpected Message %d from %u at %s", report->getMessageId(), report->getMmsi(), time.str().c_str());
            const auto state = report->getCommunicationState();
            const int timeout = (state >> 14) & 7;
            if (!entry) {
                // Table 19 uses the slot within the current minute for even, positive timeouts.
                if (timeout == 2 || timeout == 4 || timeout == 6)
                    AIS_CHECK((state & 0x3fff) == slot % frameSlots);
                const auto& previous = reservations.at(nominal);
                if (previous.slot != slot) {
                    ++displaced;
                    const auto block = reserved.find({frequency, previous.slot});
                    AIS_CHECK(block != reserved.end() && block->second > previous.announced && block->second < time);
                }
                if (previous.timeout > 0 && previous.slot == slot)
                    AIS_CHECK(timeout == previous.timeout - 1);
                else
                    AIS_CHECK(timeout >= 3 && timeout <= 7);
            }
            // Kept entry slots and positive timeouts recur in one frame.
            // A zero timeout carries the new relative slot offset.
            const auto target = slot + (entry || timeout ? frameSlots : state & 0x3fff);
            if (std::abs(target - nominal - frameSlots) > radius)
                throw cRuntimeError("Slot %lld announced %lld outside the Class A selection interval %lld +/- %lld",
                    slot, target, (long long)(nominal + frameSlots), (long long)radius);
            reservations.emplace(nominal + frameSlots, Reservation{time, target, entry ? 0 : timeout});

            // Both shore receivers sleep during a shore transmission.
            if (!std::binary_search(shoreStarts.begin(), shoreStarts.end(), time)) {
                if (receipt == received.size() || received[receipt].frameStart < time ||
                    received[receipt].frameStart >= time + SimTime(1, SIMTIME_MS))
                    throw cRuntimeError("Missing or mistimed Class A shore receipt for slot %lld", slot);
                const auto& event = received[receipt++];
                const auto peer = CHK(dynamicPtrCast<const AisClassAPositionReport>(event.report));
                AIS_CHECK(event.frequency == frequency && peer->getMmsi() == report->getMmsi());
                AIS_CHECK(peer->getMessageId() == report->getMessageId() && peer->getCommunicationState() == state);
            }
            frequency = frequency == 161975000 ? 162025000 : 161975000;
            nominal += interval;
        }
        // The last window may straddle the stop time.
        AIS_CHECK(nominal + radius >= limit && reservations.at(nominal).slot >= limit);
        AIS_CHECK(receipt == received.size());
        // Static traffic must still get its six-minute opportunities.
        AIS_CHECK(voyageReports == minutes / 6 - 1);
        return displaced;
    }
};

} // namespace inet::aistest

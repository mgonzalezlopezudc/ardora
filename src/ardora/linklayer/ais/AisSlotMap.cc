// SPDX-License-Identifier: LGPL-3.0-or-later

#include "ardora/linklayer/ais/AisSlotMap.h"

#include <algorithm>
#include <cmath>
#include <limits>

#include "ardora/linklayer/ais/AisFrameCodec.h"

namespace inet::ais {

void AisSlotMap::recordReception(int frequency, int64_t first, int span, bool decoded, double rssiWatts, double backgroundWatts)
{
    // M.1371-6 A2-3.1.6 uses a strict threshold. A missing noise estimate
    // provides no evidence of a garbled slot.
    static const double threshold = std::pow(10.0, 16.0 / 10);
    if (!decoded && !(backgroundWatts > 0 && rssiWatts > backgroundWatts * threshold))
        return;
    // Keep one frame of observations even when silent mode stops the access planner.
    while (!receptions.empty() && receptions.begin()->first.first <= first - AIS_SLOTS_PER_FRAME)
        receptions.erase(receptions.begin());
    for (int i = 0; i < span; ++i) {
        auto& reception = receptions[{first + i, frequency}];
        if (decoded || reception != Reception::DECODED)
            reception = decoded ? Reception::DECODED : Reception::GARBLED;
    }
}

AisSlotMap::Reception AisSlotMap::getReception(int frequency, int64_t slot) const
{
    const auto entry = receptions.find({slot, frequency});
    return entry == receptions.end() ? Reception::NONE : entry->second;
}

const AisSlotMap::Allocations *AisSlotMap::find(int frequency, int64_t slot) const
{
    const auto entry = slots.find({slot, frequency});
    return entry == slots.end() ? nullptr : &entry->second;
}

int AisSlotMap::countOccupied(int frequencyA, int frequencyB, int64_t first, int64_t end) const
{
    int count = 0;
    for (auto it = slots.lower_bound({first, std::numeric_limits<int>::min()});
         it != slots.end() && it->first.first < end; ++it) {
        count += it->first.second == frequencyA;
        count += it->first.second == frequencyB;
    }
    return count;
}

bool AisSlotMap::hasShoreReservation(int frequency, int64_t first, int count) const
{
    for (int i = 0; i < count; ++i) {
        const auto *allocations = find(frequency, first + i);
        if (allocations && std::any_of(allocations->begin(), allocations->end(),
                [](const auto& allocation) { return allocation.shore; }))
            return true;
    }
    return false;
}

void AisSlotMap::addAllocation(const Key& key, const Allocation& allocation)
{
    auto& allocations = slots[key];
    const auto existing = std::find_if(allocations.begin(), allocations.end(), [&](const auto& entry) {
            return entry.mmsi == allocation.mmsi && entry.shore == allocation.shore &&
                entry.recurring == allocation.recurring && entry.fatdma == allocation.fatdma;
        });
    if (existing == allocations.end())
        allocations.push_back(allocation);
    else if (allocation.timeoutZeroTarget)
        existing->timeoutZeroTarget = true;
}

void AisSlotMap::reserve(int frequency, int64_t first, int count, uint32_t mmsi, bool shore, bool recurring, bool fatdma)
{
    for (int i = 0; i < count; ++i)
        addAllocation({first + i, frequency}, {mmsi, shore, recurring, false, fatdma});
}

void AisSlotMap::updateSotdma(int frequency, int64_t currentSlot, uint32_t mmsi, unsigned timeout, unsigned submessage)
{
    for (unsigned frame = 1; frame <= 3; ++frame) {
        const Key key{currentSlot + frame * AIS_SLOTS_PER_FRAME, frequency};
        if (frame <= timeout)
            addAllocation(key, {mmsi, false, true});
        else if (const auto entry = slots.find(key); entry != slots.end()) {
            auto& allocations = entry->second;
            const auto allocation = std::find_if(allocations.begin(), allocations.end(), [&](const auto& candidate) {
                return candidate.mmsi == mmsi && candidate.recurring;
            });
            if (allocation != allocations.end())
                allocations.erase(allocation);
            if (allocations.empty())
                slots.erase(entry);
        }
    }
    if (timeout == 0 && submessage != 0)
        addAllocation({currentSlot + submessage, frequency}, {mmsi, false, false, true});
}

void AisSlotMap::expireBefore(int64_t slot)
{
    while (!slots.empty() && slots.begin()->first.first < slot)
        slots.erase(slots.begin());
}

void AisSlotMap::shift(int64_t offset)
{
    if (offset == 0)
        return;
    decltype(slots) shifted;
    for (auto& entry : slots)
        shifted.emplace(Key{entry.first.first + offset, entry.first.second}, std::move(entry.second));
    slots.swap(shifted);
    decltype(receptions) shiftedReceptions;
    for (const auto& entry : receptions)
        shiftedReceptions.emplace(Key{entry.first.first + offset, entry.first.second}, entry.second);
    receptions.swap(shiftedReceptions);
}

} // namespace inet::ais

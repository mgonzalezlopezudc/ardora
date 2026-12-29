// SPDX-License-Identifier: LGPL-3.0-or-later

#include "ardora/linklayer/ais/AisMac.h"

#include "ardora/applications/ais/AisReporting.h"

namespace inet::ais {

bool AisMac::conflictsWithBroadcastReservation(int channel, int64_t slot, int span) const
{
    if (!broadcastReservation)
        return false;
    const auto& reservation = *broadcastReservation;
    const auto end = reservation.slot + reservation.span;
    if (atSlot(end) <= simTime())
        return false;
    if (reservation.frequency == frequencies[channel])
        return slot < end && reservation.slot < slot + span;
    return reservation.frequency == frequencies[1 - channel] &&
        slot <= end && reservation.slot <= slot + span;
}

bool AisMac::ownsBroadcastReservation(int channel, int64_t slot, int span) const
{
    return broadcastReservation && applicationSocket && broadcastReservation->socket == applicationSocket &&
        !applicationRequests.empty() && broadcastReservation->requestId == applicationRequests.front().id &&
        broadcastReservation->frequency == frequencies[channel] && broadcastReservation->slot == slot &&
        broadcastReservation->span == span;
}

bool AisMac::hasOwnReservation(int channel, int64_t slot, int span, bool useOwnBroadcast) const
{
    if (!useOwnBroadcast && conflictsWithBroadcastReservation(channel, slot, span))
        return true;
    for (int band = 0; band < 2; ++band) {
        const auto first = band == channel ? slot : slot - 1;
        const auto last = band == channel ? slot + span - 1 : slot + span;
        const auto between = [first, last](int64_t reserved) { return first <= reserved && reserved <= last; };
        const auto own = ownSlots[band].lower_bound(first);
        const auto retiring = retiringSlots[band].lower_bound(first);
        if ((own != ownSlots[band].end() && own->first <= last) ||
            (retiring != retiringSlots[band].end() && *retiring <= last) || between(announcedSlots[band]))
            return true;
        if (positionMigration && between(positionMigration->next[band].slot))
            return true;
        if (announcedStaticSlot >= 0 && announcedStaticChannel == band &&
            (between(announcedStaticSlot) || (profile == CLASS_A && between(announcedStaticSlot + 1))))
            return true;
        if (assigned && assignedSlotIncrement > 0 && positionChannel == band && firstAssignedSlot >= 0) {
            const auto displacement = std::max(int64_t(0), first - firstAssignedSlot);
            const auto increment = int64_t(assignedSlotIncrement);
            const auto next = firstAssignedSlot + ((displacement + increment - 1) / increment) * increment;
            if (next <= last)
                return true;
        }
    }
    return false;
}

bool AisMac::hasEquipmentCommitment(simtime_t start, simtime_t end) const
{
    if (!isUp() || start >= end)
        return false;
    if (simTime() < busyUntil && simTime() < end && start < busyUntil)
        return true;
    if (scheduler->isScheduled() && scheduler->getKind() != PLAN) {
        const auto first = scheduler->getArrivalTime();
        if (first < end && start < atSlot(pendingSlot + pendingSpan))
            return true;
    }

    for (const auto& job : serviceTransmissions)
        if (!job.waitingForAck && !job.waitingForAccessRetry &&
            serviceTime(job) < end && start < atSlot(job.slot + job.span))
            return true;
    const auto first = slotAt(start);
    const auto last = slotAt(end - SimTime::fromRaw(1));
    const auto between = [first, last](int64_t slot) { return first <= slot && slot <= last; };
    if (broadcastReservation && first < broadcastReservation->slot + broadcastReservation->span && broadcastReservation->slot <= last)
        return true;
    if (announcedStaticSlot >= 0 && first < announcedStaticSlot + (profile == CLASS_A ? 2 : 1) && announcedStaticSlot <= last)
        return true;
    for (int band = 0; band < 2; band++) {
        const auto own = ownSlots[band].lower_bound(first);
        const auto retiring = retiringSlots[band].lower_bound(first);
        if ((own != ownSlots[band].end() && own->first <= last) ||
            (retiring != retiringSlots[band].end() && *retiring <= last) || between(announcedSlots[band]) ||
            (positionMigration && between(positionMigration->next[band].slot)))
            return true;
    }
    if (assigned && assignedSlotIncrement > 0 && firstAssignedSlot >= 0) {
        const auto displacement = std::max(int64_t(0), first - firstAssignedSlot);
        const auto increment = int64_t(assignedSlotIncrement);
        return between(firstAssignedSlot + ((displacement + increment - 1) / increment) * increment);
    }
    return false;
}

bool AisMac::hasNearbyEquipmentBase(uint32_t mmsi) const
{
    const auto peer = peers.find(mmsi);
    if (peer == peers.end() || !peer->second.base || reporting == nullptr)
        return false;
    const auto own = reporting->getMotion();
    return distanceNm(own.longitude, own.latitude, peer->second.baseLongitude, peer->second.baseLatitude) <= 120;
}

AisMac::EquipmentSlotState AisMac::getEquipmentSlotState(int channel, simtime_t start, simtime_t end) const
{
    const auto own = reporting == nullptr ? AisStationMotion{} : reporting->getMotion();
    const auto frequency = frequencies.at(channel);
    auto state = EquipmentSlotState::FREE;
    const auto first = slotAt(start);
    const auto last = slotAt(end - SimTime::fromRaw(1));
    const auto distance = [&](uint32_t mmsi) {
        const auto peer = peers.find(mmsi);
        return peer == peers.end() ? INFINITY :
            distanceNm(own.longitude, own.latitude, peer->second.longitude, peer->second.latitude);
    };

    for (auto slot = first; slot <= last; slot++) {
        if (baseTimeoutZeroTargets.count({frequency, slot}))
            return EquipmentSlotState::UNAVAILABLE;
        if (const auto allocations = slots.find(frequency, slot)) {
            for (const auto& allocation : *allocations) {
                const auto range = distance(allocation.mmsi);
                const auto reused = reusedUntil.find(allocation.mmsi);
                // M.2092-2 A3-4.3.6 and M.1371-5 A2-4.4.1.
                if (allocation.timeoutZeroTarget || !std::isfinite(range) ||
                    (allocation.shore && range <= 120) || (reused != reusedUntil.end() && reused->second > slot))
                    return EquipmentSlotState::UNAVAILABLE;
                state = EquipmentSlotState::AVAILABLE;
            }
        }
        for (const auto& block : observedEquipmentBlocks) {
            if (block.frequency != frequency || slot < block.first || slot >= block.expiry + block.span - 1)
                continue;
            const auto displacement = slot - block.first;
            const auto blockStart = slot - displacement % block.step;
            if (blockStart < block.expiry && slot - blockStart < block.span) {
                const auto range = distance(block.mmsi);
                if (!std::isfinite(range) || range <= 120)
                    return EquipmentSlotState::UNAVAILABLE;
                state = EquipmentSlotState::AVAILABLE;
            }
        }
    }
    return state;
}

bool AisMac::AdvertisedBlock::startsAt(int64_t slot) const
{
    return start <= slot && slot <= last - (span - 1) && (slot - start) % period == 0;
}

bool AisMac::AdvertisedBlock::overlaps(int64_t first, int64_t end, std::optional<int64_t> exempt) const
{
    const auto offset = std::max(int64_t(0), first - (span - 1) - start);
    auto occurrence = start + (offset + period - 1) / period * period;
    if (exempt == occurrence)
        occurrence += period;
    return occurrence < end && occurrence <= last - (span - 1);
}

bool AisMac::hasShoreReservation(int channel, int64_t slot, int span) const
{
    for (const auto& block : advertisedBlocks) {
        if (block.frequency == frequencies[channel] && block.overlaps(slot, slot + span))
            return true;
        if (span > 1 && block.frequency == frequencies[1 - channel] && block.overlaps(slot - 1, slot + span + 1))
            return true;
    }
    for (const auto& block : shoreReservations[channel]) {
        const auto period = block.increment == 0 ? AIS_SLOTS_PER_FRAME : int(block.increment);
        for (auto current = slot; current < slot + span; ++current)
            for (unsigned int i = 0; i < block.slotCount; ++i)
                if (frameSlot(current - i) % period == int(block.offset) % period)
                    return true;
    }
    return false;
}

void AisMac::rememberShoreAdvertisement(const AisDataLinkManagement& advertisement, int channel, int64_t slot)
{
    advertisedBlocks.erase(std::remove_if(advertisedBlocks.begin(), advertisedBlocks.end(), [&](const auto& block) {
        return block.last < slot;
    }), advertisedBlocks.end());
    for (size_t i = 0; i < advertisement.getReservationsArraySize(); ++i) {
        const auto& entry = advertisement.getReservations(i);
        const auto start = slot + entry.offset;
        const auto period = entry.increment == 0 ? AIS_SLOTS_PER_FRAME : int(entry.increment);
        const auto end = slot + entry.timeoutMinutes * AIS_SLOTS_PER_FRAME;
        if (start < end && entry.slotCount != 0) {
            const auto last = start + (end - 1 - start) / period * period + entry.slotCount - 1;
            const bool configured = i >= 2;
            advertisedBlocks.push_back({frequencies[channel], start, last, period, int(entry.slotCount), configured,
                configured && sentFirstPosition});
        }
    }
}

} // namespace inet::ais

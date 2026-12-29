// SPDX-License-Identifier: LGPL-3.0-or-later

#include "ardora/linklayer/ais/AisMac.h"

#include "ardora/applications/ais/AisReporting.h"
#include "ardora/linklayer/ais/AisUtc.h"

namespace inet::ais {

void AisMac::clearPositionMigration()
{
    positionMigrationRequested = false;
    positionMigration.reset();
    useMigratedReservations = false;
    if (drainingPositionReservations) {
        for (auto& releases : retiringSlots)
            releases.clear();
        drainingPositionReservations = false;
    }
}

AisMac::MigrationSlot AisMac::selectMigrationSlot(int channel, int64_t nominal, int64_t increment, int64_t first)
{
    // See Table 16. The same-channel increment is twice NI.
    const auto margin = increment / 20;
    first = std::max(first, nominal - margin);
    const auto last = nominal + margin;
    const auto frequency = frequencies[channel];
    for (auto it = ownSlots[channel].lower_bound(first); it != ownSlots[channel].end() && it->first <= last; ++it) {
        const auto other = ownSlots[1 - channel].lower_bound(it->first - 1);
        const auto otherTarget = positionMigration ? positionMigration->next[1 - channel].slot : -1;
        if (!slots.hasShoreReservation(frequency, it->first, 1) &&
            !conflictsWithBroadcastReservation(channel, it->first, 1) &&
            (other == ownSlots[1 - channel].end() || other->first > it->first + 1) &&
            (otherTarget < 0 || std::abs(it->first - otherTarget) > 1))
            return {nominal, it->first};
    }
    return {nominal, selectSlot(SelectionPurpose::FUTURE_RESERVATION, channel, first, last, 1, true)};
}

std::optional<AisMac::PositionMigration> AisMac::preparePositionMigration(bool& itdma, uint32_t& state)
{
    const auto channel = pendingChannel;
    const auto other = 1 - channel;
    const auto slot = pendingSlot;
    const auto allocation = ownSlots[channel].find(slot);
    auto migration = positionMigration;
    if (positionMigrationRequested) {
        auto nominal = pendingNominalSlot < 0 ? slot : pendingNominalSlot;
        if (allocation != ownSlots[channel].end())
            nominal = allocation->second.nominal;
        else if (slot == announcedSlots[channel]) {
            const auto recurrence = ownSlots[channel].find(slot + AIS_SLOTS_PER_FRAME);
            if (recurrence != ownSlots[channel].end())
                nominal = recurrence->second.nominal - AIS_SLOTS_PER_FRAME;
        }
        const auto increment = std::llround(positionInterval.dbl() * 2 * AIS_SLOTS_PER_FRAME / FRAME_SECONDS);
        migration = PositionMigration{increment, {}, {}};
        migration->start[channel] = nominal;
        migration->start[other] = nominal + (increment + 1) / 2;
        migration->next[channel] = {nominal, slot};
        migration->next[other] = selectMigrationSlot(other, migration->start[other], increment, slot + 2);
    }

    pendingNominalSlot = migration->next[channel].nominal;
    const auto nextNominal = pendingNominalSlot + migration->increment;
    auto& next = migration->next[channel];
    const auto age = pendingNominalSlot - migration->start[channel];
    if (age > 0 && age % AIS_SLOTS_PER_FRAME == 0)
        next = {};
    else
        next = selectMigrationSlot(channel, nextNominal, migration->increment, slot + 1);
    itdma = next.slot >= 0 && ownSlots[channel].count(next.slot) == 0;
    if (itdma)
        state = (uint32_t(synchronization) << 17) | ((next.slot - slot) << 4) | 1;
    else
        state = encodeSotdmaState(slot, allocation == ownSlots[channel].end() ? 1 : std::max(1, allocation->second.countdown));
    return migration;
}

void AisMac::commitPositionMigration(PositionMigration migration, bool itdma)
{
    if (positionMigrationRequested)
        for (auto& band : ownSlots)
            for (auto& [slot, allocation] : band)
                allocation.migrated = false;
    auto& allocations = ownSlots[pendingChannel];
    if (announcedSlots[pendingChannel] == pendingSlot)
        announcedSlots[pendingChannel] = -1;
    const auto allocation = allocations.find(pendingSlot);
    const int countdown = allocation == allocations.end() ? 0 : allocation->second.countdown;
    if (allocation != allocations.end())
        allocations.erase(allocation);
    // M.1371-6 Annex 2, Table 13 and §3.3.5.5.2. Both the ITDMA keep
    // flag and a positive SOTDMA timeout retain the current slot, even
    // when the old allocation expired. The increment is a separate promise.
    // A faster rate can narrow the selection interval past the old
    // anchor. At 30 s the increment can replace the same phase directly.
    // In either case honour the keep once with a final release.
    const bool replaced = std::abs(pendingSlot - pendingNominalSlot) > migration.increment / 20 ||
        (itdma && migration.increment == AIS_SLOTS_PER_FRAME &&
         migration.next[pendingChannel].slot != pendingSlot + AIS_SLOTS_PER_FRAME);
    allocations.insert_or_assign(pendingSlot + AIS_SLOTS_PER_FRAME,
        PositionAllocation{std::max(1, countdown) - 1, pendingNominalSlot + AIS_SLOTS_PER_FRAME, !replaced});
    if (itdma) {
        const auto next = migration.next[pendingChannel];
        allocations.insert_or_assign(next.slot, PositionAllocation{1, next.nominal, true});
        allocations.insert_or_assign(next.slot + AIS_SLOTS_PER_FRAME, PositionAllocation{0, next.nominal + AIS_SLOTS_PER_FRAME, true});
    }
    positionMigrationRequested = false;
    if (migration.next[0].nominal < 0 && migration.next[1].nominal < 0) {
        const auto now = pendingSlot;
        for (int band = 0; band < 2; ++band) {
            for (auto it = ownSlots[band].begin(); it != ownSlots[band].end(); ) {
                if (!it->second.migrated) {
                    if (it->first > now) {
                        retiringSlots[band].insert(it->first);
                        drainingPositionReservations = true;
                    }
                    it = ownSlots[band].erase(it);
                }
                else
                    ++it;
            }
        }
        positionMigration.reset();
        useMigratedReservations = true;
    }
    else
        positionMigration = migration;
}

uint32_t AisMac::makeCommunicationState(int64_t slot, int channel, bool itdma, CommunicationUpdate& update)
{
    const auto sync = uint32_t(synchronization) << 17;
    if (itdma) {
        const auto delay = std::llround(positionInterval.dbl() * 2 * AIS_SLOTS_PER_FRAME / FRAME_SECONDS);
        // M.1371-6 A2-3.3.5.3.2 and .4. Keep the occupied slot for
        // one frame, and announce only allocations within the entry phase.
        const bool keep = simTime() < entryUntil && positionInterval <= SimTime(30);
        const bool entry = profile == CLASS_A && keep;
        const auto radius = delay / 20;
        int64_t nominal = slot;
        if (entry && ownSlots[channel].empty() && pendingNominalSlot >= 0)
            nominal = pendingNominalSlot;
        if (entry && !ownSlots[channel].empty()) {
            // Table 16 derives NS from the first nominal slot, so a late
            // selection cannot move all subsequent selection intervals.
            const auto previous = ownSlots[channel].rbegin()->second.nominal - AIS_SLOTS_PER_FRAME;
            // A missed transmission can leave an older recurrence here.
            // Re-anchor instead of selecting a slot in the past.
            if (std::abs(slot - (previous + delay)) <= radius)
                nominal = previous + delay;
        }
        const int64_t next = nominal + delay;
        // Preserve the existing nine-slot search when it fits. If it
        // would drift outside the SI, use the whole nominal interval.
        const bool recenter = entry && slot + 8 > nominal + radius;
        const auto first = recenter ? next - radius : slot + delay;
        const auto last = recenter ? next + radius : slot + delay + 8;
        const auto candidate = (entry && next >= slotAt(entryUntil)) ? -1 :
            selectSlot(SelectionPurpose::FUTURE_RESERVATION, channel, first,
                entry ? std::min<int64_t>(last, slotAt(entryUntil) - 1) : last, 1);
        if (entry) {
            update.allocation.emplace(slot + AIS_SLOTS_PER_FRAME,
                PositionAllocation{intuniform(3, 7), nominal + AIS_SLOTS_PER_FRAME});
            if (candidate < 0)
                return sync | 1;
        }
        if (candidate < 0 || candidate - slot > 16383)
            return sync;
        update.announcedSlot = candidate;
        const auto offset = candidate - slot;
        if (keep && !entry)
            update.allocation.emplace(candidate + AIS_SLOTS_PER_FRAME,
                PositionAllocation{intuniform(3, 7), slot + delay + AIS_SLOTS_PER_FRAME});
        return sync | ((offset & 0x1FFF) << 4) | (offset >= 8192 ? 5 << 1 : 0) | keep;
    }
    if (profile == SHORE) {
        const auto parity = (slot / 125) % 2;
        return parity == 0 ? sync | (2 << 14) | frameSlot(slot) :
            sync | (3 << 14) | getReceivedStationCount();
    }
    const auto& allocations = ownSlots[channel];
    const auto allocation = allocations.find(slot);
    const auto nominal = allocation == allocations.end() ?
        (pendingNominalSlot < 0 ? slot : pendingNominalSlot) : allocation->second.nominal;
    auto countdown = assignedSlotFrames > 0 ? assignedSlotFrames :
        allocation == allocations.end() ? intuniform(3, 7) : allocation->second.countdown;
    if (allocation != allocations.end())
        update.removedSlot = slot;
    const auto fitsReport = [&](uint32_t state) {
        const auto payload = reporting->makeReport(1, pendingPart, state, false, false, false, lowPower, true);
        return fitsAisSlots(encodeAisFrame(payload)->getChunkLength(), 1, false);
    };
    if (countdown == 0) {
        const auto nextNominal = nominal + AIS_SLOTS_PER_FRAME;
        const auto margin = int64_t(positionInterval.dbl() * AIS_SLOTS_PER_FRAME / (10 * FRAME_SECONDS));
        // Successive renewals around the last actual slot can drift out of
        // the nominal selection interval and trigger an extra transmission.
        const auto recurrence = slot + AIS_SLOTS_PER_FRAME;
        const bool recenter = useMigratedReservations || (profile == CLASS_A && !assigned &&
            (recurrence < nextNominal - margin || recurrence + 8 > nextNominal + margin));
        const auto first = recenter ? nextNominal - margin : recurrence;
        const auto last = recenter ? nextNominal + margin : recurrence + 8;
        // The renewal offset changes both the FCS and bit stuffing. Draw
        // without replacement within the SI until the promised report fits.
        const auto fitsRenewal = [&](int64_t target) {
            return !useMigratedReservations || profile != CLASS_A || fitsReport(sync | (target - slot));
        };
        auto candidate = selectSlot(SelectionPurpose::FUTURE_RESERVATION, channel, first, last, 1,
            useMigratedReservations, fitsRenewal);
        // A busy recurrence and its immediate neighbors do not exhaust the
        // selection interval. Search the rest before releasing the slot.
        if (candidate < 0 && !useMigratedReservations && profile == CLASS_A && !assigned)
            candidate = selectSlot(SelectionPurpose::FUTURE_RESERVATION, channel,
                nextNominal - margin, nextNominal + margin, 1, false,
                [&](int64_t target) { return fitsReport(sync | (target - slot)); });
        if (candidate >= 0)
            update.allocation.emplace(candidate, PositionAllocation{intuniform(3, 7), nextNominal, false, true});
        return sync | (candidate < 0 ? 0 : candidate - slot);
    }
    // A zero timeout advertised only the offset. On first use the new
    // timeout is still private, so another value in the permitted range
    // can avoid excess stuffing. Never redraw an advertised countdown.
    if (useMigratedReservations && profile == CLASS_A && !assigned && allocation != allocations.end() &&
        allocation->second.firstUseAfterOffset && !fitsReport(encodeSotdmaState(slot, countdown))) {
        std::vector<int> alternatives;
        for (int timeout = 3; timeout <= 7; ++timeout)
            if (timeout != countdown && fitsReport(encodeSotdmaState(slot, timeout)))
                alternatives.push_back(timeout);
        if (!alternatives.empty())
            countdown = alternatives[intuniform(0, alternatives.size() - 1)];
    }
    if (assignedSlotIncrement == 0)
        update.allocation.emplace(slot + AIS_SLOTS_PER_FRAME, PositionAllocation{countdown - 1, nominal + AIS_SLOTS_PER_FRAME});
    return encodeSotdmaState(slot, countdown);
}

uint32_t AisMac::encodeSotdmaState(int64_t slot, int countdown) const
{
    uint32_t submessage = 0;
    if (countdown == 2 || countdown == 4 || countdown == 6)
        submessage = frameSlot(slot);
    else if (countdown >= 3)
        submessage = getReceivedStationCount();
    else if (directUtc) {
        const auto utc = aisUtc(par("utcEpoch").doubleValue() + simTime().dbl());
        submessage = (utc.tm_hour << 9) | (utc.tm_min << 2);
    }
    return (uint32_t(synchronization) << 17) | (countdown << 14) | submessage;
}

} // namespace inet::ais

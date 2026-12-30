// SPDX-License-Identifier: LGPL-3.0-or-later

#include "ardora/linklayer/ais/AisMac.h"

#include "ardora/applications/ais/AisReporting.h"
#include "ardora/linklayer/ais/AisClassACadence.h"
#include "ardora/linklayer/ais/AisClassBSoCadence.h"

namespace inet::ais {

int64_t AisMac::getFixedShoreSlot(int message, int channel, simtime_t now, simtime_t due) const
{
    const auto first = slotAt(std::max(due, now)) + 1;
    const int shoreSlot = par("shoreSlot").intValue();
    const auto cadence = message == 4 ? int(std::lround(positionInterval.dbl() * AIS_SLOTS_PER_FRAME / FRAME_SECONDS)) : 125;
    const auto phase = (message == 4 ? shoreSlot : shoreSlot + 4 + channel * 2) % cadence;
    return first + (phase - (first % cadence) + cadence) % cadence;
}

AisMac::ReportPlan AisMac::getReportPlan(simtime_t now, std::optional<simtime_t> position, std::optional<simtime_t> supplemental) const
{
    const auto currentSlot = slotAt(now);
    ReportPlan plan;
    plan.channel = positionChannel;
    auto due = position.value_or(nominalPosition);
    int positionBand = positionChannel;
    int64_t positionSlot = -1;
    int64_t positionNominal = -1;
    if (!position && positionMigration) {
        int64_t nextSlot = -1;
        for (int band = 0; band < 2; ++band) {
            const auto& next = positionMigration->next[band];
            const auto planned = next.slot < 0 ? next.nominal : next.slot;
            if (next.nominal >= 0 && (nextSlot < 0 || planned < nextSlot)) {
                nextSlot = planned;
                positionBand = band;
                positionSlot = next.slot;
                positionNominal = next.nominal;
            }
        }
        if (nextSlot >= 0)
            due = atSlot(nextSlot);
    }
    else if ((!position && positionMigrationRequested) ||
             (useMigratedReservations && !assigned && ownSlots[positionChannel].upper_bound(currentSlot) != ownSlots[positionChannel].end())) {
        for (int band = 0; band < 2; ++band) {
            const auto next = ownSlots[band].upper_bound(currentSlot);
            if (next != ownSlots[band].end() && (positionSlot < 0 || next->first < positionSlot)) {
                positionBand = band;
                positionSlot = next->first;
            }
            if (announcedSlots[band] > currentSlot && (positionSlot < 0 || announcedSlots[band] < positionSlot)) {
                positionBand = band;
                positionSlot = announcedSlots[band];
            }
        }
    }
    else if (!position && !assigned && (profile == CLASS_A ||
             (profile == CLASS_B_SO && positionInterval > SimTime(30))) &&
             announcedSlots[positionChannel] > currentSlot) {
        // Wake in time for the advertised ITDMA slot even if the intervening
        // report on the other channel was delayed within its selection window.
        due = atSlot(announcedSlots[positionChannel]);
    }
    // Wake before the reserved slot, even if a previous late selection
    // moved the nominal wake-up past it. Supplemental reports during a
    // turn can change positionChannel but cannot move the SOTDMA lease.
    // Include the last entry report when planning the first recurrence.
    // Opposite selection-window edges can differ by 20% of the interval.
    if (!position && positionSlot < 0 && !positionMigration && profile == CLASS_A &&
        !positionMigrationRequested && !useMigratedReservations &&
        assignedSlotIncrement == 0 && txMode == 0 &&
        (!assigned || positionInterval >= SimTime(6)) && positionInterval <= SimTime(30)) {
        for (int band = 0; band < 2; ++band) {
            const auto next = ownSlots[band].upper_bound(currentSlot);
            if (next != ownSlots[band].end() && atSlot(next->first) <= due + positionInterval / 5 + aisBitTime(AIS_BITS_PER_SLOT) &&
                (positionSlot < 0 || next->first < positionSlot)) {
                positionBand = band;
                positionSlot = next->first;
            }
        }
        // A shore reservation may have arrived after we announced a
        // renewal. Reopen this same selection interval before it elapses.
        if (!assigned && positionSlot >= 0 && slots.hasShoreReservation(frequencies[positionBand], positionSlot, 1))
            positionNominal = ownSlots[positionBand].at(positionSlot).nominal;
    }
    if (positionSlot >= 0)
        due = atSlot(positionSlot);
    if (!positionMigration && positionNominal >= 0)
        due = atSlot(positionNominal - int64_t(positionInterval.dbl() * AIS_SLOTS_PER_FRAME / (10 * FRAME_SECONDS)));
    plan.positionDue = due;
    if (profile == SHORE) {
        if (nextReservation < due &&
            getFixedShoreSlot(20, staticChannel, now, nextReservation) < getFixedShoreSlot(4, positionChannel, now, due)) {
            plan.message = 20;
            due = nextReservation;
            plan.channel = staticChannel;
        }
        if (!commands.empty() && commands.front().due <= due) {
            due = commands.front().due;
            plan.command = commands.front().payload;
            plan.channel = getCommandChannel(commands.front());
            plan.message = plan.command->getMessageId();
        }
        if (plan.message == 0)
            plan.message = 4;
    }
    else if (profile == CLASS_A && nominalManufacturer < std::min(nominalStatic, due)) {
        due = nominalManufacturer;
        plan.message = 24;
        plan.part = 1;
        plan.channel = staticChannel;
    }
    else if (profile == CLASS_A && changingCourse && (supplemental || supplementalRemaining > 0) &&
             supplemental.value_or(supplementalPosition) < due) {
        due = supplemental.value_or(supplementalPosition);
        plan.message = 3;
    }
    else if (partBPending && partBDeadline >= now && partBDue <= due) {
        due = partBDue;
        plan.message = 24;
        plan.part = 1;
        plan.channel = staticChannel;
    }
    else if (partBUpdatePending && (!isCarrierSense() || sentFirstPosition)) {
        due = now;
        plan.message = 24;
        plan.part = 1;
        plan.channel = staticChannel;
        plan.update = true;
    }
    // A two-slot voyage report cannot preempt a reserved position.
    // Leave room for four candidate starts and the switching guard.
    else if ((!isCarrierSense() || sentFirstPosition) && nominalStatic < due &&
             !(profile == CLASS_A && positionSlot >= 0 && announcedStaticSlot <= currentSlot &&
               positionSlot <= slotAt(std::max(now, nominalStatic)) + 6)) {
        due = nominalStatic;
        plan.message = profile == CLASS_A ? 5 : 24;
        plan.channel = staticChannel;
        if (announcedStaticSlot >= currentSlot + 1) {
            due = atSlot(announcedStaticSlot) - aisBitTime(AIS_BITS_PER_SLOT);
            plan.channel = announcedStaticChannel;
        }
    }
    else {
        plan.message = profile == CLASS_A ? 1 : 18;
        plan.channel = positionBand;
        plan.positionSlot = positionSlot;
        plan.positionNominal = positionNominal;
    }

    int64_t retiring = -1;
    if ((assigned && assignedSlotIncrement != 0 && txMode == 0) || drainingPositionReservations) {
        for (int channel = 0; channel < 2; ++channel) {
            const auto& releases = retiringSlots[channel];
            const auto next = releases.lower_bound(currentSlot + 1);
            if (next != releases.end() && atSlot(*next) <= due && (!assigned || *next != firstAssignedSlot)) {
                retiring = *next;
                due = atSlot(retiring);
                plan.channel = channel;
                plan.message = profile == CLASS_A ? 1 : 18;
                plan.part = 0;
                plan.update = false;
                plan.retirement = true;
            }
        }
    }
    else if (positionMigration) {
        for (int band = 0; band < 2; ++band) {
            const auto next = ownSlots[band].upper_bound(currentSlot);
            const auto target = positionMigration->next[band];
            const auto otherSlot = positionMigration->next[1 - band].slot;
            if (next == ownSlots[band].end())
                continue;
            // One channel can finish before the other. Release an obsolete
            // keep in that gap before the last migration report passes it.
            const bool obsolete = target.nominal < 0 ? !next->second.migrated :
                next->first < (target.slot < 0 ? target.nominal - positionMigration->increment / 20 : target.slot);
            if (obsolete && (otherSlot < 0 || std::abs(next->first - otherSlot) > 1)) {
                if (plan.message == 5 && announcedStaticSlot <= currentSlot) {
                    // End random access before the next retirement. If
                    // there is no room, send the retirement first.
                    plan.positionDue = std::min(plan.positionDue, atSlot(next->first));
                    if (next->first > slotAt(std::max(now, due)) + 6)
                        continue;
                }
                else if (atSlot(next->first) >= due)
                    continue;
                retiring = next->first;
                due = atSlot(retiring);
                plan.channel = band;
                plan.message = profile == CLASS_A ? 1 : 18;
                plan.part = 0;
                plan.update = false;
                plan.retirement = true;
                plan.positionSlot = -1;
                plan.positionNominal = -1;
            }
        }
    }
    if (txMode != 0)
        plan.channel = txMode - 1;
    plan.retiring = retiring;
    plan.due = due;
    plan.offset = isCarrierSense() ? std::min(plan.message == 18 ? positionInterval / 6 : SimTime(5), SimTime(5)) : SIMTIME_ZERO;
    // For Class A rate assignments the nominal time is the centre of
    // the selection interval (M.1371-6 Table 16). Exact slot grants
    // and previously selected reservations have their own wake-up.
    if (profile == CLASS_A && assigned && assignedSlotIncrement == 0 && plan.message == 1 &&
        !plan.retirement && plan.positionSlot < 0 && positionInterval <= SimTime(30))
        plan.offset = positionInterval / 10;
    return plan;
}

void AisMac::scheduleReport()
{
    expireApplicationRequests();
    if (!applicationRequests.empty() && tryPlanApplication(getReportPlan(simTime()).planningTime()))
        return;
    updateTiming();
    if (isMobile())
        updateRegion();
    const auto now = simTime();
    const auto currentSlot = slotAt(now);
    if (positionMigration) {
        for (int band = 0; band < 2; ++band) {
            auto& target = positionMigration->next[band];
            const auto increment = positionMigration->increment;
            if (target.nominal >= 0 && target.slot <= currentSlot && currentSlot + 1 >= target.nominal - increment / 20) {
                const auto missed = currentSlot - target.nominal - increment / 20;
                const auto nominal = missed < 0 ? target.nominal : target.nominal + (missed / increment + 1) * increment;
                target = selectMigrationSlot(band, nominal, increment, currentSlot + 1);
            }
        }
    }
    slots.expireBefore(currentSlot - 2 * AIS_SLOTS_PER_FRAME);
    for (auto target = baseTimeoutZeroTargets.begin(); target != baseTimeoutZeroTargets.end();)
        target = target->second < currentSlot ? baseTimeoutZeroTargets.erase(target) : std::next(target);
    observedEquipmentBlocks.erase(std::remove_if(observedEquipmentBlocks.begin(), observedEquipmentBlocks.end(),
        [&](const auto& block) { return block.expiry <= currentSlot; }), observedEquipmentBlocks.end());
    if (partBPending && partBDeadline < now)
        partBPending = false;
    if (now < readyTime || now < quietUntil) {
        if (isCarrierSense() && now < quietUntil) {
            while (nominalPosition < quietUntil)
                nominalPosition += positionInterval;
            while (nominalStatic < quietUntil)
                nominalStatic += SimTime(360);
            if (partBPending && partBDeadline < quietUntil)
                partBPending = false;
        }
        schedulePlan(std::max(readyTime, quietUntil));
        return;
    }
    if (selectEntryStart && !assigned) {
        // Choose NSS after the listening phase, using the current reporting rate.
        const auto increment = int64_t(positionInterval.dbl() * AIS_SLOTS_PER_FRAME / FRAME_SECONDS);
        nominalPosition = atSlot(currentSlot + intuniform(0, increment));
        selectEntryStart = false;
    }
    const auto plan = getReportPlan(now);
    pendingCommand = plan.command;
    pendingPart = plan.part;
    pendingUpdate = plan.update;
    pendingRetirement = plan.retirement;
    pendingAssignedSlot = false;
    pendingMessage = plan.message;
    pendingChannel = plan.channel;
    if ((assigned && assignedSlotIncrement != 0 && txMode == 0) || drainingPositionReservations)
        for (auto& releases : retiringSlots)
            releases.erase(releases.begin(), releases.lower_bound(currentSlot + 1));
    if (drainingPositionReservations && retiringSlots[0].empty() && retiringSlots[1].empty())
        drainingPositionReservations = false;

    const auto due = plan.due;
    const auto offset = plan.offset;
    const auto retiring = plan.retiring;
    const auto span = pendingMessage == 5 ? 2 : 1;
    pendingSpan = span;
    pendingNominalSlot = plan.positionNominal;
    const bool entry = profile == CLASS_A && !sentFirstPosition && !assigned && pendingMessage == 1 &&
        par("randomizeEntryNominalStart").boolValue();
    if (!entry && plan.planningTime() > now) {
        schedulePlan(plan.planningTime());
        return;
    }
    auto first = std::max(slotAt(std::max(due - offset, now)) + 1, currentSlot + 1);
    if (entry) {
        // Table 16. Include whole slots within NSS ± 0.1 NI, excluding
        // slots already elapsed while listening or after a failed attempt.
        const auto nominal = slotAt(due);
        const auto radius = int64_t(positionInterval.dbl() * AIS_SLOTS_PER_FRAME / (10 * FRAME_SECONDS));
        first = std::max(currentSlot + 1, nominal - radius);
        pendingSlot = selectSlot(SelectionPurpose::CURRENT_REPORT, pendingChannel, first, nominal + radius, 1);
        pendingNominalSlot = nominal;
        if (pendingSlot < 0)
            selectEntryStart = true;
    }
    else if (profile == CLASS_A && pendingMessage == 1 && !assigned && txMode == 0 &&
             now < entryUntil && positionInterval <= SimTime(30) && ownSlots[pendingChannel].empty() &&
             !ownSlots[1 - pendingChannel].empty() && announcedSlots[pendingChannel] < 0 &&
             announcedSlots[1 - pendingChannel] > currentSlot && !pendingRetirement) {
        // M.1371-6 Table 16. The first report on the second channel
        // is offset from the first channel's nominal start by one NI.
        // The stored allocation refers to the recurrence one frame later.
        const auto increment = std::llround(positionInterval.dbl() * AIS_SLOTS_PER_FRAME / FRAME_SECONDS);
        const auto& other = ownSlots[1 - pendingChannel].rbegin()->second;
        pendingNominalSlot = other.nominal - AIS_SLOTS_PER_FRAME + increment;
        const int64_t radius = increment / 10;
        first = std::max(first, pendingNominalSlot - radius);
        pendingSlot = selectSlot(SelectionPurpose::CURRENT_REPORT, pendingChannel, first, pendingNominalSlot + radius, 1);
        if (pendingSlot < 0) {
            // An exhausted window must not delay the other channel's promised report.
            positionChannel = 1 - pendingChannel;
            schedulePlan(now);
            return;
        }
    }
    else if (pendingRetirement) {
        pendingSlot = retiring;
    }
    else if (!positionMigration && plan.positionNominal >= 0) {
        const auto radius = int64_t(positionInterval.dbl() * AIS_SLOTS_PER_FRAME / (10 * FRAME_SECONDS));
        pendingSlot = selectSlot(SelectionPurpose::CURRENT_REPORT, pendingChannel,
            std::max(currentSlot + 1, plan.positionNominal - radius), plan.positionNominal + radius, 1);
        if (pendingSlot < 0) {
            // With no replacement, replan at the blocked slot as in
            // transmitReport(). The generic one-second retry would add delay.
            schedulePlan(atSlot(plan.positionSlot));
            return;
        }
        ownSlots[pendingChannel].erase(plan.positionSlot);
    }
    else if (plan.positionSlot >= 0) {
        pendingSlot = plan.positionSlot;
    }
    else if (plan.positionNominal >= 0) {
        const auto end = plan.positionNominal + positionMigration->increment / 20;
        schedulePlan(atSlot(end));
        return;
    }
    else if (profile == SHORE && (pendingMessage == 4 || pendingMessage == 20))
        pendingSlot = getFixedShoreSlot(pendingMessage, pendingChannel, now, due);
    else if (isCarrierSense()) {
        candidates.clear();
        const auto last = std::max(first, slotAt(due + offset));
        for (auto slot = first; slot <= last; ++slot)
            if (isFree(pendingChannel, slot, span))
                candidates.push_back(slot);
        sampleCarrierSenseSlots(candidates);
        candidateIndex = 0;
        scheduleCandidate();
        return;
    }
    else if ((pendingMessage == 1 || pendingMessage == 18) && assignedSlotIncrement != 0 && firstAssignedSlot >= 0) {
        pendingAssignedSlot = true;
        pendingSlot = firstAssignedSlot;
        while (pendingSlot < first)
            pendingSlot += assignedSlotIncrement;
    }
    else if ((pendingMessage == 1 || pendingMessage == 18) && announcedSlots[pendingChannel] >= currentSlot + 1) {
        pendingSlot = announcedSlots[pendingChannel];
        announcedSlots[pendingChannel] = -1;
    }
    else if (pendingMessage == 1 && profile == CLASS_A && offset > SIMTIME_ZERO) {
        // Keep the half-slot phase of a 37.5-slot increment. Round only
        // the edges inward to find all whole slot starts within the SI.
        const auto lower = due - offset;
        const auto lowerSlot = slotAt(lower);
        const auto start = std::max(currentSlot + 1, lowerSlot + (atSlot(lowerSlot) < lower));
        const auto end = slotAt(due + offset);
        auto& allocations = ownSlots[pendingChannel];
        allocations.erase(allocations.begin(), allocations.lower_bound(start));
        // Honour a reservation in this interval before drawing a new slot.
        const auto reserved = allocations.begin();
        if (reserved != allocations.end() && reserved->first <= end &&
            !slots.hasShoreReservation(frequencies[pendingChannel], reserved->first, 1))
            pendingSlot = reserved->first;
        else
            pendingSlot = selectSlot(SelectionPurpose::CURRENT_REPORT, pendingChannel, start, end, 1);
        pendingNominalSlot = sentFirstPosition ? slotAt(due) : pendingSlot;
        if (pendingSlot < 0) {
            // Quiet periods can leave several complete intervals behind us.
            const auto missed = std::max<int64_t>(0, (now - due).raw() / positionInterval.raw());
            nominalPosition = due + positionInterval * (missed + 1);
            schedulePlan(now);
            return;
        }
    }
    else if ((pendingMessage == 5 || pendingMessage == 24) && pendingPart == 0 &&
        announcedStaticSlot >= currentSlot + 1 && announcedStaticChannel == pendingChannel) {
        pendingSlot = announcedStaticSlot;
        announcedStaticSlot = -1;
    }
    else if (pendingMessage == 5 || pendingMessage == 24 || pendingCommand) {
        // A2-3.3.4.2.1 gives unscheduled traffic a 150-slot selection interval.
        auto randomAccessEnd = first + 149;
        const bool protectPosition = positionMigration || useMigratedReservations || (profile == CLASS_A && changingCourse);
        if (isMobile() && plan.positionDue > now) {
            const auto switchingGuard = protectPosition ? 1 : 0;
            randomAccessEnd = std::min(randomAccessEnd, slotAt(plan.positionDue) - span - switchingGuard);
        }
        if (pendingMessage == 24 && pendingPart == 1 && partBPending && !pendingUpdate)
            randomAccessEnd = std::min(randomAccessEnd, slotAt(partBDeadline));
        auto eligible = getRandomAccessSlots(pendingChannel, first, randomAccessEnd, span, protectPosition);
        pendingSlot = -1;
        if (!eligible.empty()) {
            ratdma.start(std::move(eligible), randomAccessEnd);
            scheduleRandomAccess();
            return;
        }
    }
    else {
        const auto window = (pendingMessage == 1 || pendingMessage == 3 || pendingMessage == 18) ?
            (positionInterval > SimTime(30) ? 8 :
                std::clamp(int64_t(positionInterval.dbl() * AIS_SLOTS_PER_FRAME / 600), int64_t(4), int64_t(150))) : 149;
        auto& allocations = ownSlots[pendingChannel];
        allocations.erase(allocations.begin(), allocations.lower_bound(currentSlot + 1));
        if ((pendingMessage == 1 || pendingMessage == 18) && !allocations.empty() &&
            allocations.begin()->first <= first + window)
            pendingSlot = allocations.begin()->first;
        else {
            const bool protectPosition = positionMigration || useMigratedReservations || (profile == CLASS_A && changingCourse);
            const bool supplemental = protectPosition && pendingMessage == 3 && plan.positionDue > now;
            // The supplemental interval is one third of the regular one.
            const auto last = supplemental ? std::min(first + window / 3, slotAt(plan.positionDue) - 2) : first + window;
            pendingSlot = selectSlot(SelectionPurpose::CURRENT_REPORT, pendingChannel, first, last, span, protectPosition);
            if (supplemental && pendingSlot < 0) {
                supplementalPosition = plan.positionDue + aisBitTime(2 * AIS_BITS_PER_SLOT);
                schedulePlan(now);
                return;
            }
        }
        if (pendingMessage == 1 || pendingMessage == 18) {
            // With deterministic entry the selected first slot anchors both channels.
            const bool initial = profile == CLASS_A && !assigned && now < entryUntil && ownSlots[pendingChannel].empty();
            pendingNominalSlot = initial ? pendingSlot : first;
        }
    }
    if (pendingSlot < 0) {
        deferReport(std::max(now, due));
        return;
    }
    scheduler->setKind(TRANSMIT);
    scheduleAt(atSlot(pendingSlot), scheduler);
}

void AisMac::deferReport(simtime_t time)
{
    if (pendingCommand) {
        pendingCommand = nullptr;
        commands.pop_front();
    }
    else if (pendingMessage == 5 || (pendingMessage == 24 && pendingPart == 0))
        nominalStatic = time + SimTime(360);
    else if (pendingMessage == 24 && pendingUpdate)
        partBUpdatePending = false;
    else if (pendingMessage == 24 && profile == CLASS_A)
        nominalManufacturer = time + SimTime(1);
    else if (pendingMessage == 24)
        partBPending = false;
    const auto retry = time + SimTime(1);
    // Deferring static traffic must not skip the next advertised position.
    if ((profile == CLASS_A || positionMigration || useMigratedReservations) && (pendingMessage == 5 || pendingMessage == 24))
        schedulePlan(std::min(retry, getReportPlan(simTime()).planningTime()));
    else
        schedulePlan(retry);
}

void AisMac::transmitReport(const std::vector<std::pair<uint32_t, int64_t>>& reusedPeers)
{
    const auto now = simTime();
    if (now < quietUntil) {
        schedulePlan(quietUntil);
        return;
    }
    if (isMobile() && !(pendingAssignedSlot && assignedSlotIncrement != 0) &&
        slots.hasShoreReservation(frequencies[pendingChannel], pendingSlot, pendingSpan)) {
        if (isCarrierSense())
            scheduleCandidate();
        else
            schedulePlan(now);
        return;
    }
    if (conflictsWithBroadcastReservation(pendingChannel, pendingSlot, pendingSpan)) {
        schedulePlan(now);
        return;
    }
    Ptr<const AisMessage> payload;
    CommunicationUpdate communicationUpdate;
    std::optional<PositionMigration> migration;
    bool migrationItdma = false;
    const auto id = pendingMessage;
    // A faster autonomous rate or rate-only assignment can start without
    // SOTDMA reservations. Keep the nominal phase until the first recurrence
    // so late selections cannot accumulate across the new reports.
    const bool acquiring = id == 1 && profile == CLASS_A && assignedSlotIncrement == 0 && txMode == 0 &&
        (!assigned || positionInterval >= SimTime(6)) &&
        now >= entryUntil && positionInterval <= SimTime(30) && !positionMigrationRequested &&
        !positionMigration && !useMigratedReservations && !pendingRetirement &&
        ownSlots[pendingChannel].count(pendingSlot) == 0 && nominalPosition + positionInterval > now;
    auto nextPosition = (isCarrierSense() || acquiring) ? nominalPosition + positionInterval : now + positionInterval - aisBitTime(AIS_BITS_PER_SLOT);
    // A selected slot may be early or late. Advance the nominal grid,
    // anchoring it on the first departure instead of adding each jitter.
    if (id == 1 && profile == CLASS_A && assigned && assignedSlotIncrement == 0 && positionInterval <= SimTime(30))
        nextPosition = (sentFirstPosition && nominalPosition + positionInterval > now ? nominalPosition : now) + positionInterval;
    const auto nextSupplemental = id == 1 && changingCourse && positionInterval >= SimTime(6) && positionInterval < SimTime(180) ?
        std::optional<simtime_t>(now + positionInterval / 3) : std::nullopt;
    int64_t reservedSlot = -1;
    if (pendingCommand) {
        payload = pendingCommand;
        pendingCommand = nullptr;
        commands.pop_front();
    }
    else if (id == 20)
        payload = makeShoreReservation(pendingChannel, pendingSlot);
    else {
        const bool position = id == 1 || id == 18;
        bool itdma = position && !isCarrierSense() && !assigned && (now < entryUntil || positionInterval > SimTime(30));
        uint32_t communicationState = id == 3 ? uint32_t(synchronization) << 17 : 0;
        if (position && !pendingRetirement && (positionMigrationRequested || positionMigration)) {
            migration = preparePositionMigration(itdma, communicationState);
            migrationItdma = itdma;
        }
        // After migration the planner follows the reserved slots. Borrowing
        // their communication state for an ITDMA announcement would skip
        // renewal and leave a hole in every subsequent frame. Static and
        // application traffic can still use their RATDMA opportunities.
        const bool canAnnounce = position && !migration && !useMigratedReservations && !pendingRetirement && !assigned;
        // A shore reservation can displace a regular Class A position.
        // Its replacement has no ownSlots entry yet, but still needs to
        // renew the original nominal slot instead of announcing Message 5.
        const bool renewPosition = profile == CLASS_A && position && !itdma;
        if (canAnnounce && !renewPosition && !isCarrierSense() && announcedStaticSlot == -1 &&
            nominalStatic >= now && nominalStatic < now + positionInterval && pendingChannel == staticChannel) {
            const auto first = std::max(pendingSlot + 2, slotAt(nominalStatic));
            const auto span = id == 1 ? 2 : 1;
            // A static report must finish before the next position report,
            // leaving one slot to change channel. This also applies to the
            // two-slot Message 5 when Class A re-enters after assignment.
            const auto last = std::min(first + 149, slotAt(nextPosition) - span - 1);
            const auto staticSlot = first <= last ?
                selectSlot(SelectionPurpose::STATIC_ANNOUNCEMENT, pendingChannel, first, last, span) : -1;
            if (staticSlot != -1) {
                communicationUpdate.announcedStatic = staticSlot;
                communicationState = (uint32_t(synchronization) << 17) |
                    ((staticSlot - pendingSlot) << 4) | ((span - 1) << 1);
                itdma = true;
            }
        }
        if (canAnnounce && !itdma && preferReservedBroadcastAccess && !applicationRequests.empty())
            payload = prepareItdmaBroadcast(id, getReportPlan(now, nextPosition, nextSupplemental).planningTime(), reservedSlot);
        if (!payload) {
            if (pendingRetirement) {
                itdma = false;
                communicationState = uint32_t(synchronization) << 17;
            }
            else if (!migration && communicationState == 0 && (position || id == 4))
                communicationState = makeCommunicationState(pendingSlot, pendingChannel, itdma, communicationUpdate);
            const auto actualId = id == 1 ? (assigned ? 2 : itdma ? 3 : 1) : id;
            payload = reporting->makeReport(actualId, pendingPart, communicationState, itdma, isCarrierSense(), assigned, lowPower, profile == CLASS_A);
        }
    }
    const bool migratedReport = migration || (useMigratedReservations && (id == 1 || id == 18) && !pendingRetirement);
    const auto migrationReuse = migratedReport ?
        classifyCandidate(pendingChannel, pendingSlot, 1, reporting->getMotion(), false).peers :
        std::vector<std::pair<uint32_t, int64_t>>{};
    const auto sent = tryTransmit(payload, pendingChannel, id == 5 ? 2 : 1, false, &communicationUpdate);
    if (sent) {
        commitReuse(reusedPeers);
        commitReuse(migrationReuse);
        if (id == 20 && gate("appIn")->isConnected() && directUtc)
            rememberShoreAdvertisement(*staticPtrCast<const AisDataLinkManagement>(payload), pendingChannel, pendingSlot);
    }
    if (sent && isCarrierSense() && peerAdjustedClock) {
        peerAdjustedClock = false;
        clockAnchor = internalClockAnchor;
        scheduleService();
    }
    if (pendingRetirement) {
        if (sent) {
            retiringSlots[pendingChannel].erase(pendingSlot);
            ownSlots[pendingChannel].erase(pendingSlot);
        }
        schedulePlan(now);
        return;
    }
    if (id == 1 || id == 18 || id == 4) {
        if (sent)
            sentFirstPosition = true;
        if (assigned && assignmentExpiry == SIMTIME_ZERO && sent)
            assignmentExpiry = now + uniform(240, 480);
        positionChannel = 1 - pendingChannel;
        if (assignedSlotIncrement != 0) {
            firstAssignedSlot = pendingSlot + assignedSlotIncrement;
            if (assignedSlotFrames > 0 && frameSlot(firstAssignedSlot) < frameSlot(pendingSlot) && --assignedSlotFrames == 0)
                assignmentExpiry = now;
        }
        nominalPosition = nextPosition;
        if (sent && migration)
            commitPositionMigration(*migration, migrationItdma);
        if (nextSupplemental) {
            // Space both insertions between actual regular slots. A retained
            // reservation may be earlier than the nominal interval suggests.
            supplementalRemaining = 2;
            supplementalPosition = now + (getReportPlan(now).positionDue - now) / 3;
        }
    }
    else if (id == 3) {
        positionChannel = 1 - pendingChannel;
        --supplementalRemaining;
        if (supplementalRemaining > 0)
            supplementalPosition = now + (getReportPlan(now).positionDue - now) / 2;
    }
    else if (id == 20) {
        nextReservation = now + SimTime(15);
        staticChannel = 1 - pendingChannel;
    }
    else if (id == 5)
        nominalStatic = now + SimTime(360);
    else if (id == 24 && profile == CLASS_A)
        nominalManufacturer = now + SimTime(sent ? 86400 : 1);
    else if (id == 24 && pendingUpdate)
        partBUpdatePending = false;
    else if (id == 24 && pendingPart == 0) {
        partBPending = sent;
        partBDue = now + SimTime(5);
        partBDeadline = now + SimTime(60);
        nominalStatic = now + SimTime(360);
    }
    else if (id == 24) {
        partBPending = false;
        if (sent)
            staticChannel = 1 - pendingChannel;
    }
    if (sent && reservedSlot >= 0) {
        ownSlots[pendingChannel].erase(pendingSlot);
        const auto& request = applicationRequests.front();
        broadcastReservation = BroadcastReservation{
            frequencies[pendingChannel], reservedSlot, request.span, applicationSocket, request.id
        };
        applicationAccess = BROADCAST_ITDMA;
        pendingSlot = reservedSlot;
        pendingSpan = request.span;
        scheduler->setKind(RESERVED_BROADCAST);
        scheduleAt(atSlot(reservedSlot), scheduler);
    }
    else
        schedulePlan(now);
}

bool AisMac::updateAnchorDragging(const AisStationMotion& motion, bool atAnchor, simtime_t now)
{
    const auto separation = std::abs(std::remainder(motion.heading - motion.course, 360));
    while (!courseSamples.empty() && courseSamples.front().first < now - SimTime(10))
        courseSamples.pop_front();
    const auto stableCourse = std::all_of(courseSamples.begin(), courseSamples.end(), [&](const auto& sample) {
        return std::abs(std::remainder(sample.second - motion.course, 360)) <= 10;
    });
    if (std::isfinite(motion.course) && (courseSamples.empty() || courseSamples.back().first < now))
        courseSamples.emplace_back(now, motion.course);
    const bool dragging = atAnchor && motion.speedKnots > 0.2 && separation > 90 && stableCourse;
    if (dragging && anchorDraggingSince == SIMTIME_ZERO)
        anchorDraggingSince = now;
    else if (!dragging)
        anchorDraggingSince = SIMTIME_ZERO;
    return dragging && now - anchorDraggingSince >= SimTime(10);
}

simtime_t AisMac::getReportingInterval(bool assignmentExpired, simtime_t *unturnedClassBSoInterval)
{
    const auto now = simTime();
    if (profile == SHORE)
        return lastQualification != SIMTIME_ZERO && now - lastQualification < SimTime(180) ?
            aisBitTime(125 * AIS_BITS_PER_SLOT) : SimTime(10);
    const auto motion = reporting->getMotion();
    const auto speed = motion.speedKnots;
    const auto direction = std::isfinite(motion.heading) ? motion.heading : speed > 2 ? motion.course : NaN;
    const auto windowStart = now - SimTime(30);
    if (!headingSamples.empty() && headingSamples.back().first < windowStart)
        headingSamples.clear();
    while (headingSamples.size() > 1 && headingSamples[1].first <= windowStart)
        headingSamples.pop_front();
    if (!isCarrierSense() && std::isfinite(direction)) {
        // Report planning also calls this function between one-second sensor
        // updates. Weight each heading by the time it held in the window so
        // scheduling additional reports cannot itself shorten a turn.
        double x = 0, y = 0;
        auto end = now;
        for (auto it = headingSamples.rbegin(); it != headingSamples.rend(); ++it) {
            const auto start = std::max(windowStart, it->first);
            const auto duration = (end - start).dbl();
            x += duration * std::cos(it->second * M_PI / 180);
            y += duration * std::sin(it->second * M_PI / 180);
            end = start;
        }
        if (end < now) {
            const auto difference = std::abs(std::remainder(direction - std::atan2(y, x) * 180 / M_PI, 360));
            // At exactly 5 degrees no new turn starts, but the heading
            // has ceased to be strictly below the recovery threshold.
            if (difference > 5)
                changingCourse = true;
            if (difference >= 5)
                quieterSince = SIMTIME_ZERO;
            else {
                if (quieterSince == SIMTIME_ZERO)
                    quieterSince = now;
                else if (now - quieterSince > SimTime(20))
                    changingCourse = false;
            }
        }
        if (headingSamples.empty() || headingSamples.back().first < now)
            headingSamples.emplace_back(now, direction);
    }
    else
        changingCourse = false;

    simtime_t interval;
    if (profile == CLASS_A) {
        const AisClassACadence cadence{reporting->getNavigationStatus(), speed};
        bool draggingQualified = false;
        if (cadence.monitorsAnchor())
            draggingQualified = updateAnchorDragging(motion, cadence.atAnchor(), now);
        else if (!cadence.isHighSpeed()) {
            // Preserve the existing anchor history above 23 knots.
            courseSamples.clear();
            anchorDraggingSince = SIMTIME_ZERO;
        }
        interval = cadence.interval(draggingQualified);
    }
    else if (isCarrierSense())
        interval = SimTime(speed > 14 ? 15 : speed > 2 ? 30 : 180);
    else {
        const auto cadence = AisClassBSoCadence::select(speed, congested, changingCourse);
        if (unturnedClassBSoInterval)
            *unturnedClassBSoInterval = cadence.nominal;
        interval = cadence.effective;
    }

    if (profile == CLASS_A && (synchronization == 1 || synchronization == 3)) {
        const auto mmsi = reporting->getMmsi();
        const auto heard = getReceivedStationCount();
        const auto callsForSemaphore = std::any_of(peers.begin(), peers.end(), [&](const auto& entry) {
            return entry.first != synchronizationPeer && !entry.second.carrierSense &&
                entry.second.synchronization == 3 && entry.second.last > SIMTIME_ZERO && now - entry.second.last < SimTime(40);
        });
        const auto higherPriorityPeer = std::any_of(peers.begin(), peers.end(), [&](const auto& entry) {
            return !entry.second.base && !entry.second.classB &&
                (entry.second.synchronization == 1 || entry.second.synchronization == 3) &&
                entry.second.last > SIMTIME_ZERO && now - entry.second.last < SimTime(40) &&
                (entry.second.heardCount > heard || (entry.second.heardCount == heard && entry.first < mmsi));
        });
        if (callsForSemaphore && !higherPriorityPeer)
            lastQualification = now;
    }
    // Semaphore reports already have their own three-minute qualification hold.
    const bool semaphoreHold = profile == CLASS_A && lastQualification > SIMTIME_ZERO;
    const bool semaphoreExpired = semaphoreHold && now - lastQualification >= SimTime(180);
    if (semaphoreHold && !semaphoreExpired)
        interval = SimTime(2);
    if (assigned && assignedInterval > SIMTIME_ZERO)
        interval = profile == CLASS_A ? std::min(interval, assignedInterval) : assignedInterval;
    if (!semaphoreExpired && !isCarrierSense() && !assigned && !assignmentExpired && !changingCourse && congestionChangedAt != now &&
        std::isfinite(speed) && positionInterval > SIMTIME_ZERO && interval > positionInterval) {
        if (slowerSince == SIMTIME_ZERO)
            slowerSince = now;
        if (now - slowerSince < SimTime(180))
            return positionInterval;
    }
    else
        slowerSince = SIMTIME_ZERO;
    return interval;
}

} // namespace inet::ais

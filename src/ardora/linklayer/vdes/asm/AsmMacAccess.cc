// SPDX-License-Identifier: LGPL-3.0-or-later

#include "ardora/linklayer/vdes/asm/AsmMac.h"

#include <algorithm>

#include "ardora/linklayer/vdes/VdesTransmissionCoordinator.h"
#include "ardora/physicallayer/wireless/vdes/VdesPhyMode.h"

namespace inet::vdes::asm_ {

using namespace physicallayer;

void AsmMac::scheduleNext(simtime_t earliest)
{
    if (queue.empty())
        return;
    const auto hasAutonomous = !activeChain && std::any_of(queue.begin(), queue.end(), [this](const Submission& request) {
        return eligibleForAutonomousAccess(request);
    });
    auto wake = hasAutonomous ?
        std::max({simTime(), earliest, readyTime, quietUntil, occupiedUntil}) : SimTime::getMaxTime();
    for (const auto& request : queue) {
        if (request.expiry != SIMTIME_ZERO)
            wake = std::min(wake, request.expiry);
        if (request.fixed)
            wake = std::min(wake, fixedExpiry);
    }
    if (wake == SimTime::getMaxTime())
        return;
    wake = std::max(simTime(), wake);
    if (!scheduler->isScheduled() || scheduler->getArrivalTime() > wake)
        rescheduleAt(wake, scheduler);
}

void AsmMac::resetAttempt()
{
    attemptRequest.reset();
    candidates.clear();
    declined = 0;
    probability = 0;
}

bool AsmMac::heardPeer(uint32_t peer, int channel) const
{
    const auto& peers = observedPeers.at(channel);
    const auto it = peers.find(peer);
    return it != peers.end() && it->second > clock.slotAt(simTime()) - WINDOW_SLOTS;
}

void AsmMac::startInterval(const Submission& request, int64_t first, int channel)
{
    resetAttempt();
    attemptRequest = request.id;
    if (request.exchange)
        attemptChannel = request.exchange->channel;
    else if (request.replyChannel != -1)
        attemptChannel = request.replyChannel;
    else
        attemptChannel = channelEnabled[channel] ? channel : 1 - channel;
    attemptSpan = getVdesPhyMode(request.linkId).slots;
    selectionEnd = first + SELECTION_SLOTS;
    replenish(first);
    if (!candidates.empty())
        probability = 100.0 / candidates.size();
}

void AsmMac::replenish(int64_t first)
{
    if (candidates.size() + declined >= MIN_CANDIDATES)
        return;
    std::array<std::vector<int64_t>, 6> tiers;
    for (auto slot = first; slot < selectionEnd; slot++)
        if (!candidates.count(slot))
            tiers[getCandidateTier(attemptChannel, slot, attemptSpan)].push_back(slot);
    for (size_t tier = 1; tier < tiers.size() && candidates.size() + declined < MIN_CANDIDATES; tier++)
        candidates.insert(tiers[tier].begin(), tiers[tier].end());
    if (candidates.size() + declined < MIN_CANDIDATES)
        candidates.clear();
}

int AsmMac::getCandidateTier(int channel, int64_t first, int span, bool usePeriodic, const Address *reply) const
{
    int result = 1;
    for (auto slot = first; slot < first + span; slot++) {
        if (!isCandidateFree(channel, slot) || isFatdmaExcluded(slot) || isMitdmaExcluded(slot, reply) ||
            std::any_of(pendingAcknowledgments.begin(), pendingAcknowledgments.end(),
                [slot](const PendingAcknowledgment& pending) { return pending.slot == slot; }) ||
            (!usePeriodic && periodicOpportunity && periodicOpportunity->slot == slot))
            return 0;
        const bool otherFree = !channelEnabled[1 - channel] || isCandidateFree(1 - channel, slot);
        const auto tier = coordinator == nullptr ? (otherFree ? 1 : 3) :
            coordinator->getAsmCandidateTier(clock.atSlot(slot), clock.atSlot(slot + 1), otherFree);
        if (tier == 0)
            return 0;
        result = std::max(result, tier);
    }
    return result;
}

bool AsmMac::eligibleForAutonomousAccess(const Submission& request) const
{
    return !request.fixed && (!request.recurring || !periodicOpportunity);
}

void AsmMac::handleAccessTimer()
{
    for (auto it = queue.begin(); it != queue.end();) {
        if ((it->expiry != SIMTIME_ZERO && it->expiry <= simTime()) ||
            (it->fixed && clock.slotAt(simTime()) >= fixedEnd)) {
            completeSubmission(*it, ASM_EXPIRED, true);
            it = queue.erase(it);
        }
        else if (it->exchange &&
            ((it->type == 3 && clock.slotAt(simTime()) >= (it->exchange->firstFrame + 4) * WINDOW_SLOTS) ||
             (it->repeat && it->exchange->repeatPass && simTime() >= it->exchange->firstStart + SimTime(180)))) {
            completeSubmission(*it, it->type == 3 ? ASM_NO_ACK : ASM_INTERRUPTED, true);
            it = queue.erase(it);
        }
        else
            ++it;
    }
    if (queue.empty()) {
        resetAttempt();
        return;
    }
    if (activeChain || simTime() < std::max({readyTime, quietUntil, occupiedUntil})) {
        scheduleNext(simTime());
        return;
    }
    auto request = queue.end();
    for (auto it = queue.begin(); it != queue.end(); it++)
        if (eligibleForAutonomousAccess(*it) && (request == queue.end() ||
            std::make_pair(it->type == 5, it->priority) > std::make_pair(request->type == 5, request->priority)))
            request = it;
    if (request == queue.end()) {
        scheduleNext(simTime());
        return;
    }
    auto slot = clock.slotAt(simTime());
    if (clock.atSlot(slot) < simTime())
        slot++;
    if (attemptRequest != request->id) {
        int channel = 1 - lastSentChannel;
        if (request->destination && par("preferObservedChannel").boolValue() &&
            !heardPeer(request->destination, channel) && heardPeer(request->destination, 1 - channel))
            channel = 1 - channel;
        startInterval(*request, slot, channel);
    }
    else if (slot >= selectionEnd) {
        if (request->type == 5) {
            queue.erase(request);
            resetAttempt();
            scheduleNext(simTime());
            return;
        }
        startInterval(*request, slot, 1 - attemptChannel);
    }

    if (!candidates.empty() && *candidates.begin() == slot && clock.atSlot(slot) == simTime()) {
        ageSlots(attemptChannel, slot);
        if (getCandidateTier(attemptChannel, slot, attemptSpan) == 0) {
            candidates.erase(slot);
            replenish(slot + 1);
        }
        else if (!hasAllowance(attemptChannel, slot, attemptSpan,
                (request->type == 3 || request->type == 4) && request->exchange && request->exchange->retries > 0))
            candidates.erase(slot);
        else if (drawAccessProbability() <= probability) {
            if (transmit(request, attemptChannel, slot))
                return;
            candidates.erase(slot);
            replenish(slot + 1);
        }
        else {
            // M.2092-2 Fig. 17. The denominator still includes the declined candidate.
            probability += (100 - probability) / candidates.size();
            candidates.erase(slot);
            declined++;
        }
    }
    scheduleNext(clock.atSlot(candidates.empty() ? selectionEnd : *candidates.begin()));
}

bool AsmMac::transmit(std::deque<Submission>::iterator request, int channel, int64_t slot)
{
    if (request->type == 4)
        return transmitIndividual(request, channel, slot);
    if (request->recurring)
        return sendRecurring(request, channel, slot);
    if (!request->chain.empty())
        return startMitdma(request, channel, slot);
    if (!startTransmission(request->frame, channel, slot))
        return false;
    transmitting = *request;
    queue.erase(request);
    return true;
}

double AsmMac::drawAccessProbability()
{
    return uniform(0, 100);
}

bool AsmMac::isCandidateFree(int channel, int64_t slot) const
{
    return !observedSlots[channel].count(slot);
}

} // namespace inet::vdes::asm_

// SPDX-License-Identifier: LGPL-3.0-or-later

#include "ardora/linklayer/ais/AisMac.h"

#include "ardora/applications/ais/AisReporting.h"

namespace inet::ais {

namespace {

const simsignal_t candidateSetEvaluatedSignal = cComponent::registerSignal("candidateSetEvaluated");
const simsignal_t candidateCountSignal = cComponent::registerSignal("candidateCount");
const simsignal_t evaluatedFrequencySignal = cComponent::registerSignal("evaluatedFrequency");
const simsignal_t selectedFrequencySignal = cComponent::registerSignal("selectedFrequency");
const simsignal_t selectedReusePrioritySignal = cComponent::registerSignal("selectedReusePriority");
const simsignal_t selectedFrequencyOccupiedSignal = cComponent::registerSignal("selectedFrequencyOccupied");

} // namespace

bool AisMac::isFree(int channel, int64_t slot, int span) const
{
    if (atSlot(slot) < busyUntil || (channel != lastOwnChannel && std::abs(slot - lastOwnSlot) <= 1))
        return false;
    if (isCarrierSense())
        return !slots.hasShoreReservation(frequencies[channel], slot, span);
    for (int i = 0; i < span; ++i)
        if (slots.find(frequencies[channel], slot + i))
            return false;
    return true;
}

AisMac::Candidate AisMac::classifyCandidate(int channel, int64_t slot, int span, const AisStationMotion& own, bool randomAccess,
                                            bool useOwnBroadcast, AccessPolicy policy) const
{
    enum Use { FREE, AVAILABLE, UNAVAILABLE };
    Candidate candidate{slot};
    if (atSlot(slot) < busyUntil || (channel != lastOwnChannel && std::abs(slot - lastOwnSlot) <= 1) ||
        (!useOwnBroadcast && conflictsWithBroadcastReservation(channel, slot, span)))
        return candidate;
    if (randomAccess && policy == AccessPolicy::APPLICATION && applicationAccess == BROADCAST_RATDMA && !isApplicationCandidate(channel, slot, applicationBoundary))
        return candidate;
    std::array<Use, 2> use{FREE, FREE};
    std::array<std::vector<std::pair<uint32_t, int64_t>>, 2> peersByBand;
    const auto nowSlot = slotAt(simTime());
    for (int i = 0; i < span; ++i) {
        for (int band = 0; band < 2; ++band) {
            const auto *allocations = slots.find(frequencies[band], slot + i);
            if (!allocations)
                continue;
            for (const auto& allocation : *allocations) {
                const auto peer = peers.find(allocation.mmsi);
                const auto distance = peer == peers.end() ? INFINITY :
                    distanceNm(own.longitude, own.latitude, peer->second.longitude, peer->second.latitude);
                if (std::isfinite(distance) && distance > 120 && !allocation.shore)
                    continue;
                const auto reused = reusedUntil.find(allocation.mmsi);
                const auto evaluatedSlot = randomAccess ? slot + i : nowSlot;
                if (allocation.shore || !std::isfinite(distance) ||
                    (reused != reusedUntil.end() && reused->second > evaluatedSlot))
                    use[band] = UNAVAILABLE;
                else {
                    use[band] = std::max(use[band], AVAILABLE);
                    candidate.distance = std::min(candidate.distance, distance);
                    peersByBand[band].emplace_back(allocation.mmsi, evaluatedSlot);
                }
            }
        }
    }
    // M.1371-6 A2-4.4.1 Rules 1–5, following slots free on both bands.
    static constexpr int priority[3][3] = {{0, 1, 4}, {2, 3, 5}, {-1, -1, -1}};
    candidate.priority = priority[use[channel]][use[1 - channel]];
    const bool broadcast = policy == AccessPolicy::APPLICATION && applicationAccess == BROADCAST_RATDMA;
    if (randomAccess && profile == CLASS_B_SO && (broadcast || policy == AccessPolicy::FREE_ONLY) && candidate.priority != 0)
        candidate.priority = -1;
    if (candidate.priority > 0 && !hasPosition(own.longitude, own.latitude))
        candidate.priority = -1;
    for (int band = 0; band < 2; ++band)
        if (!randomAccess || use[band] == AVAILABLE)
            candidate.peers.insert(candidate.peers.end(), peersByBand[band].begin(), peersByBand[band].end());
    return candidate;
}

std::vector<AisMac::Candidate> AisMac::buildCandidates(SelectionPurpose purpose, int channel, int64_t first, int64_t last,
                                                      int span, bool protectOwn, AccessPolicy policy) const
{
    const auto own = reporting->getMotion();
    std::vector<Candidate> free, reuse;
    for (auto slot = first; slot <= last; ++slot) {
        if (protectOwn && hasOwnReservation(channel, slot, span))
            continue;
        auto candidate = classifyCandidate(channel, slot, span, own, purpose == SelectionPurpose::RANDOM_ACCESS, false, policy);
        if (candidate.priority == 0)
            free.push_back(std::move(candidate));
        else if (candidate.priority > 0)
            reuse.push_back(std::move(candidate));
    }
    if (free.size() < 4) {
        std::stable_sort(reuse.begin(), reuse.end(), [](const auto& a, const auto& b) {
            return a.priority != b.priority ? a.priority < b.priority : a.distance > b.distance;
        });
        for (auto& candidate : reuse) {
            if (free.size() >= 4)
                break;
            free.push_back(std::move(candidate));
        }
    }
    return free;
}

std::vector<int64_t> AisMac::getRandomAccessSlots(int channel, int64_t first, int64_t last, int span, bool protectOwn, AccessPolicy policy)
{
    const auto candidates = buildCandidates(SelectionPurpose::RANDOM_ACCESS, channel, first, last, span, protectOwn, policy);
    // RATDMA visits candidates chronologically and draws only when evaluating a slot.
    std::vector<int64_t> eligible;
    eligible.reserve(candidates.size());
    for (const auto& candidate : candidates)
        eligible.push_back(candidate.slot);
    std::sort(eligible.begin(), eligible.end());
    emitCandidateSet(SelectionPurpose::RANDOM_ACCESS, channel, first, last, span, candidates, nullptr);
    return eligible;
}

int64_t AisMac::selectSlot(SelectionPurpose purpose, int channel, int64_t first, int64_t last, int span, bool protectOwn,
                           const std::function<bool(int64_t)>& acceptable)
{
    auto candidates = buildCandidates(purpose, channel, first, last, span, protectOwn);
    const Candidate *selected = nullptr;
    while (!candidates.empty()) {
        const auto index = intuniform(0, candidates.size() - 1);
        if (acceptable && !acceptable(candidates[index].slot)) {
            candidates.erase(candidates.begin() + index);
            continue;
        }
        selected = &candidates[index];
        if (!protectOwn)
            for (const auto& peer : selected->peers)
                reusedUntil.insert_or_assign(peer.first, selected->slot + AIS_SLOTS_PER_FRAME);
        emit(selectedFrequencySignal, intval_t(frequencies[channel]));
        emit(selectedReusePrioritySignal, intval_t(selected->priority));
        emit(selectedFrequencyOccupiedSignal, !isFree(channel, selected->slot, span));
        break;
    }
    emitCandidateSet(purpose, channel, first, last, span, candidates, selected);
    return selected ? selected->slot : -1;
}

void AisMac::emitCandidateSet(SelectionPurpose purpose, int channel, int64_t first, int64_t last, int span,
                              const std::vector<Candidate>& candidates, const Candidate *selected)
{
    emit(evaluatedFrequencySignal, intval_t(frequencies[channel]));
    emit(candidateCountSignal, intval_t(candidates.size()));
    if (mayHaveListeners(candidateSetEvaluatedSignal)) {
        std::map<int64_t, int> priorities;
        for (const auto& candidate : candidates)
            priorities.emplace(candidate.slot, candidate.priority);
        CandidateSetObservation observation(purpose, frequencies[channel], first, last, span, std::move(priorities),
                                            selected ? std::optional<int64_t>(selected->slot) : std::nullopt);
        emit(candidateSetEvaluatedSignal, &observation);
    }
}

void AisMac::attemptRandomAccess()
{
    if (!applicationAccess && pendingCommand && getCommandChannel(commands.front()) != pendingChannel) {
        schedulePlan(simTime());
        return;
    }
    if (applicationAccess) {
        reconsiderApplicationAccess();
        if (!applicationAccess)
            return;
    }
    if (!refreshRandomAccess()) {
        if (applicationAccess)
            resumeAfterBroadcast(AIS_NO_ACCESS);
        else
            deferReport(simTime());
        return;
    }
    const auto& eligible = ratdma.getCandidates();
    if (atSlot(eligible.front()) == simTime()) {
        if (eligible.size() == 1 || uniform(0, 1) <= ratdma.getProbability()) {
            pendingSlot = eligible.front();
            auto candidate = classifyCandidate(pendingChannel, pendingSlot, pendingSpan, reporting->getMotion(), true);
            if (applicationAccess)
                transmitBroadcast(candidate);
            else
                transmitReport(candidate.peers);
            return;
        }
        ratdma.rejectFirst();
    }
    scheduleRandomAccess();
}

bool AisMac::refreshRandomAccess(bool reception)
{
    const auto nowSlot = slotAt(simTime());
    const auto own = reporting->getMotion();
    const auto before = ratdma.getCandidates();
    for (const auto slot : before)
        if (atSlot(slot) < simTime() || classifyCandidate(pendingChannel, slot, pendingSpan, own, true).priority < 0)
            ratdma.remove(slot);
    const auto deficit = ratdma.getDeficit();
    if (deficit && (reception || before != ratdma.getCandidates())) {
        std::vector<Candidate> additions;
        for (auto slot = nowSlot + 1; slot <= ratdma.getEnd(); ++slot) {
            const auto& retained = ratdma.getCandidates();
            if (std::binary_search(retained.begin(), retained.end(), slot))
                continue;
            auto candidate = classifyCandidate(pendingChannel, slot, pendingSpan, own, true);
            if (candidate.priority >= 0)
                additions.push_back(std::move(candidate));
        }
        std::stable_sort(additions.begin(), additions.end(), [](const auto& a, const auto& b) {
            return a.priority != b.priority ? a.priority < b.priority : a.priority != 0 && a.distance > b.distance;
        });
        for (size_t i = 0; i < std::min(deficit, additions.size()); ++i)
            ratdma.insert(additions[i].slot);
    }
    if (before != ratdma.getCandidates()) {
        emit(evaluatedFrequencySignal, intval_t(frequencies[pendingChannel]));
        emit(candidateCountSignal, intval_t(ratdma.getCandidates().size()));
        if (mayHaveListeners(candidateSetEvaluatedSignal)) {
            std::map<int64_t, int> priorities;
            for (const auto slot : ratdma.getCandidates())
                priorities.emplace(slot, classifyCandidate(pendingChannel, slot, pendingSpan, own, true).priority);
            CandidateSetObservation observation(SelectionPurpose::RANDOM_ACCESS, frequencies[pendingChannel],
                nowSlot, ratdma.getEnd(), pendingSpan, std::move(priorities), std::nullopt);
            emit(candidateSetEvaluatedSignal, &observation);
        }
    }
    return !ratdma.getCandidates().empty();
}

void AisMac::scheduleRandomAccess()
{
    // Equipment queries must see the same slot as the timer, including after a rejection.
    pendingSlot = ratdma.getCandidates().front();
    scheduler->setKind(RANDOM_ACCESS);
    scheduleAt(atSlot(pendingSlot), scheduler);
}

void AisMac::commitReuse(const std::vector<std::pair<uint32_t, int64_t>>& reusedPeers)
{
    for (const auto& [mmsi, slot] : reusedPeers) {
        const auto expiry = slot + AIS_SLOTS_PER_FRAME;
        const auto entry = reusedUntil.find(mmsi);
        if (entry == reusedUntil.end() || entry->second < expiry)
            reusedUntil.insert_or_assign(mmsi, expiry);
    }
}

void AisMac::sampleCarrierSenseSlots(std::vector<int64_t>& slots)
{
    for (int i = 0; i < 10 && size_t(i) < slots.size(); ++i)
        std::swap(slots[i], slots[intuniform(i, slots.size() - 1)]);
    if (slots.size() > 10)
        slots.resize(10);
    std::sort(slots.begin(), slots.end());
}

void AisMac::scheduleCandidate()
{
    if (candidateIndex == candidates.size()) {
        if (pendingMessage == 18)
            nominalPosition += positionInterval;
        else if (pendingPart == 0)
            nominalStatic += SimTime(360);
        else if (pendingUpdate)
            partBUpdatePending = false;
        else
            partBPending = false;
        schedulePlan(simTime());
        return;
    }
    pendingSlot = candidates[candidateIndex++];
    scheduler->setKind(SENSE);
    scheduleAt(atSlot(pendingSlot) + SimTime(1979, SIMTIME_US), scheduler);
}

} // namespace inet::ais

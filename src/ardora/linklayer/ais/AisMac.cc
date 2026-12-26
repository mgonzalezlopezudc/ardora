// SPDX-License-Identifier: LGPL-3.0-or-later

#include "ardora/linklayer/ais/AisMac.h"

#include "ardora/applications/ais/AisReporting.h"
#include "inet/common/lifecycle/ModuleOperations.h"
#include "inet/common/ModuleAccess.h"
#include "inet/common/ProtocolTag_m.h"
#include "inet/common/packet/chunk/BytesChunk.h"
#include "inet/common/socket/SocketTag_m.h"
#include "ardora/linklayer/ais/AisClassACadence.h"
#include "ardora/linklayer/ais/AisClassBSoCadence.h"
#include "inet/physicallayer/wireless/common/contract/packetlevel/IInterference.h"
#include "inet/physicallayer/wireless/common/contract/packetlevel/INoise.h"
#include "inet/physicallayer/wireless/common/contract/packetlevel/IPropagation.h"
#include "inet/physicallayer/wireless/common/contract/packetlevel/SignalTag_m.h"

namespace inet::ais {

using namespace physicallayer;

Define_Module(AisMac);
// Borrowed signal snapshots need a type check but no default constructor.
Register_Abstract_Class(AisMac::CandidateSetObservation);

namespace {

// Resume reception before ordinary events. AIS access precedes shared-equipment ASM access.
constexpr short RADIO_RELEASE_PRIORITY = -1;
constexpr short AIS_ACCESS_PRIORITY = 10;

constexpr int NOMINAL_CHANNEL_A = 161975000;
constexpr int NOMINAL_CHANNEL_B = 162025000;
constexpr int FRAME_SECONDS = 60;
constexpr int REGION_LIFETIME_SECONDS = 86400;

const simsignal_t candidateSetEvaluatedSignal = cComponent::registerSignal("candidateSetEvaluated");
const simsignal_t candidateCountSignal = cComponent::registerSignal("candidateCount");
const simsignal_t evaluatedFrequencySignal = cComponent::registerSignal("evaluatedFrequency");
const simsignal_t selectedFrequencySignal = cComponent::registerSignal("selectedFrequency");
const simsignal_t selectedReusePrioritySignal = cComponent::registerSignal("selectedReusePriority");
const simsignal_t selectedFrequencyOccupiedSignal = cComponent::registerSignal("selectedFrequencyOccupied");
const simsignal_t evaluatedFrameSignal = cComponent::registerSignal("evaluatedFrame");
const simsignal_t occupancyFrequencyASignal = cComponent::registerSignal("occupancyFrequencyA");
const simsignal_t occupancyFrequencyBSignal = cComponent::registerSignal("occupancyFrequencyB");
const simsignal_t knownOccupiedSlotCountSignal = cComponent::registerSignal("knownOccupiedSlotCount");
const simsignal_t congestionStateChangedSignal = cComponent::registerSignal("congestionStateChanged");
const simsignal_t baseStationObservedSignal = cComponent::registerSignal("aisBaseStationObserved");

int frameSlot(int64_t slot)
{
    const auto remainder = slot % AIS_SLOTS_PER_FRAME;
    return remainder < 0 ? remainder + AIS_SLOTS_PER_FRAME : remainder;
}

bool hasPosition(int longitude, int latitude)
{
    return std::abs(longitude) <= 108000000 && std::abs(latitude) <= 54000000;
}

double distanceNm(int fromLongitude, int fromLatitude, int toLongitude, int toLatitude)
{
    if (!hasPosition(fromLongitude, fromLatitude) || !hasPosition(toLongitude, toLatitude))
        return INFINITY;
    const double unitsToRadians = M_PI / (180 * 600000);
    const auto firstLatitude = fromLatitude * unitsToRadians;
    const auto secondLatitude = toLatitude * unitsToRadians;
    const auto deltaLatitude = (toLatitude - fromLatitude) * unitsToRadians;
    const auto deltaLongitude = (toLongitude - fromLongitude) * unitsToRadians;
    const auto a = std::pow(std::sin(deltaLatitude / 2), 2) +
        std::cos(firstLatitude) * std::cos(secondLatitude) * std::pow(std::sin(deltaLongitude / 2), 2);
    return (6371008.8 / 1852) * 2 * std::asin(std::sqrt(std::clamp(a, 0.0, 1.0)));
}

} // namespace

AisMac::~AisMac()
{
    cancelAndDelete(scheduler);
    cancelAndDelete(radioRelease);
    cancelAndDelete(sensing);
    cancelAndDelete(baseSyncExpiry);
    cancelAndDelete(serviceTimer);
}

void AisMac::initialize(int stage)
{
    if (stage == INITSTAGE_LOCAL) {
        const auto profileName = par("profile").stdstringValue();
        if (profileName == "classA")
            profile = CLASS_A;
        else if (profileName == "classBSo")
            profile = CLASS_B_SO;
        else if (profileName == "classBCs")
            profile = CLASS_B_CS;
        else if (profileName == "shore")
            profile = SHORE;
        if (profile != SCRIPTED)
            reporting = check_and_cast<AisReporting *>(getModuleByPath(par("reportingModule")));
        if (isMobile()) {
            reporting->subscribe("staticDataChanged", this);
            const auto mobility = reporting->getModuleByPath(reporting->par("mobilityModule"));
            mobility->subscribe(IMobility::mobilityStateChangedSignal, this);
        }
        // Scripted stations may inject frames directly into receiveIn, bypassing a listening radio.
        auto port = profile == SCRIPTED ? getModuleByPath(par("radioPortModule")) : nullptr;
        for (int channel = 0; channel < 2; ++channel) {
            auto path = port ? port->gate("receiveOut", channel) : gate("receiveIn", channel);
            receivers[channel] = check_and_cast<AisTunableRadio *>(path->getPathStartGate()->getOwnerModule());
        }
        const auto coordinatorPath = par("transmissionCoordinatorModule").stdstringValue();
        if (!coordinatorPath.empty())
            transmissionCoordinator = check_and_cast<IAisTransmissionCoordinator *>(getModuleByPath(coordinatorPath.c_str()));
        directUtc = par("directUtc") && !isCarrierSense();
        preferReservedBroadcastAccess = par("preferReservedBroadcastAccess").boolValue();
        scheduler = new cMessage("AIS access", PLAN);
        scheduler->setSchedulingPriority(AIS_ACCESS_PRIORITY);
        radioRelease = new cMessage("AIS receive resume");
        radioRelease->setSchedulingPriority(RADIO_RELEASE_PRIORITY);
        sensing = new cMessage("AIS receive power sample");
        baseSyncExpiry = new cMessage("AIS base synchronization expiry");
        baseSyncExpiry->setSchedulingPriority(AIS_ACCESS_PRIORITY - 1);
        serviceTimer = new cMessage("AIS addressed and interrogation access");
        serviceTimer->setSchedulingPriority(AIS_ACCESS_PRIORITY + 1);
        reportTransmittedSignal = registerSignal("reportTransmitted");
        frameRejectedSignal = registerSignal("frameRejected");
        carrierBusySignal = registerSignal("carrierBusy");
    }
    OperationalBase::initialize(stage);
}

bool AisMac::isModuleStartStage(int stage) const
{
    return stage == ModuleStartOperation::STAGE_LINK_LAYER;
}

bool AisMac::isModuleStopStage(int stage) const
{
    return stage == ModuleStopOperation::STAGE_LINK_LAYER;
}

void AisMac::handleStartOperation(LifecycleOperation *operation)
{
    start();
}

void AisMac::handleStopOperation(LifecycleOperation *operation)
{
    stop();
}

void AisMac::handleCrashOperation(LifecycleOperation *operation)
{
    stop();
}

simtime_t AisMac::atSlot(int64_t slot) const
{
    // One slot is exactly 2/75 seconds. Round the fractional ticks once.
    const auto remainder = (slot % 75 + 75) % 75;
    const auto scale = SimTime::getScale();
    const auto ticks = 2 * remainder * (scale / 75) + (2 * remainder * (scale % 75) + 37) / 75;
    return clockAnchor + SimTime(2 * ((slot - remainder) / 75), SIMTIME_S) + SimTime::fromRaw(ticks);
}

int64_t AisMac::slotAt(simtime_t time) const
{
    auto slot = int64_t(std::floor((time - clockAnchor).dbl() * AIS_SLOTS_PER_FRAME / FRAME_SECONDS));
    if (atSlot(slot + 1) <= time)
        ++slot;
    else if (atSlot(slot) > time)
        --slot;
    return slot;
}

void AisMac::start()
{
    synchronization = directUtc ? 0 : 3;
    synchronizationPeer = 0;
    synchronizationSource = SynchronizationSource::NONE;
    const auto epochOffset = directUtc ? std::fmod(par("utcEpoch").doubleValue(), 60.0) : 0;
    clockAnchor = directUtc ? SimTime(-epochOffset) :
        SimTime(par("initialPhase").doubleValue()) - aisBitTime(par("initialSlot").intValue() * AIS_BITS_PER_SLOT);
    internalClockAnchor = clockAnchor;
    peerAdjustedClock = false;
    busyUntil = simTime();
    readyTime = simTime() + (isMobile() ? SimTime(60) : SIMTIME_ZERO);
    entryUntil = readyTime + SimTime(60);
    partBPending = partBUpdatePending = false;
    announcedStaticSlot = -1;
    sentFirstPosition = false;
    supplementalRemaining = 0;
    positionChannel = staticChannel = 0;
    broadcastChannel = 0;
    allowanceFrame = -1;
    allowanceUsed = 0;
    lastOwnSlot = slotAt(simTime()) - 10;
    nominalStatic = simTime() + (profile == CLASS_A ? SimTime(360) : SimTime(365));
    nominalManufacturer = simTime() + SimTime(660);
    nextReservation = simTime();
    lastCongestionFrame = -1;
    quietFrames = busyFrames = 0;
    changingCourse = congested = false;
    positionCourseRate = false;
    anchorDraggingSince = SIMTIME_ZERO;
    congestionChangedAt = SIMTIME_ZERO;
    quieterSince = slowerSince = lastQualification = assignmentExpiry = quietUntil = lastPhaseSource = SIMTIME_ZERO;
    assignedSlotIncrement = assignedSlotFrames = 0;
    assigned = false;
    txMode = 0;
    lastPowerSample = simTime();
    if (isMobile())
        updateRegion();
    if (profile == SCRIPTED)
        return;
    if (profile == SHORE) {
        loadShoreReservations();
        loadCommands();
    }
    positionInterval = getReportingInterval(false, &classBSoNominalInterval);
    nominalPosition = readyTime + (isCarrierSense() ? SimTime(5) : SIMTIME_ZERO);
    selectEntryStart = profile == CLASS_A && par("randomizeEntryNominalStart").boolValue();
    schedulePlan(readyTime);
    if (isMobile())
        scheduleAt(simTime() + (isCarrierSense() ? aisBitTime(AIS_BITS_PER_SLOT) : SimTime(1)), sensing);
}

void AisMac::stop()
{
    applicationSocket.reset();
    applicationRequests.clear();
    broadcastReservation.reset();
    applicationAccess = NO_BROADCAST;
    ratdma.clear();
    cancelEvent(scheduler);
    cancelEvent(radioRelease);
    cancelEvent(sensing);
    cancelEvent(baseSyncExpiry);
    cancelEvent(serviceTimer);
    serviceTransmissions.clear();
    slots.clear();
    baseTimeoutZeroTargets.clear();
    observedEquipmentBlocks.clear();
    peers.clear();
    reusedUntil.clear();
    commands.clear();
    pendingCommand = nullptr;
    clearPositionMigration();
    announcedSlots = {-1, -1};
    for (auto& allocations : ownSlots)
        allocations.clear();
    for (auto& allocations : retiringSlots)
        allocations.clear();
    for (auto& samples : noiseSamples)
        samples.clear();
    phaseSamples.clear();
    headingSamples.clear();
    courseSamples.clear();
}

void AisMac::schedulePlan(simtime_t time)
{
    if (applicationAccess)
        finishBroadcast(AIS_INTERRUPTED);
    ratdma.clear();
    scheduler->setKind(PLAN);
    scheduleAt(std::max(time, simTime()), scheduler);
}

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
        for (int i = 0; i < 10 && size_t(i) < candidates.size(); ++i)
            std::swap(candidates[i], candidates[intuniform(i, candidates.size() - 1)]);
        if (candidates.size() > 10)
            candidates.resize(10);
        std::sort(candidates.begin(), candidates.end());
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
        pendingSlot = eligible.empty() ? -1 : eligible.front();
        if (pendingSlot >= 0) {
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
        if (pendingMessage == 24 && pendingPart == 1 && profile != CLASS_A && !pendingUpdate &&
            pendingSlot >= 0 && atSlot(pendingSlot) > partBDeadline) {
            partBPending = false;
            schedulePlan(simTime());
            return;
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
    scheduler->setKind(RANDOM_ACCESS);
    scheduleAt(atSlot(ratdma.getCandidates().front()), scheduler);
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

bool AisMac::tryTransmit(const Ptr<const AisMessage>& payload, int channel, int span, bool exactRfEnd,
    const CommunicationUpdate *update)
{
    auto frame = encodeAisFrame(payload);
    const auto slot = slotAt(simTime());
    const bool switchingConflict = !isCarrierSense() && profile != SCRIPTED &&
        channel != lastOwnChannel && std::abs(slot - lastOwnSlot) <= 1;
    // M.1371-6 A2-3.2.2.8 gives a normal stuffing allowance of four
    // bits. A fixed position report can exceed it even with a valid FCS.
    // For a direct UTC sender budget one bit of local timing error and
    // three of accumulated peer error (§3.2.2.8.3). Keep the full
    // 14-bit propagation allowance and the advertised SOTDMA countdown.
    const bool directPosition = profile == CLASS_A && directUtc && payload->getMessageId() == 1 && span == 1;
    const bool fits = directPosition ? frame->getChunkLength() + b(8 + 14 + 1 + 3) <= b(AIS_BITS_PER_SLOT) :
        fitsAisSlots(frame->getChunkLength(), span, isCarrierSense());
    if (simTime() < busyUntil || switchingConflict || !fits) {
        emit(frameRejectedSignal, intval_t(payload->getMessageId()));
        return false;
    }
    const auto bits = frame->getChunkLength().get<b>();
    const auto ramp = isCarrierSense() ? 3 : 8;
    const auto rfEnd = simTime() + aisBitTime(ramp) + aisBitTime(bits);
    if (transmissionCoordinator != nullptr && !transmissionCoordinator->admitAis(simTime(), rfEnd)) {
        emit(frameRejectedSignal, intval_t(payload->getMessageId()));
        return false;
    }
    if (update != nullptr) {
        if (update->announcedSlot)
            announcedSlots[channel] = *update->announcedSlot;
        if (update->announcedStatic) {
            announcedStaticSlot = *update->announcedStatic;
            announcedStaticChannel = channel;
        }
        if (update->removedSlot)
            ownSlots[channel].erase(*update->removedSlot);
        if (update->allocation)
            ownSlots[channel].insert_or_assign(update->allocation->first, update->allocation->second);
    }
    auto packet = new Packet("AIS VHF burst", frame);
    packet->addTag<PacketProtocolTag>()->setProtocol(&aisFrameProtocol);
    auto band = packet->addTag<SignalBandReq>();
    band->setCenterFrequency(Hz(frequencies[channel]));
    band->setBandwidth(Hz(25000));
    const auto highPower = profile == CLASS_B_SO ? 5 : isCarrierSense() ? 2 : 12.5;
    packet->addTag<SignalPowerReq>()->setPower(W(lowPower && !isCarrierSense() ? 1 : highPower));
    if (isCarrierSense())
        samplePower(simTime());
    busyUntil = exactRfEnd ? rfEnd : simTime() + aisBitTime(ramp + bits);
    if (transmissionCoordinator == nullptr) {
        for (auto radio : receivers)
            radio->setRadioMode(IRadio::RADIO_MODE_SLEEP);
        scheduleAt(busyUntil, radioRelease);
    }
    lastOwnSlot = slot + span - 1;
    lastOwnChannel = channel;
    Packet report("AIS report", payload);
    report.addTag<PacketProtocolTag>()->setProtocol(&aisProtocol);
    report.addTag<SignalBandInd>()->setCenterFrequency(Hz(frequencies[channel]));
    emit(reportTransmittedSignal, &report);
    send(packet, "radioOut");
    return true;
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
    const auto nextPosition = (isCarrierSense() || acquiring) ? nominalPosition + positionInterval : now + positionInterval - aisBitTime(AIS_BITS_PER_SLOT);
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
            const auto staticSlot = selectSlot(SelectionPurpose::STATIC_ANNOUNCEMENT, pendingChannel, first, first + 149, span);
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

void AisMac::handleMessageWhenUp(cMessage *message)
{
    if (message == scheduler) {
        switch (message->getKind()) {
            case PLAN: scheduleReport(); break;
            case RANDOM_ACCESS: attemptRandomAccess(); break;
            case SENSE: {
                samplePower(simTime());
                const auto start = atSlot(pendingSlot) + SimTime(833, SIMTIME_US);
                const auto measured = computePower(pendingChannel, start, simTime())->computeMaxPower(start, simTime()).get();
                const auto& samples = noiseSamples[pendingChannel];
                const auto threshold = samples.empty() ? 0.0 : std::clamp(samples.front().power.get() * 10, std::pow(10.0, -13.7), std::pow(10.0, -10.7));
                if (samples.empty() || measured > threshold || !isFree(pendingChannel, pendingSlot, 1)) {
                    emit(carrierBusySignal, intval_t(pendingChannel));
                    scheduleCandidate();
                }
                else {
                    scheduler->setKind(TRANSMIT);
                    scheduleAt(atSlot(pendingSlot) + aisBitTime(20), scheduler);
                }
                break;
            }
            case TRANSMIT: transmitReport(); break;
            case RESERVED_BROADCAST:
                reconsiderApplicationAccess();
                if (applicationAccess)
                    transmitBroadcast({pendingSlot});
                break;
        }
    }
    else if (message == baseSyncExpiry) {
        const auto expiry = peers.at(synchronizationPeer).previous + SimTime(40);
        if (expiry <= simTime())
            clearSynchronizationSource();
        else
            scheduleAt(expiry, baseSyncExpiry);
    }
    else if (message == serviceTimer)
        transmitService();
    else if (message == radioRelease) {
        for (auto radio : receivers)
            radio->setRadioMode(IRadio::RADIO_MODE_RECEIVER);
        lastPowerSample = simTime();
    }
    else if (message == sensing) {
        if (isCarrierSense()) {
            samplePower(simTime());
            if (!regions.empty())
                updateRegion();
        }
        else {
            const auto priorInterval = positionInterval;
            const bool wasChangingCourse = changingCourse;
            updateTiming();
            updateRegion();
            reconsiderApplicationAccess();
            const bool newSupplementalReport = !wasChangingCourse && changingCourse &&
                supplementalRemaining > 0 && supplementalPosition == simTime();
            if ((priorInterval != positionInterval || newSupplementalReport) &&
                scheduler->isScheduled() && scheduler->getKind() == PLAN) {
                cancelEvent(scheduler);
                schedulePlan(simTime());
            }
        }
        scheduleAt(simTime() + (isCarrierSense() ? aisBitTime(AIS_BITS_PER_SLOT) : SimTime(1)), sensing);
    }
    else if (message->arrivedOn("scriptedIn")) {
        auto packet = check_and_cast<Packet *>(message);
        if (const auto payload = decodeAisPayload(*packet))
            tryTransmit(payload, packet->getKind() == 1 ? 1 : 0, payload->getMessageId() == 5 ? 2 : 1);
        delete packet;
    }
    else if (message->arrivedOn("appIn"))
        handleApplicationRequest(check_and_cast<AisServiceRequest *>(message));
    else
        receiveFrame(check_and_cast<Packet *>(message));
}

void AisMac::receiveSignal(cComponent *source, simsignal_t signal, intval_t value, cObject *details)
{
    Enter_Method_Silent();
    if (!scheduler->isScheduled())
        return;
    if (profile == CLASS_A)
        nominalStatic = simTime();
    else if (value == 2)
        partBUpdatePending = true;
    else
        return;
    reconsiderApplicationAccess();
    if (scheduler->getKind() == PLAN) {
        cancelEvent(scheduler);
        schedulePlan(simTime());
    }
}

void AisMac::receiveSignal(cComponent *source, simsignal_t signal, cObject *value, cObject *details)
{
    Enter_Method_Silent();
    if (!regions.empty() && sensing->isScheduled() && sensing->getArrivalTime() > simTime())
        rescheduleAt(simTime(), sensing);
}

void AisMac::indicate(int socketId, AisServiceOperation operation, AisServiceResult result, uint64_t requestId)
{
    auto indication = new AisServiceIndication("AIS service outcome");
    indication->addTag<SocketInd>()->setSocketId(socketId);
    indication->addTag<PacketProtocolTag>()->setProtocol(&aisProtocol);
    indication->setOperation(operation);
    indication->setResult(result);
    indication->setRequestId(requestId);
    send(indication, "appOut");
}

void AisMac::handleApplicationRequest(AisServiceRequest *request)
{
    const std::unique_ptr<AisServiceRequest> owned(request);
    const auto socketId = request->getTag<SocketReq>()->getSocketId();
    const auto operation = request->getOperation();
    if (operation == AIS_BIND) {
        if (applicationSocket)
            indicate(socketId, operation, AIS_ALREADY_BOUND);
        else {
            applicationSocket = socketId;
            indicate(socketId, operation, AIS_SUCCESS);
        }
    }
    else if (applicationSocket == socketId) {
        if (operation == AIS_CLOSE) {
            if (applicationAccess) {
                if (applicationAccess == BROADCAST_ITDMA)
                    broadcastReservation->socket.reset();
                applicationAccess = NO_BROADCAST;
                cancelEvent(scheduler);
                schedulePlan(getReportPlan(simTime()).planningTime());
            }
            applicationRequests.clear();
            serviceTransmissions.remove_if([](const auto& job) { return job.requestId.has_value(); });
            scheduleService();
            applicationSocket.reset();
            indicate(socketId, operation, AIS_SUCCESS);
        }
        else if (operation == AIS_BROADCAST || operation == AIS_BROADCAST_SAFETY || operation == AIS_BROADCAST_ATON)
            submitBroadcast(*request);
        else if (operation == AIS_ADDRESSED_BINARY || operation == AIS_ADDRESSED_SAFETY)
            submitAddressed(*request);
    }
}

void AisMac::submitAddressed(const AisServiceRequest& request)
{
    const auto operation = request.getOperation();
    const auto binary = operation == AIS_ADDRESSED_BINARY;
    auto result = isCarrierSense() && !binary ?
        (simTime() < readyTime ? AIS_NOT_READY : AIS_SUCCESS) : checkBroadcastAccess();
    const auto count = request.getApplicationDataArraySize();
    const std::string safety = request.getText();
    if (result == AIS_SUCCESS &&
        (request.getDestination() == 0 || request.getDestination() >= (1u << 30) ||
         request.getDestination() == reporting->getMmsi() || request.getSequence() > 3 ||
         (binary && (count > 115 || request.getDac() > 999 || request.getFi() > 63)) ||
         (!binary && (safety.size() > 156 || safety.find_first_not_of(
             " !\"#$%&'()*+,-./0123456789:;<=>?@ABCDEFGHIJKLMNOPQRSTUVWXYZ[\\]^_") != std::string::npos))))
        result = AIS_INVALID_DATA;
    for (const auto& job : serviceTransmissions) {
        const auto previous = dynamicPtrCast<const AisAddressedMessage>(job.payload);
        if (previous && previous->getDestination() == request.getDestination() &&
            previous->getSequence() == request.getSequence() &&
            previous->getMessageId() == (binary ? 6 : 12))
            result = AIS_INVALID_DATA;
    }
    if (result != AIS_SUCCESS) {
        indicate(*applicationSocket, operation, result, request.getRequestId());
        return;
    }
    Ptr<AisAddressedMessage> payload;
    if (binary) {
        auto message = makeShared<AisBinaryAddressed>();
        message->setDac(request.getDac());
        message->setFi(request.getFi());
        message->setApplicationDataArraySize(count);
        for (size_t i = 0; i < count; ++i)
            message->setApplicationData(i, request.getApplicationData(i));
        message->setChunkLength(b(88 + count * 8));
        payload = message;
    }
    else {
        auto message = makeShared<AisSafetyAddressed>();
        message->setText(safety.c_str());
        message->setChunkLength(b(72 + ((6 * safety.size() + 7) / 8) * 8));
        payload = message;
    }
    payload->setMmsi(reporting->getMmsi());
    payload->setDestination(request.getDestination());
    payload->setSequence(request.getSequence());
    const auto originalLength = encodeAisFrame(payload)->getChunkLength();
    auto maximumLength = originalLength;
    if (profile != CLASS_B_SO) {
        auto retransmission = staticPtrCast<AisAddressedMessage>(payload->dupShared());
        retransmission->setRetransmit(true);
        maximumLength = std::max(maximumLength, encodeAisFrame(retransmission)->getChunkLength());
    }
    const int limit = isCarrierSense() ? 1 : 3;
    int span = 1;
    while (span <= limit && !fitsAisSlots(maximumLength, span, isCarrierSense()))
        ++span;
    if (span > limit) {
        indicate(*applicationSocket, operation, AIS_FRAME_TOO_LONG, request.getRequestId());
        return;
    }
    int channel = getBroadcastChannel();
    const auto peer = peers.find(request.getDestination());
    if (peer != peers.end() && txMode == 0)
        channel = peer->second.frequency == frequencies[1] ? 1 : 0;
    queueService(payload, channel, -1, span);
    auto& job = serviceTransmissions.back();
    job.requestId = request.getRequestId();
    job.operation = operation;
}

AisMac::AccessPolicy AisMac::serviceAccessPolicy(const ServiceTransmission& job) const
{
    // M.1371-6 A2-3.3.1.2 also applies when rechecking a late reservation.
    const auto id = job.payload->getMessageId();
    return id == 6 || id == 8 || id == 12 || id == 14 ? AccessPolicy::FREE_ONLY : AccessPolicy::SERVICE;
}

void AisMac::selectServiceCandidates(ServiceTransmission& job, int64_t first)
{
    job.candidates.clear();
    job.waitingForAccessRetry = false;
    if (isCarrierSense()) {
        // A6-4.3.3.1 and A6-4.3.3.2: ten random candidate periods around an
        // NTT selected in the following 25 seconds, with a maximum 10 s TI.
        const auto nominal = first + intuniform(0, 937);
        const auto halfInterval = int64_t(std::min(positionInterval.dbl() / 6, 5.0) * AIS_SLOTS_PER_FRAME / FRAME_SECONDS);
        job.deadline = first + 1124;
        for (auto slot = std::max(first, nominal - halfInterval); slot <= std::min(job.deadline, nominal + halfInterval); ++slot)
            if (!slots.hasShoreReservation(frequencies[job.channel], slot, job.span))
                job.candidates.push_back(slot);
        for (int i = 0; i < 10 && size_t(i) < job.candidates.size(); ++i)
            std::swap(job.candidates[i], job.candidates[intuniform(i, job.candidates.size() - 1)]);
        if (job.candidates.size() > 10)
            job.candidates.resize(10);
        std::sort(job.candidates.begin(), job.candidates.end());
    }
    else {
        job.deadline = first + 149;
        job.candidates = getRandomAccessSlots(job.channel, first, job.deadline, job.span, true, serviceAccessPolicy(job));
    }
    job.slot = job.candidates.empty() ? job.deadline : job.candidates.front();
}

void AisMac::queueService(const Ptr<const AisMessage>& payload, int channel, int64_t exactSlot, int span)
{
    const int64_t first = slotAt(simTime()) + 1;
    if (exactSlot >= 0 && exactSlot < first)
        return;
    if (payload->getMessageId() == 5)
        span = 2;
    ServiceTransmission job{payload, channel, span, exactSlot, exactSlot, exactSlot >= 0};
    if (!job.exact)
        selectServiceCandidates(job, first);
    serviceTransmissions.push_back(std::move(job));
    scheduleService();
}

simtime_t AisMac::serviceTime(const ServiceTransmission& job) const
{
    const auto offset = isCarrierSense() && !job.waitingForAck && !job.waitingForAccessRetry ? aisBitTime(20) : SIMTIME_ZERO;
    return atSlot(job.slot) + offset;
}

bool AisMac::serviceBefore(const ServiceTransmission& a, const ServiceTransmission& b) const
{
    if (serviceTime(a) != serviceTime(b))
        return serviceTime(a) < serviceTime(b);
    if (a.exact != b.exact)
        return a.exact;
    const auto ack = [](const auto& job) { return job.payload->getMessageId() == 7 || job.payload->getMessageId() == 13; };
    return ack(a) && !ack(b);
}

void AisMac::scheduleService()
{
    cancelEvent(serviceTimer);
    if (serviceTransmissions.empty())
        return;
    const auto next = std::min_element(serviceTransmissions.begin(), serviceTransmissions.end(),
        [&](const auto& a, const auto& b) { return serviceBefore(a, b); });
    scheduleAt(std::max(simTime(), serviceTime(*next)), serviceTimer);
}

void AisMac::shiftServiceSlots(int64_t delta)
{
    for (auto& job : serviceTransmissions) {
        job.slot += delta;
        job.deadline += delta;
        for (auto& candidate : job.candidates)
            candidate += delta;
    }
    scheduleService();
}

void AisMac::transmitService()
{
    auto next = std::min_element(serviceTransmissions.begin(), serviceTransmissions.end(),
        [&](const auto& a, const auto& b) { return serviceBefore(a, b); });
    if (next == serviceTransmissions.end())
        return;
    auto& job = *next;
    const auto complete = [&](AisServiceResult result) {
        if (job.requestId && applicationSocket)
            indicate(*applicationSocket, job.operation, result, *job.requestId);
        serviceTransmissions.erase(next);
    };
    if (job.waitingForAck) {
        if (profile == CLASS_B_SO || job.retries == 3)
            complete(AIS_EXPIRED);
        else {
            auto retransmission = staticPtrCast<AisAddressedMessage>(job.payload->dupShared());
            retransmission->setRetransmit(true);
            job.payload = retransmission;
            ++job.retries;
            job.waitingForAck = false;
            selectServiceCandidates(job, slotAt(simTime()) + 1);
        }
    }
    else if (job.waitingForAccessRetry)
        selectServiceCandidates(job, slotAt(simTime()) + 1);
    else {
        const auto slot = job.slot;
        // Never displace an existing position or broadcast commitment.
        const bool scheduledConflict = scheduler->isScheduled() && scheduler->getKind() != PLAN &&
            pendingSlot >= slot - (pendingChannel != job.channel) &&
            pendingSlot <= slot + job.span - 1 + (pendingChannel != job.channel);
        const bool candidateExists = job.exact || !job.candidates.empty();
        const auto classification = !isCarrierSense() && !job.exact ?
            classifyCandidate(job.channel, slot, job.span, reporting->getMotion(), true, false, serviceAccessPolicy(job)) : Candidate{slot};
        const bool atCandidateTime = serviceTime(job) == simTime();
        bool free = candidateExists && atCandidateTime && !scheduledConflict && !hasOwnReservation(job.channel, slot, job.span) &&
            (job.exact || (isCarrierSense() ? isFree(job.channel, slot, job.span) : classification.priority >= 0));
        const bool usesAllowance = !isCarrierSense() && job.requestId.has_value();
        if (usesAllowance && !hasBroadcastAllowance(slot, job.span))
            free = false;
        if (free && !isCarrierSense() && !job.exact && job.candidates.size() > 1)
            free = uniform(0, 1) <= 1.0 / job.candidates.size();
        if (free && isCarrierSense() && !job.exact) {
            samplePower(simTime());
            const auto start = atSlot(slot) + SimTime(833, SIMTIME_US);
            const auto& samples = noiseSamples[job.channel];
            const auto threshold = samples.empty() ? 0.0 :
                std::clamp(samples.front().power.get() * 10, std::pow(10.0, -13.7), std::pow(10.0, -10.7));
            free = !samples.empty() && computePower(job.channel, start, simTime())->computeMaxPower(start, simTime()).get() <= threshold;
            if (!free)
                emit(carrierBusySignal, intval_t(job.channel));
        }
        if (free && (job.payload->getMessageId() == 3 || job.payload->getMessageId() == 4 ||
            job.payload->getMessageId() == 5 || job.payload->getMessageId() == 18 || job.payload->getMessageId() == 24)) {
            const auto part = dynamicPtrCast<const AisStaticDataReportB>(job.payload) ? 1 : 0;
            const auto id = job.payload->getMessageId();
            job.payload = reporting->makeReport(id, part, uint32_t(synchronization << 17), id == 3 || isCarrierSense(),
                isCarrierSense(), assigned, lowPower, profile == CLASS_A);
        }
        if (free && tryTransmit(job.payload, job.channel, job.span)) {
            commitReuse(classification.peers);
            if (usesAllowance)
                consumeBroadcastAllowance(slot, job.span);
            if (job.requestId) {
                job.waitingForAck = true;
                job.slot = slotAt(simTime() + SimTime(4)) + 1;
            }
            else
                complete(AIS_SUCCESS);
        }
        else {
            if (!job.candidates.empty())
                job.candidates.erase(job.candidates.begin());
            if (!job.candidates.empty())
                job.slot = job.candidates.front();
            else if (!job.exact && isCarrierSense() && !job.requestId &&
                     job.retries < (job.payload->getMessageId() == 13 ? 3 : 1)) {
                ++job.retries;
                job.waitingForAccessRetry = true;
                job.slot = job.deadline + 1;
            }
            else
                complete(AIS_NO_ACCESS);
        }
    }
    scheduleService();
}

void AisMac::handleServiceMessage(const Ptr<const AisMessage>& message, int channel, int64_t receiveSlot)
{
    if (simTime() < readyTime)
        return;
    const auto own = reporting->getMmsi();
    if (const auto addressed = dynamicPtrCast<const AisAddressedMessage>(message)) {
        if (addressed->getDestination() != own || (isCarrierSense() && message->getMessageId() == 6))
            return;
        auto ack = makeShared<AisAcknowledgement>();
        ack->setMessageId(message->getMessageId() == 6 ? 7 : 13);
        ack->setMmsi(own);
        ack->setAcknowledgementsArraySize(1);
        AisAcknowledgedMessage entry;
        entry.destination = message->getMmsi();
        entry.sequence = addressed->getSequence();
        ack->setAcknowledgements(0, entry);
        queueService(ack, channel);
    }
    else if (const auto ack = dynamicPtrCast<const AisAcknowledgement>(message)) {
        for (size_t i = 0; i < ack->getAcknowledgementsArraySize(); ++i) {
            const auto& entry = ack->getAcknowledgements(i);
            if (entry.destination != own)
                continue;
            for (auto job = serviceTransmissions.begin(); job != serviceTransmissions.end();) {
                const auto sent = dynamicPtrCast<const AisAddressedMessage>(job->payload);
                if (job->requestId && sent && (job->waitingForAck || job->retries > 0) &&
                    sent->getDestination() == message->getMmsi() && sent->getSequence() == entry.sequence &&
                    sent->getMessageId() + 1 == message->getMessageId()) {
                    if (applicationSocket)
                        indicate(*applicationSocket, job->operation, AIS_SUCCESS, *job->requestId);
                    job = serviceTransmissions.erase(job);
                }
                else
                    ++job;
            }
        }
        scheduleService();
    }
    else if (const auto interrogation = dynamicPtrCast<const AisInterrogation>(message)) {
        const auto respond = [&](uint32_t id, uint32_t offset) {
            const bool classB = profile == CLASS_B_SO || profile == CLASS_B_CS;
            if (!(id == 24 || (id == 18 && classB) || ((id == 3 || id == 5) && profile == CLASS_A) ||
                  (id == 4 && profile == SHORE)))
                return;
            // Responses with explicit offsets are authorized by base stations only.
            const auto sender = peers.find(message->getMmsi());
            const bool base = (sender != peers.end() && sender->second.base) || message->getMmsi() < 10000000;
            if (offset != 0 && !base)
                return;
            const auto slot = offset == 0 ? -1 : receiveSlot + offset;
            const auto reply = [&](int part, int64_t target) {
                const auto payload = reporting->makeReport(id, part, isCarrierSense() ? 0x60006 : uint32_t(synchronization << 17),
                    isCarrierSense() || id == 3, isCarrierSense(), assigned, lowPower, profile == CLASS_A);
                const bool pending = std::any_of(serviceTransmissions.begin(), serviceTransmissions.end(), [&](const auto& job) {
                    const int jobPart = dynamicPtrCast<const AisStaticDataReportB>(job.payload) ? 1 : 0;
                    return job.channel == channel && job.payload->getMessageId() == id && jobPart == part && !job.requestId;
                });
                if (!pending)
                    queueService(payload, channel, target);
            };
            reply(0, slot);
            if (id == 24 && classB)
                reply(1, slot < 0 ? -1 : slot + 1);
        };
        if (interrogation->getDestination1() == own) {
            respond(interrogation->getRequestedMessage1(), interrogation->getOffset1());
            respond(interrogation->getRequestedMessage2(), interrogation->getOffset2());
        }
        if (interrogation->getDestination2() == own)
            respond(interrogation->getRequestedMessage3(), interrogation->getOffset3());
    }
}

AisServiceResult AisMac::checkBroadcastAccess() const
{
    if (!directUtc || (profile != CLASS_A && profile != CLASS_B_SO && profile != SHORE))
        return AIS_UNSUPPORTED;
    const auto now = simTime();
    if (now < readyTime || now < quietUntil || (isMobile() && (!sentFirstPosition || now < entryUntil)))
        return AIS_NOT_READY;
    return AIS_SUCCESS;
}

void AisMac::submitBroadcast(const AisServiceRequest& request)
{
    if (!applicationAccess)
        expireApplicationRequests();
    const auto id = request.getRequestId();
    auto result = checkBroadcastAccess();
    const auto count = request.getApplicationDataArraySize();
    const auto operation = request.getOperation();
    const bool safety = operation == AIS_BROADCAST_SAFETY;
    const bool aid = operation == AIS_BROADCAST_ATON;
    if (result == AIS_SUCCESS && aid) {
        if (profile != SHORE)
            result = AIS_UNSUPPORTED;
        else if (request.getAidBodyArraySize() != 234 || request.getAidMmsi() == 0 || request.getAidMmsi() > 999999999)
            result = AIS_INVALID_DATA;
    }
    const std::string text = request.getText();
    if (result == AIS_SUCCESS && (safety ?
        (text.empty() || text.size() > 161 || std::any_of(text.begin(), text.end(), [](char c) { return c < ' ' || c > '_'; })) :
        (count > 119 || request.getDac() > 999 || request.getFi() > 63)))
        result = AIS_INVALID_DATA;
    if (result != AIS_SUCCESS) {
        indicate(*applicationSocket, operation, result, id);
        return;
    }

    Ptr<AisMessage> payload;
    if (aid) {
        auto message = makeShared<AisRelayPayload>();
        message->setMessageId(21);
        message->setChunkLength(b(272));
        message->setBodyArraySize(request.getAidBodyArraySize());
        for (size_t i = 0; i < request.getAidBodyArraySize(); ++i)
            message->setBody(i, request.getAidBody(i));
        payload = message;
    }
    else if (safety) {
        auto message = makeShared<AisSafetyBroadcast>();
        message->setText(text.c_str());
        message->setChunkLength(b(40 + 8 * ((6 * text.size() + 7) / 8)));
        payload = message;
    }
    else {
        auto message = makeShared<AisBinaryBroadcast>();
        message->setDac(request.getDac());
        message->setFi(request.getFi());
        message->setChunkLength(b(56 + 8 * count));
        message->setApplicationDataArraySize(count);
        for (size_t i = 0; i < count; ++i)
            message->setApplicationData(i, request.getApplicationData(i));
        payload = message;
    }
    payload->setMmsi(aid ? request.getAidMmsi() : reporting->getMmsi());
    const auto length = encodeAisFrame(payload)->getChunkLength();
    const auto limit = aid ? 2 : (profile == SHORE && preferReservedBroadcastAccess ? 5 : 3);
    int span = 1;
    while (span <= limit && !fitsAisSlots(length, span, false))
        ++span;
    if (span > limit) {
        indicate(*applicationSocket, operation, AIS_FRAME_TOO_LONG, id);
        return;
    }
    const auto now = simTime();
    const auto duration = aisBitTime(8) + aisBitTime(length.get<b>());
    if (span == 1 && !preferReservedBroadcastAccess && !hasBroadcastAllowance(slotAt(now) + 1, 1) &&
        !hasBroadcastAllowance(slotAt(now + SimTime(4) - duration), 1)) {
        indicate(*applicationSocket, operation, AIS_ALLOWANCE_EXHAUSTED, id);
        return;
    }
    applicationRequests.push_back({id, now, payload, length, span});
    if (scheduler->isScheduled() && scheduler->getKind() == PLAN && scheduler->getArrivalTime() > now)
        rescheduleAt(now, scheduler);
}

void AisMac::expireApplicationRequests()
{
    while (!applicationRequests.empty() && applicationRequests.front().due + SimTime(4) <= simTime())
        finishBroadcast(AIS_EXPIRED);
}

bool AisMac::hasBroadcastAllowance(int64_t slot, int span) const
{
    if (!isMobile())
        return true;
    const auto frame = slot - frameSlot(slot);
    return frameSlot(slot) + span <= AIS_SLOTS_PER_FRAME &&
        (frame != allowanceFrame || allowanceUsed + span <= 20);
}

void AisMac::consumeBroadcastAllowance(int64_t slot, int span)
{
    if (!isMobile())
        return;
    const auto frame = slot - frameSlot(slot);
    if (frame != allowanceFrame) {
        allowanceFrame = frame;
        allowanceUsed = 0;
    }
    allowanceUsed += span;
}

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

bool AisMac::isApplicationCandidate(int channel, int64_t slot, simtime_t boundary) const
{
    const auto& request = applicationRequests.front();
    const auto end = atSlot(slot) + request.duration();
    return end <= std::min(request.due + SimTime(4), boundary) &&
        hasBroadcastAllowance(slot, request.span) && !hasOwnReservation(channel, slot, request.span) &&
        (profile != SHORE || !hasShoreReservation(channel, slot, request.span));
}

bool AisMac::isReservedBroadcastCandidate(int channel, int64_t slot, simtime_t boundary) const
{
    const auto& request = applicationRequests.front();
    const auto start = atSlot(slot);
    return start >= simTime() && start >= busyUntil &&
        start + request.duration() <= std::min(request.due + SimTime(4), boundary) &&
        (channel == lastOwnChannel || std::abs(slot - lastOwnSlot) > 1) &&
        !hasOwnReservation(channel, slot, request.span, ownsBroadcastReservation(channel, slot, request.span));
}

bool AisMac::isFatdmaCandidate(int channel, int64_t slot, simtime_t boundary) const
{
    if (!isReservedBroadcastCandidate(channel, slot, boundary))
        return false;
    const auto frequency = frequencies[channel];
    const auto span = applicationRequests.front().span;
    if (!isFree(channel, slot, span))
        return false;
    for (const auto& block : advertisedBlocks) {
        if (!block.eligibleForFatdma || block.frequency != frequency || block.span < span || !block.startsAt(slot))
            continue;
        const bool overlap = std::any_of(advertisedBlocks.begin(), advertisedBlocks.end(), [&](const auto& other) {
            if (other.frequency == frequency) {
                const auto exempt = other.configured && other.span == block.span ? std::optional<int64_t>(slot) : std::nullopt;
                return other.overlaps(slot, slot + span, exempt);
            }
            return other.frequency == frequencies[1 - channel] && other.overlaps(slot - 1, slot + span + 1);
        });
        if (!overlap)
            return true;
    }
    return false;
}

bool AisMac::tryPlanFatdma(int channel, simtime_t boundary)
{
    const auto& request = applicationRequests.front();
    const auto last = slotAt(std::min(boundary, request.due + SimTime(4)) - request.duration());
    for (auto slot = slotAt(simTime()) + 1; slot <= last; ++slot) {
        if (isFatdmaCandidate(channel, slot, boundary)) {
            applicationAccess = BROADCAST_FATDMA;
            pendingSlot = slot;
            pendingChannel = channel;
            pendingSpan = request.span;
            scheduler->setKind(RESERVED_BROADCAST);
            scheduleAt(atSlot(slot), scheduler);
            return true;
        }
    }
    return false;
}

Ptr<const AisMessage> AisMac::prepareItdmaBroadcast(int message, simtime_t boundary, int64_t& reservedSlot)
{
    auto& request = applicationRequests.front();
    const auto& allocations = ownSlots[pendingChannel];
    const auto carrier = allocations.find(pendingSlot);
    if (request.ratdmaOnly || !applicationSocket || checkBroadcastAccess() != AIS_SUCCESS ||
        pendingChannel != getBroadcastChannel() || carrier == allocations.end() || carrier->second.countdown != 0)
        return nullptr;
    if (broadcastReservation && atSlot(broadcastReservation->slot + broadcastReservation->span) > simTime())
        return nullptr;
    broadcastReservation.reset();
    request.ratdmaOnly = true;
    const auto last = slotAt(std::min(boundary, request.due + SimTime(4)) - request.duration());
    const auto motion = reporting->getMotion();
    std::vector<int64_t> eligible;
    for (auto slot = pendingSlot + 1; slot <= last; ++slot)
        if (isReservedBroadcastCandidate(pendingChannel, slot, boundary) &&
            classifyCandidate(pendingChannel, slot, request.span, motion, false).priority == 0)
            eligible.push_back(slot);
    if (eligible.empty())
        return nullptr;
    const auto chosen = eligible[intuniform(0, eligible.size() - 1)];
    const auto communicationState = (uint32_t(synchronization) << 17) |
        (uint32_t(chosen - pendingSlot) << 4) | (uint32_t(request.span - 1) << 1);
    const auto payload = reporting->makeReport(message == 1 ? 3 : message, pendingPart,
        communicationState, true, false, false, lowPower, profile == CLASS_A);
    if (!fitsAisSlots(encodeAisFrame(payload)->getChunkLength(), 1, false))
        return nullptr;
    reservedSlot = chosen;
    return payload;
}

bool AisMac::tryPlanApplication(simtime_t boundary)
{
    const auto now = simTime();
    if (boundary <= now)
        return false;
    advertisedBlocks.erase(std::remove_if(advertisedBlocks.begin(), advertisedBlocks.end(), [&](const auto& block) {
        return atSlot(block.last + 1) <= now;
    }), advertisedBlocks.end());
    while (!applicationRequests.empty()) {
        const auto result = checkBroadcastAccess();
        if (result != AIS_SUCCESS) {
            finishBroadcast(result);
            continue;
        }
        const auto& request = applicationRequests.front();
        const auto channel = getBroadcastChannel();
        if (profile == SHORE && preferReservedBroadcastAccess && !request.ratdmaOnly && tryPlanFatdma(channel, boundary))
            return true;
        if (request.span > 3) {
            finishBroadcast(AIS_NO_ACCESS);
            continue;
        }
        const auto first = std::max(slotAt(now), slotAt(request.due)) + 1;
        const auto last = std::min(slotAt(request.due) + 150 - (request.span - 1),
            slotAt(std::min(boundary, request.due + SimTime(4)) - request.duration()));
        pendingChannel = channel;
        pendingSpan = request.span;
        applicationAccess = BROADCAST_RATDMA;
        applicationBoundary = boundary;
        auto eligible = getRandomAccessSlots(pendingChannel, first, last, pendingSpan);
        if (eligible.size() >= 4) {
            ratdma.start(std::move(eligible), last);
            scheduleRandomAccess();
            return true;
        }
        bool fitsFrame = false;
        bool hasAllowance = false;
        for (auto start = first; isMobile() && start <= last; start += AIS_SLOTS_PER_FRAME - frameSlot(start)) {
            fitsFrame |= frameSlot(start) + request.span <= AIS_SLOTS_PER_FRAME;
            hasAllowance |= hasBroadcastAllowance(start, request.span);
        }
        finishBroadcast(fitsFrame && !hasAllowance ? AIS_ALLOWANCE_EXHAUSTED : AIS_NO_ACCESS);
    }
    schedulePlan(boundary);
    return true;
}

void AisMac::finishBroadcast(AisServiceResult result)
{
    const auto id = applicationRequests.front().id;
    const auto messageId = applicationRequests.front().payload->getMessageId();
    const auto operation = messageId == 14 ? AIS_BROADCAST_SAFETY : (messageId == 21 ? AIS_BROADCAST_ATON : AIS_BROADCAST);
    applicationRequests.pop_front();
    if (applicationAccess == BROADCAST_ITDMA)
        broadcastReservation->socket.reset();
    applicationAccess = NO_BROADCAST;
    if (applicationSocket)
        indicate(*applicationSocket, operation, result, id);
}

void AisMac::resumeAfterBroadcast(AisServiceResult result)
{
    finishBroadcast(result);
    schedulePlan(applicationRequests.empty() ? getReportPlan(simTime()).planningTime() : simTime());
}

void AisMac::reconsiderApplicationAccess()
{
    if (!applicationAccess)
        return;
    const auto access = checkBroadcastAccess();
    const auto now = simTime();
    const auto boundary = getReportPlan(now).planningTime();
    const auto channel = getBroadcastChannel();
    if (applicationAccess == BROADCAST_FATDMA) {
        if (access != AIS_SUCCESS || channel != pendingChannel || !isFatdmaCandidate(channel, pendingSlot, boundary)) {
            cancelEvent(scheduler);
            auto& request = applicationRequests.front();
            if (access == AIS_SUCCESS && request.span <= 3) {
                request.ratdmaOnly = true;
                applicationAccess = NO_BROADCAST;
                schedulePlan(now);
            }
            else
                resumeAfterBroadcast(access == AIS_SUCCESS ? AIS_NO_ACCESS : access);
        }
        return;
    }
    if (applicationAccess == BROADCAST_ITDMA) {
        AisServiceResult result = access;
        if (result == AIS_SUCCESS) {
            if (!ownsBroadcastReservation(channel, pendingSlot, pendingSpan) ||
                atSlot(pendingSlot) + applicationRequests.front().duration() > boundary)
                result = AIS_INTERRUPTED;
            else if (!isReservedBroadcastCandidate(channel, pendingSlot, boundary) ||
                     classifyCandidate(channel, pendingSlot, pendingSpan, reporting->getMotion(), false, true).priority != 0)
                result = AIS_NO_ACCESS;
        }
        if (result != AIS_SUCCESS) {
            cancelEvent(scheduler);
            resumeAfterBroadcast(result);
        }
        return;
    }
    const auto& candidates = ratdma.getCandidates();
    if (access != AIS_SUCCESS || channel != pendingChannel ||
        (boundary < applicationBoundary && !isApplicationCandidate(channel, candidates.back(), boundary))) {
        cancelEvent(scheduler);
        resumeAfterBroadcast(access == AIS_SUCCESS ? AIS_INTERRUPTED : access);
    }
}

void AisMac::transmitBroadcast(const Candidate& candidate)
{
    const bool random = applicationAccess == BROADCAST_RATDMA;
    if (!tryTransmit(applicationRequests.front().payload, pendingChannel, pendingSpan, !random || pendingSpan > 1)) {
        resumeAfterBroadcast(AIS_NO_ACCESS);
        return;
    }
    if (random) {
        commitReuse(candidate.peers);
        if (txMode == 0)
            broadcastChannel = 1 - pendingChannel;
        consumeBroadcastAllowance(candidate.slot, pendingSpan);
    }
    resumeAfterBroadcast(AIS_SUCCESS);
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

void AisMac::receiveFrame(Packet *packet)
{
    const auto channel = packet->getArrivalGate()->getIndex();
    const auto timing = packet->getTag<SignalTimeInd>();
    const auto physicalBand = packet->findTag<SignalBandInd>();
    auto message = decodeAisFrame(*packet);
    if (!message) {
        emit(frameRejectedSignal, intval_t(0));
        delete packet;
        return;
    }
    if (profile != SCRIPTED) {
        observe(message, channel, timing->getStartTime());
        handleServiceMessage(message, channel, slotAt(timing->getStartTime() + aisBitTime(3)));
    }
    auto report = new Packet("AIS report", message);
    report->addTag<PacketProtocolTag>()->setProtocol(&aisProtocol);
    auto reportBand = report->addTag<SignalBandInd>();
    if (physicalBand && std::isfinite(physicalBand->getCenterFrequency().get()) && physicalBand->getCenterFrequency().get() > 0 &&
        std::isfinite(physicalBand->getBandwidth().get()) && physicalBand->getBandwidth().get() > 0) {
        reportBand->setCenterFrequency(physicalBand->getCenterFrequency());
        reportBand->setBandwidth(physicalBand->getBandwidth());
    }
    else
        reportBand->setCenterFrequency(Hz(frequencies[channel]));
    report->addTag<SignalTimeInd>()->setStartTime(timing->getStartTime());
    report->getTagForUpdate<SignalTimeInd>()->setEndTime(timing->getEndTime());
    const auto id = message->getMessageId();
    if ((id == 6 || id == 7 || id == 8 || id == 12 || id == 13 || id == 14 || id == 15 || id == 21) && profile != SCRIPTED) {
        const auto limit = isCarrierSense() ? 1 : 5;
        // Messages 8, 14 and 21 have no allocation field. Count only the span needed by this received burst.
        int span = 1;
        while (span <= limit && !fitsAisSlots(packet->getDataLength(), span, false))
            ++span;
        if (span <= limit) {
            if (!isCarrierSense())
                slots.reserve(frequencies[channel], slotAt(timing->getStartTime() + aisBitTime(3)), span,
                              message->getMmsi(), peers.at(message->getMmsi()).base);
            const auto addressed = dynamicPtrCast<const AisAddressedMessage>(message);
            const bool broadcastDelivery = id == 14 || id == 21 || (id == 8 && (!isCarrierSense() || par("receiveBinaryBroadcasts").boolValue()));
            const bool addressedDelivery = addressed && addressed->getDestination() == reporting->getMmsi() &&
                (!isCarrierSense() || id == 12);
            if (applicationSocket && (broadcastDelivery || addressedDelivery)) {
                auto delivery = report->dup();
                delivery->addTag<SocketInd>()->setSocketId(*applicationSocket);
                send(delivery, "appOut");
            }
        }
    }
    const bool affectsAllocations = id <= 4 || id == 6 || id == 7 || id == 8 || id == 12 || id == 13 || id == 14 || id == 15 || id == 18 || id == 20 || id == 21;
    if (affectsAllocations && scheduler->isScheduled() && scheduler->getKind() == RANDOM_ACCESS) {
        if (!refreshRandomAccess(true)) {
            cancelEvent(scheduler);
            if (applicationAccess)
                resumeAfterBroadcast(AIS_NO_ACCESS);
            else
                deferReport(simTime());
        }
        else if (scheduler->getArrivalTime() != atSlot(ratdma.getCandidates().front())) {
            cancelEvent(scheduler);
            scheduleRandomAccess();
        }
    }
    else if (affectsAllocations && scheduler->isScheduled() && scheduler->getKind() == RESERVED_BROADCAST)
        reconsiderApplicationAccess();
    send(report, "reportOut");
    delete packet;
}

void AisMac::observe(const Ptr<const AisMessage>& message, int channel, simtime_t arrival)
{
    const auto now = simTime();
    const int64_t slot = slotAt(arrival + aisBitTime(3));
    const auto frequency = frequencies[channel];
    auto& peer = peers[message->getMmsi()];
    peer.frequency = frequency;
    peer.lastHeard = now;
    uint32_t state = 0;
    bool itdma = false;
    bool position = true;
    if (const auto report = dynamicPtrCast<const AisClassAPositionReport>(message)) {
        peer.longitude = report->getLongitude();
        peer.latitude = report->getLatitude();
        state = report->getCommunicationState();
        itdma = report->getMessageId() == 3;
    }
    else if (const auto report = dynamicPtrCast<const AisBaseStationReport>(message)) {
        peer.longitude = report->getLongitude();
        peer.latitude = report->getLatitude();
        peer.baseLongitude = peer.longitude;
        peer.baseLatitude = peer.latitude;
        state = report->getCommunicationState();
        peer.base = true;
        if (transmissionCoordinator != nullptr)
            emit(baseStationObservedSignal, intval_t(message->getMmsi()));
    }
    else if (const auto report = dynamicPtrCast<const AisClassBPositionReport>(message)) {
        peer.longitude = report->getLongitude();
        peer.latitude = report->getLatitude();
        state = report->getCommunicationState();
        itdma = report->getItdma();
        peer.classB = true;
        peer.carrierSense = report->getCarrierSense();
    }
    else
        position = false;

    if (position) {
        peer.previous = peer.last;
        peer.last = now;
        peer.synchronization = state >> 17;
        const auto timeout = (state >> 14) & 7;
        const auto submessage = state & 0x3FFF;
        if (!itdma && timeout >= 3 && timeout % 2)
            peer.heardCount = submessage;
        if (message->getRepeatIndicator() == 0) {
            peer.arrival = arrival;
            peer.reportedSlot = !itdma && (timeout == 2 || timeout == 4 || timeout == 6) ? submessage : -1;
            updateSynchronization(peer, message->getMmsi(), itdma ? 0 : timeout, submessage, arrival);
        }
        else
            peer.arrival = -1; // A retransmission cannot provide a fresh clock sample.
        const auto adjustedSlot = slotAt(arrival + aisBitTime(3));
        slots.reserve(frequency, adjustedSlot, 1, message->getMmsi(), peer.base);
        if (peer.carrierSense)
            return;
        if (itdma) {
            const auto code = (state >> 1) & 7;
            const auto offset = ((state >> 4) & 0x1FFF) + (code >= 5 ? 8192 : 0);
            const auto length = code >= 5 ? code - 4 : code + 1;
            if (offset != 0) {
                slots.reserve(frequency, adjustedSlot + offset, length, message->getMmsi(), false);
                if (state & 1)
                    slots.reserve(frequency, adjustedSlot + offset + AIS_SLOTS_PER_FRAME, length, message->getMmsi(), false, length == 1);
            }
        }
        else if (!peer.base)
            slots.updateSotdma(frequency, adjustedSlot, message->getMmsi(), timeout, submessage);
        else if (transmissionCoordinator != nullptr && timeout == 0 && submessage != 0)
            baseTimeoutZeroTargets.emplace(frequency, adjustedSlot + submessage);
    }
    else if (const auto report = dynamicPtrCast<const AisDataLinkManagement>(message)) {
        if (transmissionCoordinator != nullptr) {
            for (size_t i = 0; i < report->getReservationsArraySize(); i++) {
                const auto& reservation = report->getReservations(i);
                const auto first = slot + reservation.offset;
                const auto limit = slot + reservation.timeoutMinutes * AIS_SLOTS_PER_FRAME;
                const int step = reservation.increment == 0 ? AIS_SLOTS_PER_FRAME : reservation.increment;
                if (reservation.slotCount == 0 || reservation.slotCount > 5 || first >= limit)
                    continue;
                observedEquipmentBlocks.erase(std::remove_if(observedEquipmentBlocks.begin(), observedEquipmentBlocks.end(),
                    [&](const auto& block) {
                        return block.expiry <= slot || (block.mmsi == message->getMmsi() &&
                            block.frequency == frequency && block.step == step && (first - block.first) % step == 0);
                    }), observedEquipmentBlocks.end());
                observedEquipmentBlocks.push_back({message->getMmsi(), frequency, first, limit, step, static_cast<int>(reservation.slotCount)});
            }
        }
        const auto own = reporting->getMotion();
        if (isMobile() && (isCarrierSense() || (peer.base &&
                distanceNm(own.longitude, own.latitude, peer.longitude, peer.latitude) <= 120))) {
            for (size_t i = 0; i < report->getReservationsArraySize(); ++i) {
                const auto& reservation = report->getReservations(i);
                if (reservation.slotCount == 0 || reservation.slotCount > 5)
                    continue;
                const auto step = reservation.increment == 0 ? AIS_SLOTS_PER_FRAME : reservation.increment;
                const auto limit = slot + reservation.timeoutMinutes * AIS_SLOTS_PER_FRAME;
                for (auto block = slot + reservation.offset; block < limit; block += step)
                    slots.reserve(frequency, block, reservation.slotCount, message->getMmsi(), true);
            }
        }
    }
    else if (isMobile()) {
        if (const auto assignment = dynamicPtrCast<const AisAssignment>(message)) {
            if (!isCarrierSense())
                applyAssignment(*assignment, channel, slot);
        }
        else if (const auto report = dynamicPtrCast<const AisGroupAssignment>(message)) {
            const auto own = reporting->getMotion();
            if (peer.base && distanceNm(own.longitude, own.latitude, peer.longitude, peer.latitude) <= 120)
                applyGroupAssignment(*report);
        }
        else if (const auto report = dynamicPtrCast<const AisRegionalChannelManagement>(message)) {
            const auto own = reporting->getMotion();
            if (report->getMode() == 0 && (isCarrierSense() ||
                    (peer.base && distanceNm(own.longitude, own.latitude, peer.longitude, peer.latitude) <= 120)))
                rememberRegion(report->getSouthWestLongitude(), report->getSouthWestLatitude(),
                    report->getNorthEastLongitude(), report->getNorthEastLatitude(),
                    report->getChannelA(), report->getChannelB(), report->getLowPower());
        }
        else if (const auto report = dynamicPtrCast<const AisAddressedChannelManagement>(message)) {
            const auto mmsi = reporting->getMmsi();
            if (report->getMode() == 0 && (report->getDestination1() == mmsi || report->getDestination2() == mmsi)) {
                const auto own = reporting->getMotion();
                if (const auto region = findRegion(own.longitude, own.latitude))
                    rememberRegion(region->west, region->south, region->east, region->north,
                        report->getChannelA(), report->getChannelB(), report->getLowPower());
            }
        }
    }
}

void AisMac::updateSynchronization(const Peer& peer, uint32_t mmsi, int timeout, int submessage, simtime_t arrival)
{
    if (directUtc)
        return;
    if (profile == SHORE) {
        if (!peer.base && !peer.carrierSense && peer.synchronization >= 2 && mmsi != synchronizationPeer)
            lastQualification = simTime();
        if (!peer.base && peer.synchronization != 0)
            return;
    }
    const auto slotLength = FRAME_SECONDS / double(AIS_SLOTS_PER_FRAME);
    if (isCarrierSense()) {
        const auto oldAnchor = clockAnchor;
        const auto own = reporting->getMotion();
        const auto distance = distanceNm(own.longitude, own.latitude, peer.longitude, peer.latitude);
        if (!peer.carrierSense && std::isfinite(distance)) {
            const auto speed = receivers[0]->getMedium()->getPropagation()->getPropagationSpeed().get();
            const auto estimate = arrival.dbl() - distance * 1852 / speed;
            const auto reference = phaseSamples.empty() ? clockAnchor.dbl() : phaseSamples.front().second;
            phaseSamples.emplace_back(simTime(), reference + std::remainder(estimate - reference, slotLength));
            while (phaseSamples.front().first < simTime() - SimTime(60))
                phaseSamples.pop_front();
            double average = 0;
            for (const auto& sample : phaseSamples)
                average += sample.second;
            clockAnchor = SimTime(average / phaseSamples.size());
            lastPhaseSource = simTime();
            peerAdjustedClock = false;
        }
        else if (peer.carrierSense && (phaseSamples.empty() || simTime() - lastPhaseSource >= SimTime(30))) {
            const auto estimate = arrival.dbl() - aisBitTime(20).dbl();
            clockAnchor += SimTime(std::remainder(estimate - clockAnchor.dbl(), slotLength));
            peerAdjustedClock = true;
        }
        if (clockAnchor != oldAnchor) {
            scheduleService();
            if (scheduler->isScheduled() && scheduler->getKind() != PLAN) {
                cancelEvent(scheduler);
                schedulePlan(simTime());
            }
        }
        return;
    }
    const auto source = qualifySource(peer);
    if (source == SynchronizationSource::NONE) {
        if (synchronizationPeer == mmsi)
            clearSynchronizationSource();
        return;
    }
    if (synchronizationPeer && synchronizationPeer != mmsi) {
        if (source > synchronizationSource)
            return;
        const auto& current = peers.at(synchronizationPeer);
        if (source == synchronizationSource &&
            (peer.heardCount < current.heardCount || (peer.heardCount == current.heardCount && mmsi > synchronizationPeer)))
            return;
    }
    const auto oldSlot = slotAt(arrival + aisBitTime(3));
    auto alignedSlot = oldSlot;
    if (timeout == 2 || timeout == 4 || timeout == 6)
        alignedSlot = oldSlot - frameSlot(oldSlot) + submessage;
    const auto oldAnchor = clockAnchor;
    clockAnchor = arrival - aisBitTime(alignedSlot * AIS_BITS_PER_SLOT);
    if (std::abs((oldAnchor - clockAnchor).dbl()) > slotLength / 2) {
        slots.shift(alignedSlot - oldSlot);
        shiftServiceSlots(alignedSlot - oldSlot);
        reusedUntil.clear();
        announcedSlots = {-1, -1};
        clearPositionMigration();
        for (auto& allocations : ownSlots)
            allocations.clear();
    }
    scheduleService();
    synchronization = source == SynchronizationSource::UTC_DIRECT ? 1 : source == SynchronizationSource::BASE_STATION ? 2 : 3;
    synchronizationPeer = mmsi;
    synchronizationSource = source;
    // M.1371-6 A2-3.1.1.3. The older qualifying reception ages out
    // independently of the report planner and the one-second polling tick.
    if (source == SynchronizationSource::BASE_STATION && isMobile())
        rescheduleAt(peer.previous + SimTime(40), baseSyncExpiry);
    else
        cancelEvent(baseSyncExpiry);
    if (scheduler->isScheduled() && scheduler->getKind() != PLAN) {
        cancelEvent(scheduler);
        schedulePlan(simTime());
    }
}

AisMac::SynchronizationSource AisMac::qualifySource(const Peer& peer) const
{
    if (peer.last <= SIMTIME_ZERO || simTime() - peer.last >= SimTime(40) || peer.arrival < SIMTIME_ZERO ||
        (profile == SHORE && !peer.base && peer.synchronization != 0))
        return SynchronizationSource::NONE;
    const bool twice = peer.previous > SIMTIME_ZERO && simTime() - peer.previous < SimTime(40);
    // Annex 2 Table 9 assigns distinct source priorities to base relays and
    // mobile semaphores even though both produce synchronization state 3.
    auto source = SynchronizationSource::NONE;
    if (!peer.carrierSense) {
        if (peer.synchronization == 0)
            source = SynchronizationSource::UTC_DIRECT;
        else if (twice && peer.base)
            source = SynchronizationSource::BASE_STATION;
        else if (twice && peer.synchronization == 2)
            source = SynchronizationSource::BASE_RELAY;
        else if (twice && peer.synchronization == 3 && !peer.classB)
            source = SynchronizationSource::MOBILE_SEMAPHORE;
    }
    return source;
}

void AisMac::clearSynchronizationSource()
{
    cancelEvent(baseSyncExpiry);
    synchronizationPeer = 0;
    synchronizationSource = SynchronizationSource::NONE;
    synchronization = 3;

    // Qualifying reports received while a higher priority clock was
    // selected are still valid. Apply only the winner's phase adjustment.
    uint32_t winner = 0;
    auto best = SynchronizationSource::NONE;
    int count = 0;
    for (const auto& [mmsi, peer] : peers) {
        const auto candidate = qualifySource(peer);
        if (candidate == SynchronizationSource::NONE)
            continue;
        if (candidate < best || (candidate == best && peer.heardCount > count) ||
            (candidate == best && peer.heardCount == count && mmsi < winner)) {
            winner = mmsi;
            best = candidate;
            count = peer.heardCount;
        }
    }
    if (winner) {
        const auto& peer = peers.at(winner);
        updateSynchronization(peer, winner, peer.reportedSlot >= 0 ? 2 : 0, peer.reportedSlot, peer.arrival);
    }
}

void AisMac::updateTiming()
{
    const auto now = simTime();
    if (synchronizationPeer) {
        const auto& source = peers.at(synchronizationPeer);
        const auto newestRequired = synchronizationSource == SynchronizationSource::UTC_DIRECT ? source.last : source.previous;
        if (now - newestRequired >= SimTime(40))
            clearSynchronizationSource();
    }
    if (isCarrierSense() && !phaseSamples.empty() && now - lastPhaseSource >= SimTime(30)) {
        phaseSamples.clear();
        if (!peerAdjustedClock) {
            clockAnchor = internalClockAnchor;
            scheduleService();
        }
    }
    const bool assignmentExpired = assigned && assignmentExpiry != SIMTIME_ZERO && assignmentExpiry <= now;
    if (assignmentExpired) {
        assigned = false;
        txMode = 0;
        assignedSlotIncrement = 0;
        assignedSlotFrames = 0;
        assignedInterval = SIMTIME_ZERO;
        assignmentExpiry = SIMTIME_ZERO;
        entryUntil = now + SimTime(60);
    }
    updateCongestion(slotAt(now));
    const auto wasChanging = changingCourse;
    simtime_t nominalClassBSoInterval;
    const auto newInterval = getReportingInterval(assignmentExpired, &nominalClassBSoInterval);
    const bool classBSoRateChanged = nominalClassBSoInterval != classBSoNominalInterval;
    classBSoNominalInterval = nominalClassBSoInterval;
    if (classBSoRateChanged)
        positionCourseRate = false;
    if (profile == CLASS_A && lastQualification > SIMTIME_ZERO && now - lastQualification >= SimTime(180))
        lastQualification = SIMTIME_ZERO;
    if (profile == CLASS_A && assignedSlotIncrement != 0 && newInterval < assignedInterval) {
        assignedSlotIncrement = 0;
        assignedSlotFrames = 0;
        nominalPosition = std::min(nominalPosition, now + newInterval);
        if (scheduler->isScheduled() && scheduler->getKind() == TRANSMIT && pendingMessage == 1) {
            cancelEvent(scheduler);
            schedulePlan(now);
        }
    }
    if (profile == CLASS_A && !wasChanging && changingCourse && sentFirstPosition &&
        newInterval >= SimTime(6) && newInterval < SimTime(180)) {
        supplementalPosition = now;
        supplementalRemaining = 1;
    }
    if (newInterval != positionInterval) {
        const bool courseOnly = profile == CLASS_B_SO && !classBSoRateChanged && congestionChangedAt != now &&
            (positionCourseRate || (changingCourse && !wasChanging));
        if (profile == CLASS_B_SO)
            positionCourseRate = courseOnly && changingCourse;
        const bool autonomous = isMobile() && !isCarrierSense() && !assigned && txMode == 0 && now >= entryUntil &&
            sentFirstPosition && !courseOnly;
        const bool leavingSotdma = autonomous && positionInterval <= SimTime(30) && newInterval > SimTime(30);
        const bool migrate = autonomous && positionInterval <= SimTime(30) && newInterval <= SimTime(30);
        if (!migrate && (newInterval < positionInterval || assigned))
            nominalPosition = std::min(nominalPosition, now + newInterval);
        positionInterval = newInterval;
        if (migrate)
            positionMigrationRequested = true;
        else {
            clearPositionMigration();
            if (leavingSotdma) {
                for (int band = 0; band < 2; ++band) {
                    for (auto it = ownSlots[band].upper_bound(slotAt(now)); it != ownSlots[band].end(); ++it)
                        retiringSlots[band].insert(it->first);
                    if (announcedSlots[band] > slotAt(now))
                        retiringSlots[band].insert(announcedSlots[band]);
                }
                drainingPositionReservations = true;
            }
            announcedSlots = {-1, -1};
            for (auto& allocations : ownSlots)
                allocations.clear();
        }
    }
}

int AisMac::getReceivedStationCount() const
{
    const auto now = simTime();
    return std::min<std::ptrdiff_t>(0x3FFF, std::count_if(peers.begin(), peers.end(), [&](const auto& entry) {
        return now - entry.second.lastHeard < SimTime(9 * FRAME_SECONDS);
    }));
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
    while (!headingSamples.empty() && headingSamples.front().first < now - SimTime(30))
        headingSamples.pop_front();
    if (!isCarrierSense() && std::isfinite(direction)) {
        double x = 0, y = 0;
        for (const auto& sample : headingSamples) {
            x += std::cos(sample.second * M_PI / 180);
            y += std::sin(sample.second * M_PI / 180);
        }
        if (!headingSamples.empty()) {
            const auto difference = std::abs(std::remainder(direction - std::atan2(y, x) * 180 / M_PI, 360));
            if (difference > 5) {
                changingCourse = true;
                quieterSince = SIMTIME_ZERO;
            }
            else if (difference < 5) {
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

void AisMac::updateCongestion(int64_t slot)
{
    if (profile != CLASS_B_SO)
        return;
    const auto frame = (slot - frameSlot(slot)) / AIS_SLOTS_PER_FRAME;
    if (lastCongestionFrame != -1 && lastCongestionFrame < frame) {
        const auto previousCongested = congested;
        int free = 0;
        const auto previous = (frame - 1) * AIS_SLOTS_PER_FRAME;
        for (const auto frequency : frequencies)
            for (int i = 0; i < AIS_SLOTS_PER_FRAME; ++i)
                free += !slots.find(frequency, previous + i);
        busyFrames = free < AIS_SLOTS_PER_FRAME ? busyFrames + 1 : 0;
        quietFrames = free >= 2 * AIS_SLOTS_PER_FRAME * 0.65 ? quietFrames + 1 : 0;
        if (busyFrames >= 4)
            congested = true;
        if (quietFrames >= 4)
            congested = false;
        emit(evaluatedFrameSignal, intval_t(frame - 1));
        emit(occupancyFrequencyASignal, intval_t(frequencies[0]));
        emit(occupancyFrequencyBSignal, intval_t(frequencies[1]));
        emit(knownOccupiedSlotCountSignal, intval_t(2 * AIS_SLOTS_PER_FRAME - free));
        if (previousCongested != congested) {
            congestionChangedAt = simTime();
            emit(congestionStateChangedSignal, congested);
        }
    }
    lastCongestionFrame = frame;
}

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
        const auto utc = int64_t(par("utcEpoch").doubleValue() + simTime().dbl());
        submessage = ((utc / 3600 % 24) << 9) | ((utc / 60 % 60) << 2);
    }
    return (uint32_t(synchronization) << 17) | (countdown << 14) | submessage;
}

Ptr<AisDataLinkManagement> AisMac::makeShoreReservation(int channel, int64_t slot) const
{
    const auto phase = int(par("shoreSlot").intValue()) % 125;
    const auto toReport = (phase - slot % 125 + 125) % 125;
    const auto toRefresh = (phase + 4 + channel * 2 - slot % 125 + 125) % 125;
    auto message = makeShared<AisDataLinkManagement>();
    message->setMmsi(reporting->getMmsi());
    const auto count = shoreReservations[channel].size() + 2;
    message->setChunkLength(b(((40 + 30 * count + 7) / 8) * 8));
    message->setReservationsArraySize(count);
    auto report = message->getReservations(0);
    report.offset = (toReport == 0 ? 125 : toReport);
    report.slotCount = 1;
    report.timeoutMinutes = 1;
    report.increment = 125;
    message->setReservations(0, report);
    auto refresh = report;
    refresh.offset = (toRefresh == 0 ? 125 : toRefresh);
    message->setReservations(1, refresh);
    for (size_t i = 0; i < shoreReservations[channel].size(); ++i) {
        auto configured = shoreReservations[channel][i];
        const auto period = configured.increment == 0 ? AIS_SLOTS_PER_FRAME : configured.increment;
        configured.offset = (configured.offset % period - frameSlot(slot) % period + period) % period;
        if (configured.offset == 0)
            configured.offset = period;
        message->setReservations(i + 2, configured);
    }
    return message;
}

void AisMac::loadShoreReservations()
{
    const auto shoreSlot = par("shoreSlot").intValue();
    if (shoreSlot < 0 || shoreSlot >= AIS_SLOTS_PER_FRAME)
        throw cRuntimeError("AIS shoreSlot must be within one frame");
    for (auto& blocks : shoreReservations)
        blocks.clear();
    for (const auto node : par("shoreReservations").xmlValue()->getChildrenByTagName("block")) {
        const auto channelText = node->getAttribute("channel");
        const auto channel = channelText && !strcmp(channelText, "A") ? 0 :
            channelText && !strcmp(channelText, "B") ? 1 : -1;
        if (channel < 0 || shoreReservations[channel].size() >= 2)
            throw cRuntimeError("Expected A or B and at most two additional AIS reservation blocks per channel");
        const auto read = [&](const char *name, int min, int max) {
            const auto value = node->getAttribute(name);
            char *end = nullptr;
            const auto field = value ? strtol(value, &end, 10) : -1;
            if (!value || end == value || *end != '\0' || field < min || field > max)
                throw cRuntimeError("Invalid AIS reservation block attribute '%s'", name);
            return uint32_t(field);
        };
        AisReservation block;
        block.offset = read("slot", 0, AIS_SLOTS_PER_FRAME - 1);
        block.slotCount = read("count", 1, 5);
        block.timeoutMinutes = read("lifetime", 1, 7);
        block.increment = read("increment", 0, 2047);
        if (block.increment != 0 && block.increment < block.slotCount)
            throw cRuntimeError("AIS reservation block repeats before it ends");
        shoreReservations[channel].push_back(block);
    }
}

void AisMac::loadCommands()
{
    auto root = par("shoreCommands").xmlValue();
    for (auto node : root->getChildrenByTagName("command")) {
        const auto time = node->getAttribute("time");
        const auto channelText = node->getAttribute("channel");
        const auto data = node->getAttribute("payload");
        if (!time || !channelText || !data)
            throw cRuntimeError("AIS shore commands require time, channel and payload attributes");
        const auto due = SimTime::parse(time);
        const int channel = !strcmp(channelText, "A") ? 0 : !strcmp(channelText, "B") ? 1 : -1;
        const auto count = strlen(data);
        if (channel < 0 || count == 0 || count % 2 != 0)
            throw cRuntimeError("Invalid AIS shore command channel or hexadecimal payload");
        std::vector<uint8_t> bytes;
        for (size_t i = 0; i < count; i += 2) {
            if (!std::isxdigit(static_cast<unsigned char>(data[i])) || !std::isxdigit(static_cast<unsigned char>(data[i + 1])))
                throw cRuntimeError("Invalid AIS shore command hexadecimal payload");
            bytes.push_back(std::stoi(std::string(data + i, 2), nullptr, 16));
        }
        Packet packet("AIS shore command", makeShared<BytesChunk>(bytes));
        auto payload = decodeAisPayload(packet);
        if (!payload || (payload->getMessageId() != 15 && payload->getMessageId() != 16 && payload->getMessageId() != 22 && payload->getMessageId() != 23) ||
            payload->getMmsi() != reporting->getMmsi())
            throw cRuntimeError("Invalid AIS shore command type or sender MMSI");
        if (due >= simTime())
            commands.push_back({due, channel, payload});
    }
    std::stable_sort(commands.begin(), commands.end(), [](const auto& a, const auto& b) { return a.due < b.due; });
}

int AisMac::getCommandChannel(const Command& command) const
{
    unsigned heardChannels = 0;
    const auto addDestination = [&](uint32_t mmsi) {
        const auto peer = peers.find(mmsi);
        if (mmsi == 0 || peer == peers.end())
            return;
        if (peer->second.frequency == frequencies[0])
            heardChannels |= 1;
        else if (peer->second.frequency == frequencies[1])
            heardChannels |= 2;
    };
    if (const auto assignment = dynamicPtrCast<const AisAssignment>(command.payload)) {
        for (size_t i = 0; i < assignment->getAssignmentsArraySize(); ++i)
            addDestination(assignment->getAssignments(i).destination);
    }
    else if (const auto management = dynamicPtrCast<const AisAddressedChannelManagement>(command.payload)) {
        addDestination(management->getDestination1());
        addDestination(management->getDestination2());
    }
    if (heardChannels == 1)
        return 0;
    if (heardChannels == 2)
        return 1;
    return command.channel;
}

void AisMac::applyAssignment(const AisAssignment& assignment, int channel, int64_t slot)
{
    const auto mmsi = reporting->getMmsi();
    static constexpr int increments[] = {0, 1125, 375, 225, 125, 75, 45};
    for (size_t i = 0; i < assignment.getAssignmentsArraySize(); ++i) {
        const auto& group = assignment.getAssignments(i);
        if (group.destination != mmsi || group.increment >= std::size(increments))
            continue;
        clearPositionMigration();
        txMode = 0;
        assigned = true;
        assignmentExpiry = SIMTIME_ZERO;
        assignedSlotIncrement = increments[group.increment];
        assignedSlotFrames = 0;
        if (group.increment == 0) {
            const auto reports = std::clamp(((group.offset + 19) / 20) * 20, 20U, 600U);
            assignedInterval = SimTime(600.0 / reports);
            positionChannel = channel;
        }
        else {
            assignedInterval = aisBitTime(assignedSlotIncrement * AIS_BITS_PER_SLOT);
            // Class A retains autonomous slot selection when it already reports faster (A7-3.14).
            if (profile == CLASS_A) {
                const auto effectiveInterval = getReportingInterval();
                if (effectiveInterval < assignedInterval) {
                    assignedSlotIncrement = 0;
                    nominalPosition = std::min(nominalPosition, simTime() + effectiveInterval);
                    continue;
                }
            }
            positionChannel = channel;
            for (int band = 0; band < 2; ++band) {
                auto& releases = retiringSlots[band];
                for (const auto& entry : ownSlots[band])
                    releases.insert(entry.first);
                ownSlots[band].clear();
                if (announcedSlots[band] >= 0)
                    releases.insert(announcedSlots[band]);
            }
            announcedSlots = {-1, -1};
            firstAssignedSlot = slot + group.offset;
            nominalPosition = atSlot(firstAssignedSlot) - aisBitTime(AIS_BITS_PER_SLOT);
            assignedSlotFrames = intuniform(3, 7);
        }
    }
    if (assigned && scheduler->isScheduled()) {
        cancelEvent(scheduler);
        schedulePlan(simTime());
    }
}

void AisMac::applyGroupAssignment(const AisGroupAssignment& report)
{
    const auto own = reporting->getMotion();
    if (own.longitude < report.getSouthWestLongitude() * 1000 || own.longitude > report.getNorthEastLongitude() * 1000 ||
        own.latitude < report.getSouthWestLatitude() * 1000 || own.latitude > report.getNorthEastLatitude() * 1000 ||
        report.getMode() > 2 || report.getReportingInterval() > 11)
        return;
    const auto type = report.getStationType();
    if (type != 0 && !((type == 1 && profile == CLASS_A) || (type == 2 && profile != CLASS_A) ||
            (type == 4 && profile == CLASS_B_SO) || (type == 5 && isCarrierSense())))
        return;
    if (report.getShipType() != 0 && report.getShipType() != reporting->getShipType())
        return;
    const auto now = simTime();
    const auto code = report.getReportingInterval();
    if (code == 11 && profile != CLASS_A)
        return;
    const bool retainRate = (code == 9 || code == 10) && assigned;
    const bool startQuietTime = report.getQuietTime() != 0 && quietUntil <= now;
    if (retainRate && !startQuietTime && txMode == report.getMode())
        return;
    clearPositionMigration();
    static constexpr int intervals[] = {0, 600, 360, 180, 60, 30, 15, 10, 5};
    if (!retainRate) {
        if (code < std::size(intervals))
            assignedInterval = SimTime(intervals[code]);
        else if (code == 11)
            assignedInterval = SimTime(2);
        else if (code == 9) {
            assignedInterval = SIMTIME_ZERO;
            for (size_t i = 1; i < std::size(intervals); ++i) {
                if (SimTime(intervals[i]) < positionInterval) {
                    assignedInterval = SimTime(intervals[i]);
                    break;
                }
            }
        }
        else {
            assignedInterval = SIMTIME_ZERO;
            for (int i = std::size(intervals) - 1; i > 0; --i) {
                if (SimTime(intervals[i]) > positionInterval) {
                    assignedInterval = SimTime(intervals[i]);
                    break;
                }
            }
        }
        assignedSlotIncrement = 0;
        assignedSlotFrames = 0;
        assigned = true;
        assignmentExpiry = SIMTIME_ZERO;
    }
    txMode = report.getMode();
    if (startQuietTime)
        quietUntil = now + SimTime(60 * report.getQuietTime());
    else if (!retainRate && isCarrierSense() && assignedInterval > SIMTIME_ZERO)
        nominalPosition = now + SimTime(uniform(0, assignedInterval.dbl()));
    if (scheduler->isScheduled() && applicationAccess == BROADCAST_ITDMA && startQuietTime)
        reconsiderApplicationAccess();
    else if (scheduler->isScheduled()) {
        cancelEvent(scheduler);
        schedulePlan(now);
    }
}

namespace {

// 25 kHz simplex designators from RR Appendix 18 and M.1084-5 Annex 4.
int channelFrequency(int channel)
{
    if (channel == 2087)
        return NOMINAL_CHANNEL_A;
    if (channel == 2088)
        return NOMINAL_CHANNEL_B;
    const auto number = channel % 100;
    const bool lower = channel >= 1000 && channel < 1100;
    const bool upper = channel >= 2000 && channel < 2100;
    if (channel == number && (number == 6 || (number >= 8 && number <= 17) ||
            (number >= 67 && number <= 77) || number == 87 || number == 88))
        return number < 60 ? 156000000 + number * 50000 : 156025000 + (number - 60) * 50000;
    if (!lower && !upper)
        return 0;
    if (!((number >= 1 && number <= 28) || (number >= 60 && number <= 88)))
        return 0;
    const auto shipFrequency = number < 60 ? 156000000 + number * 50000 : 156025000 + (number - 60) * 50000;
    return shipFrequency + (upper ? 4600000 : 0);
}

} // namespace

const AisMac::Region *AisMac::findRegion(int longitude, int latitude) const
{
    // At a shared boundary the latest applicable command takes precedence.
    const auto now = simTime();
    for (auto region = regions.rbegin(); region != regions.rend(); ++region)
        if (now - region->received < SimTime(REGION_LIFETIME_SECONDS) &&
            longitude >= region->west * 1000 && longitude <= region->east * 1000 &&
            latitude >= region->south * 1000 && latitude <= region->north * 1000)
            return &*region;
    return nullptr;
}

void AisMac::rememberRegion(int west, int south, int east, int north, int channelA, int channelB, bool power)
{
    const auto first = channelFrequency(channelA);
    const auto second = channelFrequency(channelB);
    if (west < -108000 || east > 108000 || south < -54000 || north > 54000 ||
        west >= east || south >= north || first == 0 || second == 0 || first == second)
        return;
    regions.erase(std::remove_if(regions.begin(), regions.end(), [&](const Region& region) {
        return east > region.west && west < region.east && north > region.south && south < region.north;
    }), regions.end());
    if (regions.size() == 8) {
        auto position = reporting->getMotion();
        if (!hasPosition(position.longitude, position.latitude)) {
            position.longitude = (west + east) * 500;
            position.latitude = (south + north) * 500;
        }
        const auto distance = [&](const Region& region) {
            const auto longitude = std::clamp(position.longitude, region.west * 1000, region.east * 1000);
            const auto latitude = std::clamp(position.latitude, region.south * 1000, region.north * 1000);
            return distanceNm(position.longitude, position.latitude, longitude, latitude);
        };
        regions.erase(std::max_element(regions.begin(), regions.end(), [&](const Region& a, const Region& b) {
            return distance(a) < distance(b);
        }));
    }
    regions.push_back({west, south, east, north, {first, second}, power, simTime()});
    updateRegion();
}

void AisMac::updateRegion()
{
    const auto own = reporting->getMotion();
    const auto known = hasPosition(own.longitude, own.latitude);
    regions.erase(std::remove_if(regions.begin(), regions.end(), [&](const Region& region) {
        if (simTime() - region.received >= SimTime(REGION_LIFETIME_SECONDS))
            return true;
        if (!known)
            return false;
        const auto longitude = std::clamp(own.longitude, region.west * 1000, region.east * 1000);
        const auto latitude = std::clamp(own.latitude, region.south * 1000, region.north * 1000);
        return distanceNm(own.longitude, own.latitude, longitude, latitude) > 500;
    }), regions.end());
    std::array<int, 2> nextFrequencies{NOMINAL_CHANNEL_A, NOMINAL_CHANNEL_B};
    lowPower = false;
    if (const auto region = findRegion(own.longitude, own.latitude)) {
        nextFrequencies = region->frequencies;
        lowPower = region->lowPower;
    }
    if (frequencies != nextFrequencies) {
        const bool migrating = positionMigration || positionMigrationRequested || useMigratedReservations;
        clearPositionMigration();
        if (isCarrierSense())
            samplePower(simTime());
        for (int channel = 0; channel < 2; ++channel) {
            if (frequencies[channel] != nextFrequencies[channel]) {
                receivers[channel]->tune(Hz(nextFrequencies[channel]));
                announcedSlots[channel] = -1;
                if (migrating)
                    ownSlots[channel].clear();
                if (announcedStaticChannel == channel)
                    announcedStaticSlot = -1;
                noiseSamples[channel].clear();
            }
        }
        frequencies = nextFrequencies;
        if (scheduler->isScheduled() && applicationAccess == BROADCAST_ITDMA)
            reconsiderApplicationAccess();
        else if (scheduler->isScheduled() && scheduler->getKind() != PLAN) {
            cancelEvent(scheduler);
            schedulePlan(simTime());
        }
    }
}

std::unique_ptr<const ScalarNoise> AisMac::computePower(int channel, simtime_t start, simtime_t end) const
{
    const auto radio = receivers[channel];
    const auto medium = radio->getMedium();
    const auto position = radio->getAntenna()->getMobility()->getCurrentPosition();
    const std::unique_ptr<const IListening> listening(radio->getReceiver()->createListening(radio, start, end, position, position));
    const std::unique_ptr<const IInterference> interference(medium->computeInterference(radio, listening.get()));
    std::unique_ptr<const INoise> noise(medium->getAnalogModel()->computeNoise(listening.get(), interference.get()));
    const auto scalar = check_and_cast<const ScalarNoise *>(noise.get());
    noise.release();
    return std::unique_ptr<const ScalarNoise>(scalar);
}

void AisMac::samplePower(simtime_t now)
{
    if (now <= lastPowerSample || now < busyUntil)
        return;
    for (int channel = 0; channel < 2; ++channel) {
        auto& samples = noiseSamples[channel];
        const auto noise = computePower(channel, lastPowerSample, now);
        const math::Interval<simtime_t> window(math::Point<simtime_t>(lastPowerSample), math::Point<simtime_t>(now), 0b1, 0b0, 0b0);
        noise->getPower()->partition(window, [&](const auto& interval, const auto *powerFunction) {
            const auto end = std::get<0>(interval.getUpper());
            if (end > std::get<0>(interval.getLower())) {
                const auto power = powerFunction->getValue(interval.getLower());
                while (!samples.empty() && samples.back().power >= power)
                    samples.pop_back();
                samples.push_back({end, power});
            }
        });
        while (!samples.empty() && samples.front().end <= now - SimTime(60))
            samples.pop_front();
    }
    lastPowerSample = now;
}

} // namespace inet::ais

// SPDX-License-Identifier: LGPL-3.0-or-later

#include "ardora/linklayer/ais/AisMac.h"

#include "ardora/applications/ais/AisReporting.h"
#include "inet/common/lifecycle/ModuleOperations.h"
#include "inet/common/ModuleAccess.h"
#include "inet/common/ProtocolTag_m.h"
#include "inet/common/socket/SocketTag_m.h"
#include "inet/physicallayer/wireless/common/contract/packetlevel/IBackgroundNoise.h"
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

const simsignal_t evaluatedFrameSignal = cComponent::registerSignal("evaluatedFrame");
const simsignal_t occupancyFrequencyASignal = cComponent::registerSignal("occupancyFrequencyA");
const simsignal_t occupancyFrequencyBSignal = cComponent::registerSignal("occupancyFrequencyB");
const simsignal_t knownOccupiedSlotCountSignal = cComponent::registerSignal("knownOccupiedSlotCount");
const simsignal_t congestionStateChangedSignal = cComponent::registerSignal("congestionStateChanged");
const simsignal_t baseStationObservedSignal = cComponent::registerSignal("aisBaseStationObserved");

// M.1371-6 A2-3.2.2.8.3. A fixed report may need more than four stuffed
// bits. Direct UTC needs one bit for local timing and three for peer error.
// Preserve the entire 14-bit propagation allowance in both directions.
bool fitsDirectPosition(b length)
{
    return length + b(8 + 14 + 1 + 3) <= b(AIS_BITS_PER_SLOT);
}

bool isDirectPosition(const Ptr<const AisMessage>& message)
{
    if (const auto report = dynamicPtrCast<const AisClassAPositionReport>(message))
        return report->getMessageId() == 1 && (report->getCommunicationState() >> 17) == 0;
    if (const auto report = dynamicPtrCast<const AisClassBPositionReport>(message))
        return !report->getCarrierSense() && (report->getCommunicationState() >> 17) == 0;
    return false;
}

} // namespace

int AisMac::frameSlot(int64_t slot)
{
    const auto remainder = slot % AIS_SLOTS_PER_FRAME;
    return remainder < 0 ? remainder + AIS_SLOTS_PER_FRAME : remainder;
}

bool AisMac::hasPosition(int longitude, int latitude)
{
    return std::abs(longitude) <= 108000000 && std::abs(latitude) <= 54000000;
}

double AisMac::distanceNm(int fromLongitude, int fromLatitude, int toLongitude, int toLatitude)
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

void AisMac::handleStartOperation(LifecycleOperation *operation)
{
    synchronization = directUtc ? 0 : 3;
    synchronizationPeer = 0;
    synchronizationSource = SynchronizationSource::NONE;
    const auto epochOffset = directUtc ? std::fmod(par("utcEpoch").doubleValue(), 60.0) : 0;
    if (!std::isfinite(epochOffset))
        throw cRuntimeError("Invalid AIS utcEpoch");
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

void AisMac::handleParameterChange(const char *name)
{
    if (!initialized() || !isUp() || !name || strcmp(name, "silent") || profile == SCRIPTED)
        return;
    if (par("silent").boolValue()) {
        // Keep listening, including synchronization and the end of any burst already on air.
        cancelEvent(scheduler);
        cancelEvent(serviceTimer);
        for (const auto& job : serviceTransmissions)
            if (job.requestId && applicationSocket)
                indicate(*applicationSocket, job.operation, AIS_INTERRUPTED, *job.requestId);
        serviceTransmissions.clear();
        while (!applicationRequests.empty())
            finishBroadcast(AIS_INTERRUPTED);
        broadcastReservation.reset();
        ratdma.clear();
        clearPositionMigration();
        announcedSlots = {-1, -1};
        for (auto& allocations : ownSlots)
            allocations.clear();
        for (auto& allocations : retiringSlots)
            allocations.clear();
    }
    else if (!scheduler->isScheduled()) {
        nominalPosition = std::max(readyTime, simTime());
        entryUntil = nominalPosition + SimTime(60);
        sentFirstPosition = false;
        schedulePlan(nominalPosition);
    }
}

void AisMac::schedulePlan(simtime_t time)
{
    if (par("silent").boolValue())
        return;
    if (applicationAccess)
        finishBroadcast(AIS_INTERRUPTED);
    ratdma.clear();
    scheduler->setKind(PLAN);
    scheduleAt(std::max(time, simTime()), scheduler);
}

bool AisMac::tryTransmit(const Ptr<const AisMessage>& payload, int channel, int span, bool exactRfEnd,
    const CommunicationUpdate *update)
{
    if (par("silent").boolValue())
        return false;
    auto frame = encodeAisFrame(payload);
    const auto slot = slotAt(simTime());
    const bool switchingConflict = !isCarrierSense() && profile != SCRIPTED &&
        channel != lastOwnChannel && std::abs(slot - lastOwnSlot) <= 1;
    const bool directPosition = directUtc && span == 1 &&
        ((profile == CLASS_A && payload->getMessageId() == 1) ||
         (profile == CLASS_B_SO && payload->getMessageId() == 18));
    const bool fits = directPosition ? fitsDirectPosition(frame->getChunkLength()) :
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

AisSlotMap::Reception AisMac::getSlotReception(int frequency, simtime_t start) const
{
    const auto slot = slotAt(start);
    return slot <= slotAt(simTime()) - AIS_SLOTS_PER_FRAME ? AisSlotMap::Reception::NONE : slots.getReception(frequency, slot);
}

void AisMac::receiveFrame(Packet *packet)
{
    const auto channel = packet->getArrivalGate()->getIndex();
    const auto timing = packet->getTag<SignalTimeInd>();
    const auto physicalBand = packet->findTag<SignalBandInd>();
    auto message = decodeAisFrame(*packet);
    const auto start = timing->getStartTime();
    const auto end = timing->getEndTime();
    const auto first = slotAt(start + aisBitTime(3));
    int span = 1;
    // A heavily stuffed direct UTC report still occupies just the announced slot.
    if (!(message && isDirectPosition(message) && fitsDirectPosition(packet->getDataLength()))) {
        while (span <= 5 && !fitsAisSlots(packet->getDataLength(), span, false))
            ++span;
    }
    double rssi = 0, background = 0;
    if (!message) {
        // SignalPowerInd includes interference. Obtain the background alone
        // from the same listening band, so a collision cannot raise its own threshold.
        const auto power = packet->findTag<SignalPowerInd>();
        const auto radio = receivers[channel];
        const auto noiseSource = radio->getMedium()->getBackgroundNoise();
        if (power && noiseSource && end > start) {
            const auto position = radio->getAntenna()->getMobility()->getCurrentPosition();
            const std::unique_ptr<const IListening> listening(radio->getReceiver()->createListening(radio, start, end, position, position));
            const std::unique_ptr<const INoise> noise(noiseSource->computeNoise(listening.get()));
            if (noise) {
                rssi = power->getPower().get();
                background = noise->computeMinPower(start, end).get();
            }
        }
    }
    const auto receivedHz = physicalBand ? physicalBand->getCenterFrequency().get() : 0;
    const int frequency = std::isfinite(receivedHz) && receivedHz > 0 ? int(receivedHz) : frequencies[channel];
    if (span <= 5)
        slots.recordReception(frequency, first, span, bool(message), rssi, background);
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
    if (physicalBand && std::isfinite(receivedHz) && receivedHz > 0 &&
        std::isfinite(physicalBand->getBandwidth().get()) && physicalBand->getBandwidth().get() > 0) {
        reportBand->setCenterFrequency(physicalBand->getCenterFrequency());
        reportBand->setBandwidth(physicalBand->getBandwidth());
    }
    else
        reportBand->setCenterFrequency(Hz(frequencies[channel]));
    report->addTag<SignalTimeInd>()->setStartTime(timing->getStartTime());
    report->getTagForUpdate<SignalTimeInd>()->setEndTime(timing->getEndTime());
    const auto id = message->getMessageId();
    const bool serviceMessage = id == 6 || id == 7 || id == 8 || id == 10 || id == 11 || id == 12 || id == 13 || id == 14 || id == 15 || id == 21;
    if (serviceMessage && profile != SCRIPTED) {
        const auto limit = isCarrierSense() ? 1 : 5;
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
    const bool affectsAllocations = id <= 4 || serviceMessage || id == 18 || id == 20;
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
    else if (const auto report = dynamicPtrCast<const AisUtcResponse>(message)) {
        peer.longitude = report->getLongitude();
        peer.latitude = report->getLatitude();
        state = report->getCommunicationState();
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
        const int previousCount = peer.heardCount;
        if (!itdma && timeout >= 3 && timeout % 2)
            peer.heardCount = submessage;
        if (message->getRepeatIndicator() == 0) {
            peer.arrival = arrival;
            peer.reportedSlot = !itdma && (timeout == 2 || timeout == 4 || timeout == 6) ? submessage : -1;
            // A2-3.1.1.3–4. A silent but still qualified peer can overtake
            // the current clock. Select the winner before adjusting phase.
            if (synchronizationPeer && synchronizationPeer == message->getMmsi() &&
                (qualifySource(peer) > synchronizationSource || peer.heardCount < previousCount))
                clearSynchronizationSource();
            else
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
        if ((isMobile() || profile == SHORE) && (isCarrierSense() || (peer.base &&
                distanceNm(own.longitude, own.latitude, peer.baseLongitude, peer.baseLatitude) <= 120))) {
            for (size_t i = 0; i < report->getReservationsArraySize(); ++i) {
                const auto& reservation = report->getReservations(i);
                if (reservation.slotCount == 0 || reservation.slotCount > 5)
                    continue;
                const auto step = reservation.increment == 0 ? AIS_SLOTS_PER_FRAME : reservation.increment;
                const auto limit = slot + reservation.timeoutMinutes * AIS_SLOTS_PER_FRAME;
                for (auto block = slot + reservation.offset; block < limit; block += step)
                    slots.reserve(frequency, block, reservation.slotCount, message->getMmsi(), true, false, true);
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
        // The assigned scheduler stores a centre. Autonomous entry expects
        // the opening of the next window, including the early half.
        if (profile == CLASS_A && assignedSlotIncrement == 0 && positionInterval <= SimTime(30))
            nominalPosition -= positionInterval / 10;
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

// SPDX-License-Identifier: LGPL-3.0-or-later

#include "ardora/linklayer/vdes/asm/AsmMac.h"
#include "ardora/linklayer/vdes/asm/AsmCarrierSense.h"

#include <algorithm>

#include "inet/common/ProtocolTag_m.h"
#include "inet/common/lifecycle/ModuleOperations.h"
#include "inet/common/socket/SocketTag_m.h"
#include "ardora/applications/ais/AisNmeaEncoder.h"
#include "ardora/linklayer/ais/AisMessageSerializer.h"
#include "ardora/linklayer/vdes/VdesTransmissionCoordinator.h"
#include "ardora/linklayer/vdes/asm/AsmDeliveryMessageSerializer.h"
#include "ardora/linklayer/vdes/asm/AsmFrameCodec.h"
#include "ardora/linklayer/vdes/asm/AsmMessageSerializer.h"
#include "ardora/linklayer/vdes/asm/AsmMitdmaMessageSerializer.h"
#include "inet/physicallayer/wireless/common/analogmodel/scalar/ScalarReceptionAnalogModel.h"
#include "inet/physicallayer/wireless/common/contract/packetlevel/IRadioMedium.h"
#include "inet/physicallayer/wireless/common/contract/packetlevel/SignalTag_m.h"
#include "ardora/physicallayer/wireless/vdes/VdesPhyMode.h"

namespace inet::vdes::asm_ {

using namespace physicallayer;
using namespace units::values;

Define_Module(AsmMac);

namespace {

const std::array<Hz, 2> frequencies{Hz(161950000), Hz(162000000)};
const simsignal_t transmissionEndedSignal = cComponent::registerSignal("transmissionEnded");
const simsignal_t baseStationObservedSignal = cComponent::registerSignal("aisBaseStationObserved");
const simsignal_t reportReceivedSignal = cComponent::registerSignal("reportReceived");
const simsignal_t encapsulatedVdmSignal = cComponent::registerSignal("encapsulatedVdm");

// M.2092-2 A3-7.3 limits Message 0 to these seven AIS types.
bool canEncapsulate(unsigned id)
{
    return id == 6 || id == 8 || id == 12 || id == 14 || id == 21 || id == 25 || id == 26;
}

using Mitdma = AsmMitdmaMessageSerializer;

} // namespace

AsmMac::AsmMac() = default;

AsmMac::~AsmMac()
{
    cancelAndDelete(noiseSampler);
    cancelAndDelete(scheduler);
    cancelAndDelete(fixedScheduler);
    cancelAndDelete(mitdmaScheduler);
    cancelAndDelete(ackScheduler);
}

void AsmMac::initialize(int stage)
{
    if (stage == INITSTAGE_LOCAL) {
        clock = VdesSlotClock(par("utcEpochSeconds").intValue());
        const auto id = par("sourceId").intValue();
        if (id <= 0 || static_cast<uint64_t>(id) > UINT32_MAX)
            throw cRuntimeError("ASM sourceId must fit the nonzero 32-bit wire identifier");
        sourceId = id;
        channelEnabled = {par("asm1Enabled").boolValue(), par("asm2Enabled").boolValue()};
        if (!channelEnabled[0] && !channelEnabled[1])
            throw cRuntimeError("At least one ASM channel must be enabled");
        shore = par("shore").boolValue();
        const auto period = par("periodicIntervalSlots").intValue();
        if (period < 0 || period > Mitdma::MAX_PERIOD)
            throw cRuntimeError("ASM periodicIntervalSlots must be between 0 and %d", Mitdma::MAX_PERIOD);
        periodicInterval = period;
        const auto reportingPath = par("reportingModule").stdstringValue();
        if (!reportingPath.empty())
            motionProvider = check_and_cast<ais::IAisMotionProvider *>(getModuleByPath(reportingPath.c_str()));
        const auto relayPath = par("aisRelayModule").stdstringValue();
        if (!relayPath.empty()) {
            auto reporting = getModuleByPath(relayPath.c_str());
            reporting->subscribe(reportReceivedSignal, this);
        }
        maximumArrivalMargin = par("maximumArrivalMargin");
        if (maximumArrivalMargin < SIMTIME_ZERO)
            throw cRuntimeError("ASM maximumArrivalMargin cannot be negative");
        for (auto& frames : sessionFrames)
            frames.fill(INT64_MIN);
        loadFixedSchedule();
        auto port = getModuleByPath(par("radioPortModule"));
        const auto coordinatorPath = par("transmissionCoordinatorModule").stdstringValue();
        if (!coordinatorPath.empty()) {
            coordinator = check_and_cast<VdesTransmissionCoordinator *>(getModuleByPath(coordinatorPath.c_str()));
            getParentModule()->subscribe(baseStationObservedSignal, this);
        }
        auto tx = port->getSubmodule("transmitter");
        transmitter = check_and_cast<IRadio *>(tx);
        tx->subscribe(transmissionEndedSignal, this);
        for (int channel = 0; channel < 2; channel++)
            receivers[channel] = check_and_cast<IRadio *>(gate("receiveIn", channel)->getPathStartGate()->getOwnerModule());
        detectionPower = W(std::pow(10, (port->par("sensitivity").doubleValueInUnit("dBm") - 30) / 10));
        if (par("carrierSense").boolValue()) {
            carrierSense = std::make_unique<AsmCarrierSense>();
            noiseSampler = new cMessage("ASM noise sampling");
        }
        scheduler = new cMessage("ASM access");
        scheduler->setSchedulingPriority(VdesTransmissionCoordinator::ASM_ACCESS_PRIORITY);
        fixedScheduler = new cMessage("ASM fixed access");
        fixedScheduler->setSchedulingPriority(VdesTransmissionCoordinator::ASM_ACCESS_PRIORITY);
        mitdmaScheduler = new cMessage("ASM MITDMA access");
        mitdmaScheduler->setSchedulingPriority(VdesTransmissionCoordinator::ASM_ACCESS_PRIORITY);
        ackScheduler = new cMessage("ASM acknowledgment access");
        ackScheduler->setSchedulingPriority(VdesTransmissionCoordinator::ASM_ACCESS_PRIORITY);
    }
    else if (stage == INITSTAGE_LINK_LAYER)
        check_and_cast<cComponent *>(const_cast<IRadioMedium *>(transmitter->getMedium()))->subscribe(IRadioMedium::signalArrivalStartedSignal, this);
    OperationalBase::initialize(stage);
}

bool AsmMac::isInitializeStage(int stage) const
{
    return stage == INITSTAGE_LINK_LAYER;
}

bool AsmMac::isModuleStartStage(int stage) const
{
    return stage == ModuleStartOperation::STAGE_LINK_LAYER;
}

bool AsmMac::isModuleStopStage(int stage) const
{
    return stage == ModuleStopOperation::STAGE_LINK_LAYER;
}

void AsmMac::handleStartOperation(LifecycleOperation *)
{
    start();
}

void AsmMac::handleStopOperation(LifecycleOperation *)
{
    stop(true);
}

void AsmMac::handleCrashOperation(LifecycleOperation *)
{
    stop(false);
}

void AsmMac::start()
{
    // M.2092-2 A3-4.5.7.6. Listen for a full minute before autonomous access.
    readyTime = simTime() + SimTime(60);
    if (carrierSense) {
        carrierSense->reset(simTime());
        scheduleAt(clock.atSlot(clock.slotAt(simTime()) + 1), noiseSampler);
    }
    resetAttempt();
    for (auto& slots : observedSlots)
        slots.clear();
    for (auto& peers : observedPeers)
        peers.clear();
    remoteBlocks.clear();
    mitdmaReservations.clear();
    receivedChains.clear();
    repeatedChains.clear();
    addressedChains.clear();
    scheduleFixed(clock.slotAt(simTime()));
}

void AsmMac::stop(bool notify)
{
    cancelEvent(scheduler);
    cancelEvent(fixedScheduler);
    if (noiseSampler)
        cancelEvent(noiseSampler);
    addressedChains.clear();
    interruptSocket(notify);
    cancelEvent(ackScheduler);
    socketId = -1;
    if (occupiedChannel != -1) {
        applyQuietTime(occupiedChannel, occupiedUntil, occupiedSlots);
        occupiedChannel = -1;
    }
    resetAttempt();
}

void AsmMac::handleMessageWhenUp(cMessage *message)
{
    if (message == fixedScheduler)
        handleFixedTimer();
    else if (message == mitdmaScheduler)
        handleMitdmaTimer();
    else if (message == ackScheduler)
        handleAckTimer();
    else if (message == noiseSampler) {
        carrierSense->sample(receivers, simTime());
        scheduleAt(clock.atSlot(clock.slotAt(simTime()) + 1), noiseSampler);
    }
    else if (message == scheduler)
        handleAccessTimer();
    else if (message->arrivedOn("appIn"))
        handleRequest(check_and_cast<AsmServiceRequest *>(message));
    else
        receiveFrame(check_and_cast<Packet *>(message));
}

void AsmMac::indicate(int socket, AsmServiceOperation operation, AsmServiceResult result, uint64_t requestId)
{
    if (!gate("appOut")->isConnected())
        return;
    auto indication = new AsmServiceIndication("ASM service outcome");
    indication->addTag<SocketInd>()->setSocketId(socket);
    indication->addTag<PacketProtocolTag>()->setProtocol(&asmProtocol);
    indication->setOperation(operation);
    indication->setResult(result);
    indication->setRequestId(requestId);
    send(indication, "appOut");
}

void AsmMac::interruptSocket(bool notify)
{
    periodicOpportunity.reset();
    finishMitdma(ASM_INTERRUPTED, notify);
    cancelEvent(mitdmaScheduler);
    if (transmitting) {
        completeSubmission(*transmitting, ASM_INTERRUPTED, notify);
        transmitting.reset();
    }
    for (const auto& submission : queue)
        completeSubmission(submission, ASM_INTERRUPTED, notify);
    queue.clear();
    for (const auto& pending : pendingAcknowledgments)
        completeSubmission(pending.request, ASM_INTERRUPTED, notify);
    pendingAcknowledgments.clear();
    scheduleAck();
}

void AsmMac::handleRequest(AsmServiceRequest *message)
{
    const std::unique_ptr<AsmServiceRequest> owned(message);
    const auto socket = message->getTag<SocketReq>()->getSocketId();
    if (message->getOperation() == ASM_BIND) {
        const auto result = socketId == -1 ? ASM_SUCCESS : ASM_ALREADY_BOUND;
        if (result == ASM_SUCCESS)
            socketId = socket;
        indicate(socket, ASM_BIND, result);
        return;
    }
    if (socket != socketId) {
        indicate(socket, message->getOperation(), ASM_NOT_BOUND, message->getRequestId());
        return;
    }
    if (message->getOperation() == ASM_CLOSE) {
        interruptSocket(true);
        resetAttempt();
        socketId = -1;
        cancelEvent(scheduler);
        scheduleFixed(clock.slotAt(simTime()));
        indicate(socket, ASM_CLOSE, ASM_SUCCESS);
        return;
    }

    const auto requestId = message->getRequestId();
    const auto expiry = message->getExpiry();
    const auto type = message->getMessageId();
    const auto addressed = type == 3 || type == 4;
    const auto scheduled = type == 1 || type == 3;
    const auto destination = message->getDestinationId();
    const bool duplicated = (transmitting && transmitting->id == requestId) ||
        (activeChain && activeChain->request.id == requestId) ||
        std::any_of(queue.begin(), queue.end(), [socket, requestId](const Submission& request) {
            return request.socketId == socket && request.id == requestId;
        }) || std::any_of(pendingAcknowledgments.begin(), pendingAcknowledgments.end(),
            [requestId](const PendingAcknowledgment& pending) { return pending.request.id == requestId; });
    if (duplicated || expiry < SIMTIME_ZERO || type == 5 || type > 6 ||
        (type == 0 && (message->getEncapsulatedMessageId() != 8 || sourceId >= (1u << 30))) ||
        ((type == 0 || type == 2) && message->getCoded()) ||
        (message->getRequireDesignatedAccess() && type != 2) ||
        (message->getRecurring() && (type != 1 || periodicInterval == 0 || message->getRepeatScheduledBroadcast())) ||
        (message->getRepeatScheduledBroadcast() && type != 1) ||
        (addressed && (destination == 0 || destination == sourceId)) ||
        (type == 6 && !isAsmGeographicAreaValid(message->getGeographicArea()))) {
        indicate(socket, ASM_BROADCAST, ASM_INVALID_DATA, requestId);
        return;
    }
    if (expiry != SIMTIME_ZERO && expiry <= simTime()) {
        indicate(socket, ASM_BROADCAST, ASM_EXPIRED, requestId);
        return;
    }
    if (scheduled || addressed || type == 6) {
        Submission submission{socket, requestId, message->getPriority(), expiry, nullptr, false, message->getRecurring(), {}};
        submission.type = type;
        submission.destination = destination;
        submission.repeat = message->getRepeatScheduledBroadcast();
        if (!(scheduled ? prepareMitdma(submission, *message) : prepareDelivery(submission, *message))) {
            indicate(socket, ASM_BROADCAST, ASM_FRAME_TOO_LONG, requestId);
            return;
        }
        queue.push_back(std::move(submission));
        scheduleNext(simTime());
        return;
    }
    const auto nowSlot = clock.slotAt(simTime());
    const bool fixed = type == 2 && (nowSlot >= fixedStart || message->getRequireDesignatedAccess()) &&
                       hasFixedOpportunity(nowSlot);
    if (message->getRequireDesignatedAccess() && !fixed) {
        indicate(socket, ASM_BROADCAST, ASM_INVALID_DATA, requestId);
        return;
    }

    const auto size = message->getApplicationDataArraySize();
    const auto overhead = type == 2 ? AsmMessageSerializer::APPLICATION_ID_BITS : 56;
    if (size > static_cast<size_t>((AsmMessageSerializer::MAX_APPLICATION_BITS - overhead) / 8)) {
        indicate(socket, ASM_BROADCAST, ASM_FRAME_TOO_LONG, requestId);
        return;
    }
    auto frame = makeShared<AsmBroadcastMessage>();
    frame->setMessageId(type);
    frame->setSourceId(sourceId);
    frame->setSessionId(nextSessionId++ % 64);
    frame->setChunkLength(b(AsmMessageSerializer::HEADER_BITS + overhead + size * 8));
    if (type == 2)
        setApplicationData(*frame, *message);
    else {
        // M.2092-2 Table 26 carries the AIS payload without the AIS PHY framing.
        auto inner = makeShared<ais::AisBinaryBroadcast>();
        inner->setMmsi(sourceId);
        inner->setDac(message->getApplicationId() >> 6);
        inner->setFi(message->getApplicationId() & 63);
        inner->setApplicationDataArraySize(size);
        inner->setChunkLength(b(overhead + size * 8));
        for (size_t i = 0; i < size; i++)
            inner->setApplicationData(i, message->getApplicationData(i));
        MemoryOutputStream stream;
        Chunk::serialize(stream, inner);
        std::vector<bool> bits;
        stream.copyData(bits);
        frame->setPayloadBitsArraySize(bits.size());
        for (size_t i = 0; i < bits.size(); i++)
            frame->setPayloadBits(i, bits[i]);
    }
    queue.push_back({socket, requestId, message->getPriority(), expiry, encodeAsmFrame(frame), fixed, false, {}, static_cast<uint8_t>(type)});
    scheduleNext(simTime());
    if (fixed)
        scheduleFixed(clock.slotAt(simTime()));
}

void AsmMac::receiveFrame(Packet *packet)
{
    const std::unique_ptr<Packet> owned(packet);
    const auto channel = packet->getArrivalGate()->getIndex();
    if (!channelEnabled[channel])
        return;
    if (const auto scheduled = decodeAsmMitdmaFrame(*packet)) {
        if (scheduled->getSourceId() != sourceId) {
            const auto reception = packet->getTag<SignalTimeInd>();
            const auto slot = clock.slotAt(reception->getStartTime());
            const auto span = getVdesPhyMode(packet->peekAtFront<BytesChunk>(B(1))->getByte(0)).slots;
            observedPeers[channel][scheduled->getSourceId()] = slot;
            receiveMitdma(scheduled, channel, slot, span);
        }
        return;
    }
    if (const auto delivery = decodeAsmDeliveryFrame(*packet)) {
        if (delivery->getSourceId() != sourceId) {
            const auto start = packet->getTag<SignalTimeInd>()->getStartTime();
            observedPeers[channel][delivery->getSourceId()] = clock.slotAt(start);
            receiveDelivery(delivery, channel, start);
        }
        return;
    }
    if (const auto management = decodeAsmFatdmaFrame(*packet)) {
        if (management->getSourceId() != sourceId && coordinator != nullptr)
            observeFatdma(*management, clock.slotAt(packet->getTag<SignalTimeInd>()->getStartTime()));
        return;
    }
    const auto frame = decodeAsmFrame(1, *packet);
    if (!frame || frame->getSourceId() == sourceId)
        return;
    observedPeers[channel][frame->getSourceId()] = clock.slotAt(packet->getTag<SignalTimeInd>()->getStartTime());
    Ptr<const Chunk> payload = frame;
    const Protocol *protocol = &asmProtocol;
    if (frame->getMessageId() == 0) {
        std::vector<bool> bits(frame->getPayloadBitsArraySize());
        for (size_t i = 0; i < bits.size(); i++)
            bits[i] = frame->getPayloadBits(i);
        const Packet inner("ASM encapsulated payload", makeShared<BitsChunk>(bits));
        const auto message = ais::decodeAisPayload(inner);
        if (!message || !canEncapsulate(message->getMessageId()))
            return;
        // Presentation output is independent of an application socket binding.
        for (const auto& sentence : ais::AisNmeaEncoder::encode(bits, false, channel ? 'B' : 'A', 0))
            emit(encapsulatedVdmSignal, sentence.c_str());
        payload = message;
        protocol = &ais::aisProtocol;
    }
    deliverFrame(frame->getMessageId() == 0 ? "ASM Message 0" : "ASM Message 2", payload, *protocol, channel);
}

void AsmMac::deliverFrame(const char *name, const Ptr<const Chunk>& payload, const Protocol& protocol, int channel)
{
    if (socketId == -1 || !gate("appOut")->isConnected())
        return;
    auto indication = new Packet(name, payload);
    indication->addTag<SocketInd>()->setSocketId(socketId);
    indication->addTag<PacketProtocolTag>()->setProtocol(&protocol);
    const auto band = indication->addTag<SignalBandInd>();
    band->setCenterFrequency(frequencies[channel]);
    band->setBandwidth(getVdesPhyMode(1).bandwidth);
    send(indication, "appOut");
}

bool AsmMac::hasEquipmentCommitment(simtime_t start, simtime_t end) const
{
    if (!isUp() || start >= end)
        return false;
    const auto overlaps = [&](int64_t slot, int span) {
        return clock.atSlot(slot) < end && start < clock.atSlot(slot + span);
    };
    // A selected ASM candidate retains its priority over TER and SAT until
    // the sensing decision or RF admission. AIS can still preempt it.
    if (accessPhase != AccessPhase::SELECT && overlaps(*candidates.begin(), attemptSpan))
        return true;
    if (fixedScheduler->isScheduled() && overlaps(clock.slotAt(fixedScheduler->getArrivalTime()), 1))
        return true;
    if (periodicOpportunity && overlaps(periodicOpportunity->slot, 1) &&
        std::any_of(queue.begin(), queue.end(), [](const Submission& value) { return value.recurring; }))
        return true;
    if (activeChain) {
        const auto& chain = *activeChain;
        for (size_t i = chain.current; i < chain.blocks.size(); i++)
            if (chain.block(i).slot != -1 && overlaps(chain.block(i).slot, getVdesPhyMode(chain.block(i).linkId).slots))
                return true;
    }
    for (const auto& pending : pendingAcknowledgments)
        if (pending.slot != -1 && overlaps(pending.slot, 1))
            return true;
    for (const auto& entry : addressedChains)
        if (entry.second.returnSlot != -1 && !entry.second.replied && overlaps(entry.second.returnSlot, 1))
            return true;
    return false;
}

AsmMac::EquipmentSlotState AsmMac::getEquipmentSlotState(int channel, simtime_t start, simtime_t end) const
{
    if (!isUp() || !channelEnabled.at(channel) || start >= end)
        return EquipmentSlotState::FREE;
    const auto first = clock.slotAt(start);
    const auto last = clock.slotAt(end - SimTime::fromRaw(1));
    auto state = EquipmentSlotState::FREE;
    for (auto slot = first; slot <= last; slot++) {
        if (isFatdmaExcluded(slot) || isMitdmaExcluded(slot))
            return EquipmentSlotState::UNAVAILABLE;
        if (!isCandidateFree(channel, slot))
            state = EquipmentSlotState::AVAILABLE;
    }
    return state;
}

bool AsmMac::hasAllowance(int channel, int64_t slot, int span, bool retry) const
{
    if (shore && !retry)
        return true;
    const auto& history = retry ? retransmittedSlots[channel] : transmittedSlots[channel];
    const auto limit = retry ? MAX_RETRY_SLOTS : MAX_ORDINARY_SLOTS;
    for (int i = 0; i < span; i++) {
        const auto first = std::lower_bound(history.begin(), history.end(), slot + i - WINDOW_SLOTS + 1);
        if (std::distance(first, history.end()) + i + 1 > limit)
            return false;
    }
    return true;
}

bool AsmMac::startTransmission(const Ptr<const BytesChunk>& frame, int channel, int64_t slot, bool retry)
{
    const auto& mode = getVdesPhyMode(frame->getByte(0));
    ageSlots(channel, slot);
    // A delayed Link 1 burst crosses the next boundary. Charge every slot
    // touched by the RF interval, as the receiving station does on arrival.
    const auto rfEnd = simTime() + mode.getDuration();
    const int slotsUsed = carrierSense && simTime() > clock.atSlot(slot) ?
        clock.slotAt(rfEnd - SimTime::fromRaw(1)) - slot + 1 : mode.slots;
    if (!hasAllowance(channel, slot, slotsUsed, retry))
        return false;
    if (coordinator != nullptr && !coordinator->admit(VdesTransmissionCoordinator::Service::ASM, simTime(), rfEnd))
        return false;
    const auto type = frame->getByte(1) >> 4;
    static const char *names[] = {"ASM broadcast", "ASM Message 1", "ASM broadcast", "ASM Message 3",
        "ASM Message 4", "ASM Message 5", "ASM Message 6", "ASM Message 7"};
    auto packet = new Packet(names[type], frame);
    packet->addTag<PacketProtocolTag>()->setProtocol(&asmProtocol);
    const auto band = packet->addTag<SignalBandReq>();
    band->setCenterFrequency(frequencies[channel]);
    band->setBandwidth(mode.bandwidth);
    packet->addTag<SignalPowerReq>()->setPower(W(par("transmitPower").doubleValueInUnit("W")));
    occupiedChannel = channel;
    occupiedSlots = slotsUsed;
    occupiedUntil = rfEnd;
    if (retry || !shore) {
        auto& history = retry ? retransmittedSlots[channel] : transmittedSlots[channel];
        for (int i = 0; i < slotsUsed; i++)
            history.push_back(slot + i);
    }
    resetAttempt();
    send(packet, "transmitOut");
    return true;
}

void AsmMac::completeTransmission()
{
    if (occupiedChannel == -1)
        return;
    lastSentChannel = occupiedChannel;
    occupiedChannel = -1;
    if (activeChain) {
        if (activeChain->current + 1 < activeChain->blocks.size()) {
            activeChain->current++;
            scheduleMitdma();
            return;
        }
        finishMitdma(ASM_SUCCESS, true);
    }
    else
        applyQuietTime(lastSentChannel, simTime(), occupiedSlots);
    if (transmitting) {
        if (transmitting->type == 4)
            awaitAcknowledgment(std::move(*transmitting), 1, -1);
        else
            completeSubmission(*transmitting, ASM_SUCCESS, true);
        transmitting.reset();
    }
    scheduleMitdma();
    scheduleNext(quietUntil);
    scheduleFixed(clock.slotAt(quietUntil));
}

double AsmMac::channelLoadPercentAt(int channel, int64_t lastSlot) const
{
    // At arrival start we record the whole burst, including any future slots.
    // A read between arrivals must also exclude history that has aged out.
    const auto& slots = observedSlots.at(channel);
    const auto first = slots.lower_bound(lastSlot - WINDOW_SLOTS + 1);
    return 100.0 * std::distance(first, slots.upper_bound(lastSlot)) / WINDOW_SLOTS;
}

void AsmMac::applyQuietTime(int channel, simtime_t end, int slotsUsed)
{
    const auto slot = clock.slotAt(end);
    ageSlots(channel, slot);
    const auto load = channelLoadPercentAt(channel, slot);
    // M.2092-2 Table 21. Exact bounds 10% and 30% share multiplier two.
    const auto multiplier = load < 10 ? 1 : load <= 30 ? 2 : 3;
    quietUntil = std::max(quietUntil, end + SimTime(multiplier * slotsUsed));
}

void AsmMac::ageSlots(int channel, int64_t newest)
{
    const auto cutoff = newest - WINDOW_SLOTS + 1;
    auto& sent = transmittedSlots[channel];
    while (!sent.empty() && sent.front() < cutoff)
        sent.pop_front();
    auto& retried = retransmittedSlots[channel];
    while (!retried.empty() && retried.front() < cutoff)
        retried.pop_front();
    auto& observed = observedSlots[channel];
    observed.erase(observed.begin(), observed.lower_bound(cutoff));
    auto& peers = observedPeers[channel];
    for (auto it = peers.begin(); it != peers.end();)
        it = it->second < cutoff ? peers.erase(it) : std::next(it);
    for (auto it = addressedIdHolds.begin(); it != addressedIdHolds.end();)
        it = it->second <= simTime() ? addressedIdHolds.erase(it) : std::next(it);
}

void AsmMac::recordArrival(const IReception& reception)
{
    const auto radio = reception.getReceiverRadio();
    const auto it = std::find(receivers.begin(), receivers.end(), radio);
    if (it == receivers.end() || radio->getRadioMode() != IRadio::RADIO_MODE_RECEIVER)
        return;
    const int channel = std::distance(receivers.begin(), it);
    const auto analog = dynamic_cast<const ScalarReceptionAnalogModel *>(reception.getAnalogModel());
    if (analog == nullptr || analog->getCenterFrequency() != frequencies[channel] ||
        analog->getBandwidth() != getVdesPhyMode(1).bandwidth || analog->getPower() < detectionPower)
        return;
    const auto first = clock.slotAt(reception.getStartTime());
    const auto last = clock.slotAt(reception.getEndTime() - SimTime::fromRaw(1));
    ageSlots(channel, first);
    for (auto slot = first; slot <= last; slot++)
        observedSlots[channel].insert(slot);
}

void AsmMac::relayAis(const Packet& packet)
{
    const auto message = packet.peekAtFront<ais::AisMessage>();
    if (!canEncapsulate(message->getMessageId()) || message->getMmsi() == sourceId ||
        message->getRepeatIndicator() == 3 || packet.getDataLength() > b(AsmMessageSerializer::MAX_APPLICATION_BITS))
        return;
    auto bits = packet.peekDataAsBits()->getBits();
    // Table 81 of M.1371-6 ends with a selector and 19 state bits.
    if (message->getMessageId() == 26)
        std::fill(bits.end() - 20, bits.end(), false);
    auto frame = makeShared<AsmBroadcastMessage>();
    frame->setMessageId(0);
    frame->setSourceId(sourceId);
    frame->setSessionId(nextSessionId++ % 64);
    frame->setRepeatIndicator(message->getRepeatIndicator() + 1);
    frame->setChunkLength(b(AsmMessageSerializer::HEADER_BITS + bits.size()));
    frame->setPayloadBitsArraySize(bits.size());
    for (size_t i = 0; i < bits.size(); ++i)
        frame->setPayloadBits(i, bits[i]);
    queue.push_back({-1, 0, 0, SIMTIME_ZERO, encodeAsmFrame(frame), false, false, {}, 0});
    scheduleNext(simTime());
}

void AsmMac::receiveSignal(cComponent *, simsignal_t signal, cObject *value, cObject *)
{
    Enter_Method_Silent();
    if (!isUp())
        return;
    if (signal == reportReceivedSignal)
        relayAis(*check_and_cast<const Packet *>(value));
    else if (signal == transmissionEndedSignal)
        completeTransmission();
    else if (signal == IRadioMedium::signalArrivalStartedSignal)
        recordArrival(*check_and_cast<const IReception *>(value));
}

void AsmMac::receiveSignal(cComponent *, simsignal_t signal, intval_t value, cObject *)
{
    Enter_Method_Silent();
    if (isUp() && signal == baseStationObservedSignal && coordinator->hasNearbyAisBase(value))
        for (auto& block : remoteBlocks)
            if (block.source == value)
                block.qualified = true;
}

} // namespace inet::vdes::asm_

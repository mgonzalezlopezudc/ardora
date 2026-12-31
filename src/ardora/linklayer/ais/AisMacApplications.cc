// SPDX-License-Identifier: LGPL-3.0-or-later

#include "ardora/linklayer/ais/AisMac.h"

#include "ardora/applications/ais/AisReporting.h"
#include "inet/common/ProtocolTag_m.h"
#include "inet/common/socket/SocketTag_m.h"

#include <algorithm>

namespace inet::ais {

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
        else if (par("silent").boolValue())
            indicate(socketId, operation, AIS_NOT_READY, request->getRequestId());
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
        sampleCarrierSenseSlots(job.candidates);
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
            job.payload->getMessageId() == 5 || job.payload->getMessageId() == 11 ||
            job.payload->getMessageId() == 18 || job.payload->getMessageId() == 24)) {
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
    if (simTime() < readyTime || par("silent").boolValue())
        return;
    const auto own = reporting->getMmsi();
    if (const auto inquiry = dynamicPtrCast<const AisUtcInquiry>(message)) {
        if (inquiry->getDestination() == own && (profile == CLASS_A || profile == CLASS_B_SO))
            queueService(reporting->makeReport(11, 0, 0, false, false, assigned, lowPower, profile == CLASS_A), channel);
        return;
    }
    if (const auto addressed = dynamicPtrCast<const AisAddressedMessage>(message)) {
        if (addressed->getDestination() != own || (isCarrierSense() && message->getMessageId() == 6))
            return;
        // M.1371-6 A7-3.5 acknowledges VHF link reception independently of socket delivery.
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

// M.1371-6 Table 44 and A2-4.2.3. Lower numbers have higher priority.
static int broadcastPriority(int messageId)
{
    switch (messageId) {
        case 21: return 1;
        case 14: return 2;
        case 8: return 4;
        default: throw cRuntimeError("Unexpected AIS broadcast type %d", messageId);
    }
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
    // An active access procedure owns the front request, including its
    // span and reservation. New requests follow all waiting ties.
    auto waiting = applicationRequests.begin() + (applicationAccess ? 1 : 0);
    auto position = std::upper_bound(waiting, applicationRequests.end(), broadcastPriority(payload->getMessageId()),
        [](int priority, const BroadcastRequest& other) { return priority < broadcastPriority(other.payload->getMessageId()); });
    applicationRequests.insert(position, BroadcastRequest{id, now, payload, length, span});
    if (scheduler->isScheduled() && scheduler->getKind() == PLAN && scheduler->getArrivalTime() > now)
        rescheduleAt(now, scheduler);
}

void AisMac::expireApplicationRequests()
{
    // Priority order is independent of arrival time. Retire every expired
    // request without changing the order of the surviving requests.
    const auto now = simTime();
    const auto live = std::stable_partition(applicationRequests.begin(), applicationRequests.end(),
        [now](const auto& request) { return request.due + SimTime(4) <= now; });
    for (auto remaining = live - applicationRequests.begin(); remaining > 0; --remaining)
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
    // A base may reuse another base's FATDMA allocation for FATDMA, but
    // actual transmissions and other reservations remain conflicts.
    for (int i = 0; i < span; ++i)
        if (const auto *allocations = slots.find(frequency, slot + i))
            if (std::any_of(allocations->begin(), allocations->end(), [](const auto& allocation) { return !allocation.fatdma; }))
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
                // The cancelled reservation no longer owns the front. This
                // request predates all waiting ties, so return it before them.
                auto first = applicationRequests.begin();
                auto position = std::lower_bound(first + 1, applicationRequests.end(), broadcastPriority(request.payload->getMessageId()),
                    [](const BroadcastRequest& other, int priority) { return broadcastPriority(other.payload->getMessageId()) < priority; });
                std::rotate(first, first + 1, position);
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

} // namespace inet::ais

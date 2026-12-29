// SPDX-License-Identifier: LGPL-3.0-or-later

#include "ardora/linklayer/vdes/asm/AsmMac.h"

#include <algorithm>

#include "ardora/linklayer/vdes/asm/AsmFrameCodec.h"
#include "ardora/linklayer/vdes/asm/AsmMessageSerializer.h"
#include "ardora/linklayer/vdes/asm/AsmMitdmaMessageSerializer.h"
#include "ardora/physicallayer/wireless/vdes/VdesPhyMode.h"

namespace inet::vdes::asm_ {

using namespace physicallayer;
using namespace units::values;

using Mitdma = AsmMitdmaMessageSerializer;

bool AsmMac::prepareMitdma(Submission& submission, const AsmServiceRequest& request) const
{
    const uint8_t one = request.getCoded() ? 5 : 1;
    const auto addressed = submission.type == 3;
    const auto firstCapacity = getAsmMitdmaCapacity(one, addressed);
    const auto threeCapacity = getAsmMitdmaCapacity(one + 2, addressed);
    const auto capacity = firstCapacity + (submission.recurring ? 0 : (Mitdma::MAX_BLOCKS - 1) * threeCapacity);
    const auto size = request.getApplicationDataArraySize();
    if (size > static_cast<size_t>((capacity - AsmMessageSerializer::APPLICATION_ID_BITS) / 8))
        return false;
    std::vector<bool> bits(AsmMessageSerializer::APPLICATION_ID_BITS + size * 8);
    for (int i = 0; i < AsmMessageSerializer::APPLICATION_ID_BITS; i++)
        bits[i] = request.getApplicationId() & (0x8000 >> i);
    for (size_t i = 0; i < size * 8; i++)
        bits[AsmMessageSerializer::APPLICATION_ID_BITS + i] = request.getApplicationData(i / 8) & (0x80 >> (i % 8));

    size_t position = 0;
    while (position < bits.size()) {
        const auto remaining = bits.size() - position;
        auto linkId = one;
        if (position != 0)
            while (linkId < one + 2 && remaining > static_cast<size_t>(getAsmMitdmaCapacity(linkId, addressed)))
                linkId++;
        const auto count = std::min(remaining, static_cast<size_t>(getAsmMitdmaCapacity(linkId, addressed)));
        submission.chain.push_back({-1, linkId,
            std::vector<bool>(bits.begin() + position, bits.begin() + position + count)});
        position += count;
    }
    return true;
}

void AsmMac::receiveMitdma(const Ptr<const AsmMitdmaMessage>& frame, int channel, int64_t slot, int span)
{
    const auto utcFrame = slot / WINDOW_SLOTS;
    const auto end = (utcFrame + 1) * WINDOW_SLOTS;
    const Address key{frame->getSourceId(), channel, frame->getSessionId()};
    mitdmaReservations.erase(mitdmaReservations.begin(), mitdmaReservations.lower_bound(slot));
    for (auto it = receivedChains.begin(); it != receivedChains.end();)
        it = std::get<3>(it->first) < utcFrame ? receivedChains.erase(it) : std::next(it);
    if (frame->getBlockCounter() == 0) {
        if (frame->getRetransmit())
            return;
        const auto period = (frame->getReservations(0).increment << 8) | frame->getReservations(1).increment;
        mitdmaReservations.emplace(slot + period, MitdmaObservation{key, false});
        deliverMitdma({frame}, channel);
        return;
    }
    if (slot + span > end)
        return;
    auto next = slot;
    for (size_t i = 0; i < frame->getReservationsArraySize(); i++) {
        const auto& reservation = frame->getReservations(i);
        next += reservation.increment;
        if (next + reservation.slots > end)
            return;
    }
    next = slot;
    int64_t returnSlot = -1;
    for (size_t i = 0; i < frame->getReservationsArraySize(); i++) {
        const auto& reservation = frame->getReservations(i);
        next += reservation.increment;
        const auto ack = frame->getMessageId() == 3 && i + 1 == frame->getBlockCounter();
        if (ack)
            returnSlot = next;
        for (int occupied = 0; occupied < reservation.slots; occupied++)
            mitdmaReservations.emplace(next + occupied, MitdmaObservation{key, ack});
    }
    if (frame->getMessageId() == 3) {
        if (frame->getDestinationId() == sourceId)
            receiveAddressedChain(frame, key, slot, returnSlot);
    }
    else if (frame->getRetransmit())
        receiveRepeatedChain(frame, key);
    else
        collectMitdma(frame, receivedChains[{frame->getSourceId(), channel, frame->getSessionId(), utcFrame}], channel);
}

void AsmMac::collectMitdma(const Ptr<const AsmMitdmaMessage>& frame, ReceivedChain& received, int channel)
{
    const auto block = frame->getBlockId();
    const auto total = block + frame->getBlockCounter();
    if (received.blocks.empty())
        received.blocks.resize(total);
    const auto selective = frame->getMessageId() == 3 && frame->getRetransmit();
    if (received.delivered || (!selective && static_cast<int>(received.blocks.size()) != total) ||
        block >= received.blocks.size() || received.blocks[block])
        return;
    received.blocks[block] = frame;
    if (std::all_of(received.blocks.begin(), received.blocks.end(), [](const auto& value) { return value != nullptr; })) {
        deliverMitdma(received.blocks, channel);
        received.delivered = true;
    }
}

void AsmMac::deliverMitdma(const std::vector<Ptr<const AsmMitdmaMessage>>& blocks, int channel)
{
    if (socketId == -1 || !gate("appOut")->isConnected())
        return;
    const auto& first = blocks.front();
    Ptr<AsmScheduledBroadcastData> data;
    if (first->getMessageId() == 3) {
        auto addressed = makeShared<AsmScheduledAddressedData>();
        addressed->setDestinationId(first->getDestinationId());
        addressed->setRetransmit(std::any_of(blocks.begin(), blocks.end(), [](const auto& frame) { return frame->getRetransmit(); }));
        data = addressed;
    }
    else
        data = makeShared<AsmScheduledBroadcastData>();
    data->setSourceId(first->getSourceId());
    data->setSessionId(first->getSessionId());
    uint16_t applicationId = 0;
    for (int i = 0; i < AsmMessageSerializer::APPLICATION_ID_BITS; i++)
        applicationId = (applicationId << 1) | first->getApplicationBits(i);
    data->setApplicationId(applicationId);
    size_t bits = first->getApplicationBitsArraySize() - AsmMessageSerializer::APPLICATION_ID_BITS;
    for (size_t i = 1; i < blocks.size(); i++)
        bits += blocks[i]->getApplicationBitsArraySize();
    data->setChunkLength(b(AsmMessageSerializer::APPLICATION_ID_BITS + bits));
    data->setPayloadBitsArraySize(bits);
    size_t output = 0;
    for (size_t i = 0; i < blocks.size(); i++) {
        const size_t start = i == 0 ? AsmMessageSerializer::APPLICATION_ID_BITS : 0;
        for (size_t j = start; j < blocks[i]->getApplicationBitsArraySize(); j++)
            data->setPayloadBits(output++, blocks[i]->getApplicationBits(j));
    }
    deliverFrame(first->getMessageId() == 3 ? "ASM Message 3" : "ASM Message 1", data, asmProtocol, channel);
}

bool AsmMac::isMitdmaExcluded(int64_t slot) const
{
    return isMitdmaExcluded(slot, nullptr);
}

bool AsmMac::isMitdmaExcluded(int64_t slot, const Address *reply) const
{
    const auto range = mitdmaReservations.equal_range(slot);
    return std::any_of(range.first, range.second, [reply](const auto& entry) {
        return reply == nullptr || !entry.second.acknowledgment || entry.second.source != *reply;
    });
}

std::optional<uint8_t> AsmMac::findMitdmaId(int channel, int64_t frame, uint32_t destination) const
{
    for (int i = 0; i < 64; i++) {
        const auto candidate = (nextMitdmaSession[channel] + i) % 64;
        if (destination != 0) {
            const auto hold = addressedIdHolds.find({destination, channel, candidate});
            if (hold == addressedIdHolds.end() || hold->second <= simTime())
                return candidate;
        }
        else if (sessionFrames[channel][candidate] != frame && repeatHolds[channel][candidate] <= simTime())
            return candidate;
    }
    return std::nullopt;
}

bool AsmMac::startMitdma(std::deque<Submission>::iterator request, int channel, int64_t slot)
{
    const auto utcFrame = slot / WINDOW_SLOTS;
    const auto session = request->exchange ? std::optional<uint8_t>(request->exchange->session) :
        findMitdmaId(channel, utcFrame, request->destination);
    if (!session)
        return false;
    ActiveChain chain{*request, {}};
    if (!chain.request.exchange)
        chain.request.exchange = Exchange{channel, *session, utcFrame, simTime(), SIMTIME_ZERO};
    const auto retry = request->type == 3 && chain.request.exchange->retries > 0;
    int totalSlots = 0;
    for (size_t i = 0; i < chain.request.chain.size(); i++)
        if (!retry || i == 0 || (chain.request.exchange->confirmed & (1u << i)) == 0) {
            chain.blocks.push_back(i);
            chain.request.chain[i].slot = -1;
            totalSlots += getVdesPhyMode(chain.request.chain[i].linkId).slots;
        }
    if (retry) {
        ageSlots(channel, slot);
        if (retransmittedSlots[channel].size() + totalSlots > MAX_RETRY_SLOTS)
            return false;
    }
    chain.block(0).slot = slot;
    if (!planMitdma(chain) || !sendMitdma(chain))
        return false;
    chain.slotsSent = 1;
    if (request->type == 3)
        addressedIdHolds[{request->destination, channel, *session}] =
            clock.atSlot((chain.request.exchange->firstFrame + 4) * WINDOW_SLOTS) + maximumArrivalMargin;
    else
        sessionFrames[channel][*session] = utcFrame;
    nextMitdmaSession[channel] = (*session + 1) % 64;
    queue.erase(request);
    activeChain = std::move(chain);
    scheduleFixed(slot + 1);
    return true;
}

bool AsmMac::planMitdma(ActiveChain& chain)
{
    const auto count = chain.blocks.size();
    const auto& exchange = *chain.request.exchange;
    auto utcEnd = (chain.block(0).slot / WINDOW_SLOTS + 1) * WINDOW_SLOTS;
    if (exchange.repeatPass)
        utcEnd = std::min(utcEnd, clock.slotAt(exchange.firstStart + SimTime(1200)));
    const auto addressed = chain.request.type == 3;
    const auto lastSpan = getVdesPhyMode(chain.block(count - 1).linkId).slots;
    // Each later selection needs eight candidate starts, even on an idle channel.
    // Leave room for the latest of those starts before advertising a reservation.
    constexpr auto selectionSpan = Mitdma::MIN_GAP + MIN_CANDIDATES - 1;
    const auto tail = addressed ? selectionSpan + 1 : lastSpan;
    if (chain.block(0).slot + static_cast<int64_t>(count - 1) * selectionSpan + tail > utcEnd)
        return false;
    auto last = chain.block(chain.current).slot;
    for (size_t i = chain.current + 1; i < count && i <= chain.current + 3; i++) {
        auto& current = chain.block(i);
        if (current.slot >= 0) {
            last = current.slot;
            continue;
        }
        const auto span = getVdesPhyMode(current.linkId).slots;
        const auto requiredGap = static_cast<int64_t>(count - i - 1) * selectionSpan;
        const auto end = std::min(last + Mitdma::MAX_GAP, utcEnd - requiredGap - tail);
        const auto selected = chooseMitdmaStart(exchange.channel, last + Mitdma::MIN_GAP, end, span);
        if (!selected)
            return false;
        current.slot = last = *selected;
    }
    if (addressed && count - chain.current <= 3 && chain.returnSlot == -1) {
        const auto selected = chooseMitdmaStart(exchange.channel, last + Mitdma::MIN_GAP,
            std::min(last + Mitdma::MAX_GAP, utcEnd - 1), 1);
        if (!selected)
            return false;
        chain.returnSlot = *selected;
    }
    return true;
}

std::optional<int64_t> AsmMac::chooseMitdmaStart(int channel, int64_t first, int64_t last, int span)
{
    std::array<std::vector<int64_t>, 6> tiers;
    for (auto slot = first; slot <= last; slot++)
        tiers[getCandidateTier(channel, slot, span)].push_back(slot);
    std::vector<int64_t> eligible;
    for (size_t tier = 1; tier < tiers.size() && eligible.size() < MIN_CANDIDATES; tier++)
        eligible.insert(eligible.end(), tiers[tier].begin(), tiers[tier].end());
    if (eligible.size() < MIN_CANDIDATES)
        return std::nullopt;
    return eligible[intuniform(0, eligible.size() - 1)];
}

bool AsmMac::sendMitdma(const ActiveChain& chain)
{
    const auto& current = chain.block(chain.current);
    const auto& exchange = *chain.request.exchange;
    const auto total = chain.blocks.size();
    const auto retry = chain.request.type == 3 && exchange.retries > 0;
    auto message = makeShared<AsmMitdmaMessage>();
    message->setMessageId(chain.request.type);
    message->setSourceId(sourceId);
    message->setDestinationId(chain.request.destination);
    message->setSessionId(exchange.session);
    message->setRetransmit(retry || chain.request.repeat);
    message->setBlockId(chain.blocks[chain.current]);
    message->setBlockCounter(total - chain.current);
    message->setApplicationBitsArraySize(current.bits.size());
    for (size_t i = 0; i < current.bits.size(); i++)
        message->setApplicationBits(i, current.bits[i]);
    auto last = current.slot;
    for (size_t i = chain.current + 1; i < total && i <= chain.current + 3; i++) {
        const auto& next = chain.block(i);
        AsmMitdmaReservation reservation;
        reservation.increment = next.slot - last;
        reservation.slots = getVdesPhyMode(next.linkId).slots;
        message->setReservations(i - chain.current - 1, reservation);
        last = next.slot;
    }
    if (chain.returnSlot != -1) {
        AsmMitdmaReservation acknowledgment;
        acknowledgment.increment = chain.returnSlot - last;
        acknowledgment.slots = 1;
        message->setReservations(total - chain.current - 1, acknowledgment);
    }
    if (!startTransmission(encodeAsmMitdmaFrame(current.linkId, message), exchange.channel, current.slot, retry))
        return false;
    if (chain.request.repeat)
        repeatHolds[exchange.channel][exchange.session] = occupiedUntil + SimTime(1200) + maximumArrivalMargin;
    return true;
}

bool AsmMac::sendRecurring(std::deque<Submission>::iterator request, int channel, int64_t slot)
{
    const auto session = findMitdmaId(channel, slot / WINDOW_SLOTS);
    if (!session || getCandidateTier(channel, slot + periodicInterval, 1, true) == 0)
        return false;
    const auto& block = request->chain.front();
    auto message = makeShared<AsmMitdmaMessage>();
    message->setSourceId(sourceId);
    message->setSessionId(*session);
    message->setApplicationBitsArraySize(block.bits.size());
    for (size_t i = 0; i < block.bits.size(); i++)
        message->setApplicationBits(i, block.bits[i]);
    AsmMitdmaReservation high;
    high.increment = periodicInterval >> 8;
    message->setReservations(0, high);
    AsmMitdmaReservation low;
    low.increment = periodicInterval & 0xFF;
    low.slots = 1;
    message->setReservations(1, low);
    if (!startTransmission(encodeAsmMitdmaFrame(block.linkId, message), channel, slot))
        return false;
    sessionFrames[channel][*session] = slot / WINDOW_SLOTS;
    nextMitdmaSession[channel] = (*session + 1) % 64;
    transmitting = *request;
    queue.erase(request);
    periodicOpportunity = PeriodicOpportunity{slot + periodicInterval, channel};
    scheduleMitdma();
    return true;
}

void AsmMac::scheduleMitdma()
{
    auto wake = SimTime::getMaxTime();
    if (activeChain) {
        const auto& chain = *activeChain;
        if (occupiedChannel == -1)
            wake = clock.atSlot(chain.block(chain.current).slot);
        if (chain.request.expiry != SIMTIME_ZERO)
            wake = std::min(wake, std::max(simTime(), chain.request.expiry));
    }
    if (periodicOpportunity)
        wake = std::min(wake, clock.atSlot(periodicOpportunity->slot));
    if (wake < SimTime::getMaxTime())
        rescheduleAt(wake, mitdmaScheduler);
    else
        cancelEvent(mitdmaScheduler);
}

void AsmMac::handleMitdmaTimer()
{
    const auto slot = clock.slotAt(simTime());
    if (activeChain && activeChain->request.expiry != SIMTIME_ZERO && activeChain->request.expiry <= simTime())
        finishMitdma(ASM_EXPIRED, true);
    if (activeChain && occupiedChannel == -1 && activeChain->block(activeChain->current).slot == slot) {
        auto& chain = *activeChain;
        const auto span = getVdesPhyMode(chain.block(chain.current).linkId).slots;
        if (getCandidateTier(chain.request.exchange->channel, slot, span) == 0 || !planMitdma(chain) || !sendMitdma(chain))
            finishMitdma(ASM_INTERRUPTED, true);
        else
            chain.slotsSent += span;
    }
    if (periodicOpportunity && periodicOpportunity->slot == slot) {
        const auto channel = periodicOpportunity->channel;
        periodicOpportunity.reset();
        if (!activeChain && simTime() >= std::max({readyTime, quietUntil, occupiedUntil}) &&
            getCandidateTier(channel, slot, 1, true) != 0) {
            auto request = queue.end();
            for (auto it = queue.begin(); it != queue.end(); it++)
                if (it->recurring && (it->expiry == SIMTIME_ZERO || it->expiry > simTime()) &&
                    (request == queue.end() || it->priority > request->priority))
                    request = it;
            if (request != queue.end())
                sendRecurring(request, channel, slot);
        }
    }
    scheduleMitdma();
    scheduleNext(simTime());
    scheduleFixed(slot + 1);
}

void AsmMac::finishMitdma(AsmServiceResult result, bool notify)
{
    if (!activeChain)
        return;
    auto chain = std::move(*activeChain);
    activeChain.reset();
    applyQuietTime(chain.request.exchange->channel, occupiedUntil, chain.slotsSent);
    if (result == ASM_SUCCESS && chain.request.type == 3) {
        uint16_t mask = 0;
        for (auto block : chain.blocks)
            mask |= 1u << block;
        awaitAcknowledgment(std::move(chain.request), mask, chain.returnSlot);
    }
    else if (result == ASM_SUCCESS && chain.request.repeat && !chain.request.exchange->repeatPass) {
        chain.request.exchange->repeatPass = true;
        queue.push_front(std::move(chain.request));
    }
    else
        completeSubmission(chain.request, result, notify);
}

} // namespace inet::vdes::asm_

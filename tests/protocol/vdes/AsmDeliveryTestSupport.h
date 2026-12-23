// SPDX-License-Identifier: LGPL-3.0-or-later

#ifndef __INET_ASMDELIVERYTESTSUPPORT_H
#define __INET_ASMDELIVERYTESTSUPPORT_H

#include "AsmCheck.h"
#include "inet/common/ProtocolTag_m.h"
#include "inet/physicallayer/wireless/common/contract/packetlevel/SignalTag_m.h"
#include "inet/common/ModuleAccess.h"
#include "ardora/linklayer/vdes/asm/AsmFrameCodec.h"
#include "ardora/linklayer/vdes/asm/AsmMac.h"
#include "ardora/linklayer/vdes/asm/AsmSocket.h"
#include "inet/physicallayer/wireless/common/analogmodel/scalar/ScalarTransmissionAnalogModel.h"
#include "inet/physicallayer/wireless/common/contract/packetlevel/IRadioMedium.h"

namespace inet::vdes::test {

using namespace units::values;
using namespace physicallayer;
using namespace asm_;

class DeliveryFixtureMac : public AsmMac
{
  private:
    int blockZeroCount = 0;
    int lateBlocks = 0;
    bool firstAckDropped = false;
    bool firstRetryDropped = false;

  protected:
    virtual double drawAccessProbability() override { return 0; }

    virtual void handleMessageWhenUp(cMessage *message) override
    {
        const auto packet = dynamic_cast<Packet *>(message);
        if (packet == nullptr || !message->arrivedOn("receiveIn")) {
            AsmMac::handleMessageWhenUp(message);
            return;
        }
        const auto scenario = par("drop").stdstringValue();
        const auto variant = par("variant").intValue();
        bool drop = false;
        if (const auto ack = dynamicPtrCast<const AsmAcknowledgment>(decodeAsmDeliveryFrame(*packet))) {
            if (scenario == "individual" && ack->getSessionId() == 0 && !firstAckDropped) {
                drop = true;
                firstAckDropped = true;
            }
            else if (scenario == "scheduledAck")
                drop = true;
        }
        else if (const auto frame = decodeAsmMitdmaFrame(*packet)) {
            const auto block = frame->getBlockId();
            if (simTime() > SimTime(1200) && frame->getMessageId() == 1) {
                ASM_CHECK(block == lateBlocks);
                ++lateBlocks;
            }
            if (scenario == "selective" && frame->getMessageId() == 3) {
                if (!frame->getRetransmit())
                    drop = variant == 3 ? (block == 1 || block == 3) : block == 0 || (variant == 1 && block == 2);
                else if (variant == 1 && block == 2 && !firstRetryDropped) {
                    drop = true;
                    firstRetryDropped = true;
                }
            }
            else if (scenario == "repeat" && frame->getMessageId() == 1) {
                if (block == 0)
                    blockZeroCount++;
                drop = blockZeroCount == 1 && (variant == 1 || block == 0);
            }
            else if (scenario == "allowance" && frame->getMessageId() == 3)
                drop = !frame->getRetransmit() && block != (variant >= 3 ? 3 : 7);
        }
        if (drop)
            delete message;
        else
            AsmMac::handleMessageWhenUp(message);
    }

  public:
    int getLateBlocks() const { return lateBlocks; }
};

Define_Module(DeliveryFixtureMac);

class AsmDeliveryProbe : public cSimpleModule, public cListener
{
  private:
    struct Endpoint : AsmSocket::Callback
    {
        AsmSocket socket;
        std::vector<std::pair<uint64_t, AsmServiceResult>> outcomes;
        std::vector<Ptr<const Chunk>> deliveries;
        simtime_t deliveredAt;

        virtual void socketBound(AsmServiceResult result) override { ASM_CHECK(result == ASM_SUCCESS); }
        virtual void socketClosed() override {}
        virtual void broadcastCompleted(uint64_t id, AsmServiceResult result) override { outcomes.emplace_back(id, result); }
        virtual void broadcastReceived(const Packet& packet) override {
            deliveries.push_back(packet.peekData());
            deliveredAt = simTime();
        }
    };

    struct AirFrame
    {
        int64_t slot;
        Hz frequency;
        simtime_t start;
        simtime_t end;
        Ptr<const AsmMitdmaMessage> scheduled;
        Ptr<const AsmDeliveryMessage> delivery;
    };

    std::array<Endpoint, 4> endpoints;
    std::vector<AirFrame> addressedBursts;
    std::vector<AirFrame> acknowledgments;
    std::vector<AirFrame> otherBursts;
    std::vector<int64_t> broadcasts;
    std::string scenario;
    int variant = 0;
    cMessage *action = nullptr;
    IRadioMedium *medium = nullptr;
    VdesSlotClock clock;
    std::vector<uint8_t> payload;
    static constexpr uint32_t sender = 244001001;
    static constexpr uint32_t receiver = 244001002;

    struct AllowanceRequest {
        size_t bytes;
        int blocks;
        int retrySlots;
    };

    // The single-session cases preserve block 7. The paired cases
    // preserve block 3 in each session. All other original blocks are lost.
    static constexpr AllowanceRequest firstRequests[] = {
        {1400, 10, 25}, {1260, 9, 22}, {1280, 10, 23}, {600, 5, 10}, {600, 5, 10}
    };
    static constexpr AllowanceRequest secondRequests[] = {{690, 6, 12}, {780, 6, 13}};

    template<typename Message>
    static void verifyPayload(const Message& received, uint16_t identifier, const std::vector<uint8_t>& data)
    {
        if (received.getApplicationId() != identifier || received.getPayloadBitsArraySize() != data.size() * 8)
            throw cRuntimeError("Wrong ASM application ID or payload length");
        for (size_t i = 0; i < received.getPayloadBitsArraySize(); i++)
            if (received.getPayloadBits(i) != bool(data[i / 8] & (0x80 >> (i % 8))))
                throw cRuntimeError("Wrong ASM payload bit %zu", i);
    }

    void verifyAck(const AirFrame& ack, const AirFrame& data, unsigned mask) const
    {
        const auto reply = dynamicPtrCast<const AsmAcknowledgment>(ack.delivery);
        const auto session = data.scheduled ? data.scheduled->getSessionId() : data.delivery->getSessionId();
        if (!reply || reply->getSourceId() != receiver || reply->getDestinationId() != sender ||
            reply->getSessionId() != session || reply->getNackMask() != mask ||
            ack.frequency != data.frequency || ack.start < data.end)
            throw cRuntimeError("Wrong ASM acknowledgment for session %d at %s", int(session), ack.start.str().c_str());
    }

    // One Message 5 closes each observed chain, even if the fixture drops
    // it at the sender. The last three blocks point to the same return slot.
    void verifyChain(size_t first, const std::vector<int>& ids, bool retry, const AirFrame& ack, unsigned mask) const
    {
        const auto& entry = addressedBursts.at(first);
        for (size_t i = 0; i < ids.size(); ++i) {
            const auto& air = addressedBursts.at(first + i);
            const auto frame = air.scheduled;
            const auto remaining = ids.size() - i;
            if (frame->getMessageId() != 3 || frame->getSourceId() != sender ||
                frame->getSessionId() != entry.scheduled->getSessionId() || air.frequency != entry.frequency ||
                frame->getRetransmit() != retry || frame->getBlockId() != ids[i] || frame->getBlockCounter() != remaining)
                throw cRuntimeError("Unexpected ASM block at burst %zu", first + i);
            if (air.slot / 2250 != ack.slot / 2250)
                throw cRuntimeError("Data and acknowledgment span different UTC frames");
            auto slot = air.slot;
            for (size_t j = 0; j < 3 && j < remaining; ++j) {
                const auto& reservation = frame->getReservations(j);
                slot += reservation.increment;
                const bool isAck = j + 1 == remaining;
                const auto& next = isAck ? ack : addressedBursts.at(first + i + j + 1);
                if (reservation.increment < 20 || slot != next.slot || reservation.slots != (isAck ? 1 : occupiedSlots(next)))
                    throw cRuntimeError("Wrong ASM reservation %zu advertised by burst %zu", j + 1, first + i);
            }
        }
        verifyAck(ack, addressedBursts.at(first + ids.size() - 1), mask);
    }

    static int occupiedSlots(const AirFrame& air)
    {
        // Link IDs 1–3 occupy 248, 504 or 760 symbols at 9600 symbols/s.
        for (int slots = 1; slots <= 3; ++slots)
            if (air.end - air.start == SimTime(256 * slots - 8) / 9600)
                return slots;
        throw cRuntimeError("Unexpected ASM data duration");
    }

    void verifyAllowance() const
    {
        const bool pair = variant >= 3;
        const auto& outcomes = endpoints[0].outcomes;
        const auto& deliveries = endpoints[1].deliveries;
        const size_t sessions = pair ? 2 : 1;
        const size_t prefix = scenario == "mixed" ? 5 : 0;
        if (outcomes.size() != sessions + prefix || !otherBursts.empty())
            throw cRuntimeError("Incorrect number of addressed requests");
        size_t cursor = 0, ack = 0, delivered = prefix;
        simtime_t firstRetry;
        std::vector<int64_t> occupiedRetrySlots;
        for (size_t i = 0; i < sessions; ++i) {
            const auto& request = i ? secondRequests[variant - 3] : firstRequests[variant];
            const int count = request.blocks;
            const int saved = pair ? 3 : 7;
            const unsigned mask = ((1u << count) - 1) & ~(1u << saved);
            const auto& entry = addressedBursts.at(cursor);
            if (entry.frequency != Hz(161950000) || (i && entry.scheduled->getSessionId() == addressedBursts.front().scheduled->getSessionId()))
                throw cRuntimeError("Expected distinct sessions on ASM 1");
            std::vector<int> original, missing;
            int requested = 0;
            for (int block = 0; block < count; ++block) {
                original.push_back(block);
                if (block != saved) {
                    missing.push_back(block);
                    requested += occupiedSlots(addressedBursts.at(cursor + block));
                }
            }
            verifyChain(cursor, original, false, acknowledgments.at(ack++), mask);
            if (requested != request.retrySlots)
                throw cRuntimeError("Unexpected retry demand of %d slots", requested);
            const auto initial = cursor;
            cursor += count;
            if (outcomes[i + prefix].first != i + prefix + 1 || outcomes[i + prefix].second != (requested > 22 ? ASM_NO_ACK : ASM_SUCCESS))
                throw cRuntimeError("Wrong ASM allowance outcome for request %zu", i + 1);
            if (requested > 22)
                continue;
            const auto& retry = addressedBursts.at(cursor);
            const auto expectedSlot = par("expectedRetrySlot").intValue();
            if (expectedSlot >= 0 && retry.slot != expectedSlot)
                throw cRuntimeError("Retry missed the configured UTC frame boundary case");
            if (retry.scheduled->getSessionId() != entry.scheduled->getSessionId() || retry.frequency != entry.frequency ||
                retry.start < acknowledgments.at(ack - 1).end)
                throw cRuntimeError("Wrong retry session, channel or start");
            if (!i)
                firstRetry = retry.start;
            else if (acknowledgments.at(ack - 1).end >= firstRetry + SimTime(60) ||
                     (variant == 3 ? retry.start >= firstRetry + SimTime(60) : retry.start != firstRetry + SimTime(60)))
                throw cRuntimeError("Wrong rolling allowance decision for %d + %d slots", 10, requested);
            verifyChain(cursor, missing, true, acknowledgments.at(ack++), 0);
            for (int block : missing) {
                const auto& burst = addressedBursts.at(cursor);
                if (occupiedSlots(burst) != occupiedSlots(addressedBursts.at(initial + block)))
                    throw cRuntimeError("Retry span changed for block %d", block);
                for (int i = 0; i < occupiedSlots(burst); ++i) {
                    const auto slot = burst.slot + i;
                    occupiedRetrySlots.push_back(slot);
                    const auto first = std::lower_bound(occupiedRetrySlots.begin(), occupiedRetrySlots.end(), slot - 2249);
                    ASM_CHECK(std::distance(first, occupiedRetrySlots.end()) <= 22);
                }
                ++cursor;
            }
            const auto message = dynamicPtrCast<const AsmScheduledAddressedData>(deliveries.at(delivered++));
            if (!message || message->getDestinationId() != receiver)
                throw cRuntimeError("Wrong addressed delivery");
            if (i)
                verifyPayload(*message, 0x31c9, std::vector<uint8_t>(request.bytes, 0xab));
            else
                verifyPayload(*message, 0x31c8, payload);
        }
        if (prefix) {
            ASM_CHECK(broadcasts.size() == prefix && broadcasts.back() < addressedBursts.front().slot);
            if (occupiedRetrySlots.size() != 22 || occupiedRetrySlots.back() - broadcasts.front() >= 2250)
                throw cRuntimeError("Observed %zu retry slots over %lld slots", occupiedRetrySlots.size(), (long long)(occupiedRetrySlots.back() - broadcasts.front()));
            int originalSlots = prefix;
            for (const auto& burst : addressedBursts)
                if (!burst.scheduled->getRetransmit())
                    originalSlots += occupiedSlots(burst);
            ASM_CHECK(originalSlots == 30);
            for (size_t i = 0; i < prefix; ++i) {
                ASM_CHECK(outcomes[i].first == i + 1 && outcomes[i].second == ASM_SUCCESS);
                for (size_t station = 1; station < endpoints.size(); ++station) {
                    const auto frame = dynamicPtrCast<const AsmBroadcastMessage>(endpoints[station].deliveries.at(i));
                    ASM_CHECK(frame && frame->getSourceId() == sender);
                    verifyPayload(*frame, 0x2718, {uint8_t(i)});
                }
            }
            ASM_CHECK(endpoints[2].deliveries.size() == prefix && endpoints[3].deliveries.size() == prefix);
        }
        if (cursor != addressedBursts.size() || ack != acknowledgments.size() || delivered != deliveries.size())
            throw cRuntimeError("Extra allowance traffic or delivery");
    }

  protected:
    using cListener::finish;
    using cListener::receiveSignal;

    virtual int numInitStages() const override { return NUM_INIT_STAGES; }

    virtual void initialize(int stage) override
    {
        if (stage != INITSTAGE_LAST)
            return;
        scenario = par("scenario").stdstringValue();
        variant = par("variant").intValue();
        if (scenario == "allowance" && (variant < 0 || variant >= 5))
            throw cRuntimeError("Unknown allowance variant");
        auto radioMedium = getParentModule()->getSubmodule("radioMedium");
        medium = check_and_cast<IRadioMedium *>(radioMedium);
        radioMedium->subscribe(IRadioMedium::signalAddedSignal, this);
        for (size_t i = 0; i < endpoints.size(); i++) {
            auto& endpoint = endpoints[i];
            endpoint.socket.setOutputGate(gate("appOut", i));
            endpoint.socket.setCallback(&endpoint);
            endpoint.socket.bind();
        }
        action = new cMessage("submit ASM delivery");
        scheduleAt(SimTime(59), action);
    }

    virtual void handleMessage(cMessage *message) override
    {
        if (message != action) {
            endpoints.at(message->getArrivalGate()->getIndex()).socket.processMessage(message);
            return;
        }
        auto& socket = endpoints[0].socket;
        const size_t size = (scenario == "allowance" || scenario == "mixed") ? firstRequests[variant].bytes :
            (scenario == "retries" ? (variant == 3 ? 490 : 330) : 65);
        payload.resize(size);
        for (size_t i = 0; i < size; i++)
            payload[i] = i % 251;
        if (scenario == "mixed")
            for (int i = 0; i < 5; ++i)
                socket.broadcast(0x2718, {uint8_t(i)});
        if (scenario == "individual") {
            socket.sendAddressed(receiver, 0x5bc0, {0xaa, 0x55});
            socket.sendAddressed(receiver, 0x31c8, payload, true);
        }
        else if (scenario == "geographic") {
            AsmGeographicArea area;
            area.west = variant == 1 ? 107999 : variant == 3 ? 2700 : 2640;
            area.east = variant == 1 ? -107999 : variant >= 3 ? 2760 : 2700;
            area.south = variant == 4 ? 31200 : 31140;
            area.north = variant == 5 ? 31200 : 31260;
            socket.sendGeographic(area, 0x2700, {0xa5});
        }
        else if (scenario == "repeat")
            socket.scheduledBroadcast(0x1082, payload, 0, SIMTIME_ZERO, false, false, true);
        else {
            socket.sendAddressed(receiver, 0x31c8, payload, true);
            if (scenario == "allowance" && variant >= 3)
                socket.sendAddressed(receiver, 0x31c9, std::vector<uint8_t>(secondRequests[variant - 3].bytes, 0xab), true);
        }
    }

    virtual void receiveSignal(cComponent *, simsignal_t, cObject *value, cObject *) override
    {
        const auto tx = check_and_cast<const ITransmission *>(value);
        const auto packet = tx->getPacket();
        const auto analog = check_and_cast<const ScalarTransmissionAnalogModel *>(tx->getAnalogModel());
        if (scenario == "mixed" && packet->isName("ASM broadcast")) {
            const auto frame = decodeAsmFrame(*packet);
            ASM_CHECK(frame && frame->getSourceId() == sender && analog->getCenterFrequency() == Hz(161950000));
            ASM_CHECK(tx->getEndTime() - tx->getStartTime() == SimTime(248) / 9600);
            verifyPayload(*frame, 0x2718, {uint8_t(broadcasts.size())});
            broadcasts.push_back(clock.slotAt(tx->getStartTime()));
            return;
        }
        AirFrame air{clock.slotAt(tx->getStartTime()), analog->getCenterFrequency(), tx->getStartTime(),
            tx->getEndTime(), decodeAsmMitdmaFrame(*packet), decodeAsmDeliveryFrame(*packet)};
        if (air.scheduled) {
            if (scenario == "repeat" && addressedBursts.size() < 2) {
                Enter_Method_Silent();
                // Replay the original chain with its original spacing and channel.
                auto duplicate = new Packet("Late ASM replay", packet->peekDataAsBytes());
                duplicate->addTag<PacketProtocolTag>()->setProtocol(&asmProtocol);
                auto band = duplicate->addTag<SignalBandReq>();
                band->setCenterFrequency(air.frequency);
                band->setBandwidth(Hz(16000));
                duplicate->addTag<SignalPowerReq>()->setPower(W(12.5));
                sendDelayed(duplicate, SimTime(1190), "scriptedOut");
            }
            addressedBursts.push_back(air);
        }
        else if (air.delivery && air.delivery->getMessageId() == 5) {
            if (packet->peekAtFront<BytesChunk>(B(1))->getByte(0) != 5 ||
                analog->getBandwidth() != Hz(16000) ||
                (air.frequency != Hz(161950000) && air.frequency != Hz(162000000)) ||
                air.end - air.start != SimTime(248) / 9600 || clock.atSlot(air.slot) != air.start)
                throw cRuntimeError("ASM acknowledgment disagrees with Link ID 5 RF dimensions");
            acknowledgments.push_back(air);
        }
        else if (air.delivery)
            otherBursts.push_back(air);
    }

    virtual void finish() override
    {
        const auto& deliveries = endpoints[1].deliveries;
        const auto& outcomes = endpoints[0].outcomes;
        if (scenario == "geographic") {
            ASM_CHECK(otherBursts.size() == 1 && acknowledgments.empty());
            ASM_CHECK(outcomes.size() == 1 && outcomes.front().second == ASM_SUCCESS);
            // Station 1 lies on an edge. Station 2 is on the interior
            // side, while station 3 is physically reachable but outside.
            const int lastReceiver = variant == 2 ? 3 : 2;
            if (variant != 2)
                ASM_CHECK(endpoints[3].deliveries.empty());
            for (int receiver = 1; receiver <= lastReceiver; ++receiver) {
                ASM_CHECK(endpoints[receiver].deliveries.size() == 1);
                const auto delivered = dynamicPtrCast<const AsmGeographicMessage>(endpoints[receiver].deliveries.front());
                ASM_CHECK(delivered);
                verifyPayload(*delivered, 0x2700, {0xa5});
            }
            EV << "ASM delivery observations passed\n";
            return;
        }
        if (scenario == "repeat") {
            ASM_CHECK(deliveries.size() == 1 && outcomes.size() == 1 && outcomes.front().second == ASM_SUCCESS);
            ASM_CHECK(otherBursts.empty() && acknowledgments.empty() && addressedBursts.size() == 6);
            for (int i = 1; i < 4; ++i) {
                const auto mac = getParentModule()->getSubmodule("station", i)->getSubmodule("mac");
                ASM_CHECK(check_and_cast<DeliveryFixtureMac *>(mac)->getLateBlocks() == 2);
            }
            // The late scripted replay must never rescue a failed automatic repeat.
            ASM_CHECK(endpoints[1].deliveredAt < addressedBursts[4].start);
            for (int i = 0; i < 2; ++i) {
                ASM_CHECK(addressedBursts[i + 4].start == addressedBursts[i].start + SimTime(1190));
                const auto& original = addressedBursts[i].scheduled;
                const auto& repeat = addressedBursts[i + 2].scheduled;
                ASM_CHECK(repeat->getSourceId() == original->getSourceId() && repeat->getBlockId() == original->getBlockId() &&
                    repeat->getApplicationBitsArraySize() == original->getApplicationBitsArraySize());
                for (size_t bit = 0; bit < original->getApplicationBitsArraySize(); ++bit)
                    ASM_CHECK(repeat->getApplicationBits(bit) == original->getApplicationBits(bit));
            }
            for (size_t receiver = 2; receiver < endpoints.size(); ++receiver) {
                // These receivers did not lose either copy. A second RF chain
                // must not cause another application delivery.
                ASM_CHECK(endpoints[receiver].deliveries.size() == 1);
                const auto data = dynamicPtrCast<const AsmScheduledBroadcastData>(endpoints[receiver].deliveries.front());
                ASM_CHECK(data);
                verifyPayload(*data, 0x1082, payload);
            }
            const auto& first = addressedBursts.front();
            ASM_CHECK(addressedBursts[2].start <= first.start + SimTime(180));
            const auto deadline = first.start + SimTime(1200);
            ASM_CHECK(simTime() >= deadline && addressedBursts.back().end <= deadline);
            for (const auto& air : addressedBursts)
                ASM_CHECK(air.scheduled->getRetransmit() && air.scheduled->getSessionId() == first.scheduled->getSessionId() &&
                       air.frequency == first.frequency);
            verifyPayload(*dynamicPtrCast<const AsmScheduledBroadcastData>(deliveries.front()), 0x1082, payload);
            EV << "ASM delivery observations passed\n";
            return;
        }
        if (scenario == "mixed") {
            verifyAllowance();
            EV << "Mixed ASM delivery passed\n";
            return;
        }
        if (!endpoints[2].deliveries.empty() || !endpoints[3].deliveries.empty())
            throw cRuntimeError("Unintended ASM recipient");
        if (scenario == "individual") {
            if (otherBursts.size() != 2 || addressedBursts.size() != 2 || acknowledgments.size() != 3 ||
                deliveries.size() != 3 || outcomes.size() != 2 || outcomes[0].first != 2 || outcomes[1].first != 1 ||
                outcomes[0].second != ASM_SUCCESS || outcomes[1].second != ASM_SUCCESS)
                throw cRuntimeError("Wrong scheduled or individual ASM outcome");
            const auto first = dynamicPtrCast<const AsmIndividualMessage>(otherBursts[0].delivery);
            const auto retry = dynamicPtrCast<const AsmIndividualMessage>(otherBursts[1].delivery);
            if (!first || !retry || first->getRetransmit() || !retry->getRetransmit() ||
                first->getSourceId() != sender || retry->getSourceId() != sender ||
                first->getDestinationId() != receiver || retry->getDestinationId() != receiver ||
                first->getSessionId() != retry->getSessionId() || first->getSessionId() == addressedBursts[0].scheduled->getSessionId() ||
                otherBursts[1].start < otherBursts[0].end + SimTime(16) ||
                otherBursts[0].frequency != Hz(variant ? 162000000 : 161950000) || otherBursts[1].frequency != otherBursts[0].frequency)
                throw cRuntimeError("Wrong individual ASM retry");
            for (size_t i = 0; i < 2; ++i) {
                const auto& ack = acknowledgments[2 * i];
                verifyAck(ack, otherBursts[i], 0);
                if (ack.start > otherBursts[i].end + SimTime(16))
                    throw cRuntimeError("Late individual ACK");
            }
            verifyPayload(*first, 0x5bc0, {0xaa, 0x55});
            verifyPayload(*retry, 0x5bc0, {0xaa, 0x55});
            verifyChain(0, {0, 1}, false, acknowledgments[1], 0);
        }
        else if (scenario == "allowance")
            verifyAllowance();
        else {
            const size_t attempts = variant == 2 ? 1 : variant == 3 ? 2 : variant + 2;
            if (deliveries.size() != 1 || outcomes.size() != 1 || outcomes.front().first != 1 ||
                outcomes.front().second != (variant == 2 ? ASM_NO_ACK : ASM_SUCCESS) ||
                acknowledgments.size() != attempts || !otherBursts.empty() ||
                addressedBursts.size() != (variant == 2 ? 3 : variant == 0 ? 4 : 7))
                throw cRuntimeError("Unexpected selective retry traffic or outcome");
            verifyChain(0, variant == 3 ? std::vector<int>{0, 1, 2, 3} : std::vector<int>{0, 1, 2}, false,
                acknowledgments[0], variant == 3 ? 10 : variant == 2 ? 0 : variant == 0 ? 1 : 5);
            for (size_t i = 1; i < attempts; ++i) {
                const size_t first = (variant == 3 ? 4 : 3) + 2 * (i - 1);
                const auto& air = addressedBursts[first];
                if (air.scheduled->getSessionId() != addressedBursts[0].scheduled->getSessionId() ||
                    air.frequency != addressedBursts[0].frequency || air.start < acknowledgments[i - 1].end)
                    throw cRuntimeError("Retry changed session or preceded its NACK");
                // Table 23 requires block zero even when only bit 2 remains set.
                verifyChain(first, variant == 3 ? std::vector<int>{0, 1, 3} : variant == 0 ? std::vector<int>{0} : std::vector<int>{0, 2},
                            true, acknowledgments[i], i + 1 == attempts ? 0 : 4);
            }
            const auto received = dynamicPtrCast<const AsmScheduledAddressedData>(deliveries.front());
            if (!received || received->getDestinationId() != receiver || received->getRetransmit() != (variant != 2))
                throw cRuntimeError("Unexpected reassembled ASM message");
            verifyPayload(*received, 0x31c8, payload);
        }
        EV << "ASM delivery observations passed\n";
    }

  public:
    virtual ~AsmDeliveryProbe() { cancelAndDelete(action); }
};

Define_Module(AsmDeliveryProbe);

} // namespace inet::vdes::test

#endif

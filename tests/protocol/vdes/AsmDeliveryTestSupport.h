// SPDX-License-Identifier: LGPL-3.0-or-later

#ifndef __INET_ASMDELIVERYTESTSUPPORT_H
#define __INET_ASMDELIVERYTESTSUPPORT_H

#include "AsmSocketTestSupport.h"
#include "inet/common/ProtocolTag_m.h"
#include "inet/physicallayer/wireless/common/contract/packetlevel/SignalTag_m.h"
#include "inet/common/ModuleAccess.h"
#include "ardora/linklayer/vdes/asm/AsmFrameCodec.h"
#include "ardora/linklayer/vdes/asm/AsmMac.h"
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
    int foreignAcks = 0;
    bool firstAckDropped = false;
    bool firstRetryDropped = false;
    int accessDraws = 0;
    int lostAcknowledgments = 0;
    std::pair<simtime_t, simtime_t> blockedAccess;

  protected:
    virtual double drawAccessProbability() override
    {
        return par("drop").stdstringValue() == "declineFirstAccess" && accessDraws++ == 0 ? 99 : 0;
    }

    virtual bool isCandidateFree(int channel, int64_t slot) const override
    {
        const auto start = VdesSlotClock().atSlot(slot);
        return (start < blockedAccess.first || start >= blockedAccess.second) && AsmMac::isCandidateFree(channel, slot);
    }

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
            if (scenario == "observeForeign" && ack->getSourceId() == 244001003 && ack->getNackMask() == 2)
                ++foreignAcks;
            if (scenario == "individual" && ack->getSessionId() == 0 && !firstAckDropped) {
                drop = true;
                firstAckDropped = true;
            }
            else if (scenario == "scheduledAck")
                drop = true;
            else if (scenario == "individualExhaustion") {
                drop = true;
                ++lostAcknowledgments;
            }
        }
        else if (const auto frame = decodeAsmMitdmaFrame(*packet)) {
            const auto block = frame->getBlockId();
            if (simTime() > SimTime(1200) && frame->getMessageId() == 1) {
                ASM_CHECK(block == lateBlocks);
                ++lateBlocks;
            }
            if (scenario == "selective" && frame->getMessageId() == 3) {
                if (variant == 4)
                    drop = block == 1;
                else if (!frame->getRetransmit())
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
    int getForeignAcks() const { return foreignAcks; }
    int getLostAcknowledgments() const { return lostAcknowledgments; }
    void blockAccess(simtime_t first, simtime_t end) { blockedAccess = {first, end}; }
};

Define_Module(DeliveryFixtureMac);

class AsmForeignAckChannel : public cIdealChannel
{
  public:
    Result processMessage(cMessage *message, const SendOptions&, simtime_t) override
    {
        const auto packet = check_and_cast<Packet *>(message);
        if (const auto original = dynamicPtrCast<const AsmAcknowledgment>(decodeAsmDeliveryFrame(*packet))) {
            auto foreign = staticPtrCast<AsmAcknowledgment>(original->dupShared());
            foreign->setSourceId(244001003);
            foreign->setNackMask(2);
            packet->eraseAtFront(packet->getDataLength());
            packet->insertAtFront(encodeAsmDeliveryFrame(5, foreign));
        }
        return Result();
    }
};

Define_Channel(AsmForeignAckChannel);

class AsmDeliveryProbe : public cSimpleModule, public cListener
{
  private:
    struct AirFrame
    {
        int64_t slot;
        Hz frequency;
        simtime_t start;
        simtime_t end;
        Ptr<const AsmMitdmaMessage> scheduled;
        Ptr<const AsmDeliveryMessage> delivery;
    };

    std::array<AsmEndpoint, 4> endpoints;
    std::vector<AirFrame> addressedBursts;
    std::vector<AirFrame> acknowledgments;
    std::vector<AirFrame> otherBursts;
    std::vector<int64_t> broadcasts;
    std::array<unsigned, 4> stationDepartures{};
    std::string scenario;
    int variant = 0;
    cMessage *action = nullptr;
    VdesSlotClock clock;
    std::vector<uint8_t> payload;
    static constexpr uint32_t sender = 244001001;
    static constexpr uint32_t receiver = 244001002;

    DeliveryFixtureMac *senderMac() const
    {
        return check_and_cast<DeliveryFixtureMac *>(getParentModule()->getSubmodule("station", 0)->getSubmodule("mac"));
    }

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

    void verifyAck(const AirFrame& ack, const AirFrame& data, unsigned mask) const
    {
        const auto reply = dynamicPtrCast<const AsmAcknowledgment>(ack.delivery);
        const auto session = data.scheduled ? data.scheduled->getSessionId() : data.delivery->getSessionId();
        if (!reply || reply->getSourceId() != receiver || reply->getDestinationId() != sender ||
            reply->getSessionId() != session || reply->getNackMask() != mask ||
            ack.frequency != data.frequency || ack.start < data.end)
            throw cRuntimeError("Wrong ASM acknowledgment for session %d at %s", int(session), ack.start.str().c_str());
    }

    void verifyRatdmaDelivery() const
    {
        const bool individual = variant < 8;
        const bool geographic = variant >= 8 && variant < 12;
        const bool chain = variant >= 12;
        const int openingSlot = 2250 + (variant & 1);
        const bool upper = individual ? variant & 4 : variant & 2;
        const auto expectedFrequency = Hz(upper ? 162000000 : 161950000);
        const auto slotTime = [](int64_t slot) {
            return SimTime::fromRaw((60 * slot * SimTime::getScale() + 1125) / 2250);
        };
        const auto& outcome = endpoints[0].outcomes;
        ASM_CHECK((outcome == std::vector<std::pair<uint64_t, AsmServiceResult>>{{1, ASM_SUCCESS}}));
        ASM_CHECK((stationDepartures == std::array<unsigned, 4>{chain ? 2u : 1u, individual ? 1u : 0u, 0, 0}));
        ASM_CHECK(addressedBursts.size() == (chain ? 2u : 0u));
        ASM_CHECK(acknowledgments.size() == (individual ? 1u : 0u));
        ASM_CHECK(otherBursts.size() == (chain ? 0u : 1u));
        const auto& first = chain ? addressedBursts.front() : otherBursts.front();
        ASM_CHECK(first.start == slotTime(openingSlot) && first.frequency == expectedFrequency);
        const auto& deliveries = endpoints[1].deliveries;
        ASM_CHECK(deliveries.size() == 1);
        if (individual) {
            const auto sent = dynamicPtrCast<const AsmIndividualMessage>(first.delivery);
            const auto received = dynamicPtrCast<const AsmIndividualMessage>(deliveries.front());
            ASM_CHECK(sent && received && sent->getSourceId() == sender && sent->getDestinationId() == receiver);
            ASM_CHECK(received->getSourceId() == sender && received->getDestinationId() == receiver &&
                received->getSessionId() == sent->getSessionId());
            verifyPayload(*sent, 0x5bc0, {0xaa, 0x55});
            verifyPayload(*received, 0x5bc0, {0xaa, 0x55});
            const auto& ack = acknowledgments.front();
            verifyAck(ack, first, 0);
            // At 100 m the one-slot data burst is decoded before the next
            // slot starts. The forced receiver decline skips that opportunity.
            ASM_CHECK(ack.start == slotTime(openingSlot + 1 + ((variant & 2) != 0)));
        }
        else if (geographic) {
            const auto sent = dynamicPtrCast<const AsmGeographicMessage>(first.delivery);
            const auto received = dynamicPtrCast<const AsmGeographicMessage>(deliveries.front());
            ASM_CHECK(sent && received && sent->getSourceId() == sender && received->getSourceId() == sender &&
                received->getSessionId() == sent->getSessionId());
            ASM_CHECK(sent->getArea().west == 2640 && sent->getArea().east == 2760 &&
                sent->getArea().south == 31140 && sent->getArea().north == 31260);
            verifyPayload(*sent, 0x2700, {0xa5});
            verifyPayload(*received, 0x2700, {0xa5});
        }
        else {
            const auto& last = addressedBursts.back();
            const auto received = dynamicPtrCast<const AsmScheduledBroadcastData>(deliveries.front());
            ASM_CHECK(received && first.scheduled->getMessageId() == 1 && first.scheduled->getSourceId() == sender &&
                first.scheduled->getBlockId() == 0 && last.scheduled->getBlockId() == 1 &&
                last.scheduled->getSessionId() == first.scheduled->getSessionId() &&
                last.scheduled->getSourceId() == sender && last.frequency == expectedFrequency);
            ASM_CHECK(first.end - first.start == SimTime(248) / 9600 &&
                last.start == slotTime(openingSlot + first.scheduled->getReservations(0).increment));
            verifyPayload(*received, 0x1082, payload);
        }
    }

    void verifyIndividualExhaustion() const
    {
        const bool loss = variant % 2 == 1;
        const size_t attempts = loss ? 4 : 1;
        const auto expectedFrequency = Hz(variant < 2 ? 161950000 : 162000000);
        const auto& outcome = endpoints[0].outcomes;
        ASM_CHECK((outcome == std::vector<std::pair<uint64_t, AsmServiceResult>>{{1, loss ? ASM_NO_ACK : ASM_SUCCESS}}));
        ASM_CHECK(otherBursts.size() == attempts && acknowledgments.size() == attempts && addressedBursts.empty());
        ASM_CHECK(senderMac()->getLostAcknowledgments() == (loss ? 4 : 0));
        ASM_CHECK(otherBursts.front().slot == 2250);
        const auto original = otherBursts.front().delivery;
        for (size_t i = 0; i < attempts; ++i) {
            const auto& sent = otherBursts[i];
            const auto data = dynamicPtrCast<const AsmIndividualMessage>(sent.delivery);
            ASM_CHECK(data && data->getSourceId() == sender && data->getDestinationId() == receiver &&
                data->getSessionId() == original->getSessionId() && data->getRetransmit() == (i != 0));
            ASM_CHECK(sent.frequency == expectedFrequency && sent.end - sent.start == SimTime(248) / 9600);
            if (i)
                ASM_CHECK(sent.start >= otherBursts[i - 1].end + SimTime(16));
            verifyPayload(*data, 0x5bc0, {0xaa, 0x55});
            verifyAck(acknowledgments[i], sent, 0);
        }
    }

    void verifyStandaloneQuiet() const
    {
        const auto& outcome = endpoints[0].outcomes;
        ASM_CHECK((outcome == std::vector<std::pair<uint64_t, AsmServiceResult>>{{1, ASM_SUCCESS}, {2, ASM_SUCCESS}}));
        ASM_CHECK(otherBursts.size() == 2 && acknowledgments.empty() && addressedBursts.empty());
        const auto& first = otherBursts[0];
        const auto& second = otherBursts[1];
        const int slots = 1 + (variant - 4) % 3;
        const auto frequency = Hz(variant < 7 ? 161950000 : 162000000);
        ASM_CHECK(first.slot == 2250 && first.end - first.start == SimTime(256 * slots - 8) / 9600);
        ASM_CHECK(first.frequency == frequency && second.frequency == frequency);
        const auto deadline = first.end + SimTime(slots);
        const auto minuteTicks = 60 * SimTime::getScale();
        const auto nextSlot = (deadline.raw() * 2250 + minuteTicks - 1) / minuteTicks;
        ASM_CHECK(second.start == SimTime::fromRaw((nextSlot * minuteTicks + 1125) / 2250));
        ASM_CHECK(endpoints[1].deliveries.size() == 2);
        for (size_t i = 0; i < 2; ++i) {
            const auto data = dynamicPtrCast<const AsmGeographicMessage>(endpoints[1].deliveries[i]);
            ASM_CHECK(data && data->getSourceId() == sender &&
                data->getSessionId() == otherBursts[i].delivery->getSessionId());
            verifyPayload(*data, i == 0 ? 0x2700 : 0x2701, i == 0 ? payload : std::vector<uint8_t>{0xa5});
        }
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
        check_and_cast<IRadioMedium *>(radioMedium);
        radioMedium->subscribe(IRadioMedium::signalAddedSignal, this);
        if (scenario == "retries" && variant == 5) {
            auto gate = getParentModule()->getSubmodule("station", 1)->getSubmodule("mac")->gate("transmitOut");
            auto nextGate = gate->getNextGate();
            gate->disconnect();
            gate->connectTo(nextGate, cChannelType::get("AsmForeignAck")->create("foreignAck"));
        }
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
        else if (scenario == "ratdmaDelivery") {
            if (variant < 8)
                socket.sendAddressed(receiver, 0x5bc0, {0xaa, 0x55});
            else if (variant < 12) {
                AsmGeographicArea area;
                area.west = 2640;
                area.east = 2760;
                area.south = 31140;
                area.north = 31260;
                socket.sendGeographic(area, 0x2700, {0xa5});
            }
            else
                socket.scheduledBroadcast(0x1082, payload, 0, SIMTIME_ZERO, (variant & 2) != 0);
        }
        else if (scenario == "standaloneQuiet") {
            constexpr int sizes[] = {1, 40, 120};
            payload.resize(sizes[(variant - 4) % 3]);
            AsmGeographicArea area;
            area.west = 2640;
            area.east = 2760;
            area.south = 31140;
            area.north = 31260;
            socket.sendGeographic(area, 0x2700, payload);
            socket.sendGeographic(area, 0x2701, {0xa5});
        }
        else if (scenario == "individualExhaustion")
            socket.sendAddressed(receiver, 0x5bc0, {0xaa, 0x55});
        else if (scenario == "repeat")
            socket.scheduledBroadcast(0x1082, payload, 0, SIMTIME_ZERO, false, false, true);
        else {
            socket.sendAddressed(receiver, 0x31c8, payload, true);
            if (scenario == "allowance" && variant >= 3)
                socket.sendAddressed(receiver, 0x31c9, std::vector<uint8_t>(secondRequests[variant - 3].bytes, 0xab), true);
        }
    }

    virtual void receiveSignal(cComponent *source, simsignal_t, cObject *value, cObject *) override
    {
        const auto tx = check_and_cast<const ITransmission *>(value);
        const auto packet = tx->getPacket();
        if (scenario == "geographic" || scenario == "individual" || scenario == "repeat" || scenario == "ratdmaDelivery") {
            const auto medium = check_and_cast<const IRadioMedium *>(source);
            const auto radio = dynamic_cast<const cModule *>(medium->getRadio(tx->getTransmitterRadioId()));
            const auto node = findContainingNode(radio);
            for (size_t i = 0; i < stationDepartures.size(); ++i)
                if (node == getParentModule()->getSubmodule("station", i))
                    ++stationDepartures[i];
            if (scenario == "geographic" && node == getParentModule()->getSubmodule("station", 0)) {
                // Table 32. The 70 coordinate bits start after the eight-bit
                // Link ID and 45-bit message header. Align them on the right.
                // The antimeridian vector has a negative eastern longitude.
                constexpr uint8_t expected[][9] = {
                    {0x00, 0xa8, 0xc3, 0xd0, 0xe0, 0x14, 0xa0, 0x79, 0xa4},
                    {0x25, 0xa2, 0x13, 0xd0, 0xe3, 0x4b, 0xbe, 0x79, 0xa4},
                    {0x00, 0xa8, 0xc3, 0xd0, 0xe0, 0x14, 0xa0, 0x79, 0xa4},
                    {0x00, 0xac, 0x83, 0xd0, 0xe0, 0x15, 0x18, 0x79, 0xa4},
                    {0x00, 0xac, 0x83, 0xd0, 0xe0, 0x14, 0xa0, 0x79, 0xe0},
                    {0x00, 0xac, 0x83, 0xcf, 0x00, 0x14, 0xa0, 0x79, 0xa4},
                };
                const auto bytes = packet->peekDataAsBytes()->getBytes();
                ASM_CHECK(bytes.size() >= 16);
                for (int bit = 0; bit < 70; ++bit) {
                    const auto actualBit = (bytes[(53 + bit) / 8] >> (7 - (53 + bit) % 8)) & 1;
                    const auto expectedBit = (expected[variant][(2 + bit) / 8] >> (7 - (2 + bit) % 8)) & 1;
                    ASM_CHECK(actualBit == expectedBit);
                }
            }
        }
        const auto analog = check_and_cast<const ScalarTransmissionAnalogModel *>(tx->getAnalogModel());
        if (scenario == "ratdmaDelivery")
            ASM_CHECK(analog->getPower() == W(par("lowPower").boolValue() ? 1 : 12.5));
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
            if (scenario == "repeat" && variant >= 2 && addressedBursts.size() == 1) {
                const auto release = addressedBursts.front().start + SimTime(variant == 2 ? 170 : 181);
                senderMac()->blockAccess(air.end, release);
            }
            if (scenario == "repeat" && variant < 2 && addressedBursts.size() < 2) {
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
            if (scenario == "retries" && variant == 6 && acknowledgments.size() == 1)
                senderMac()->blockAccess(air.end, air.end + SimTime(8));
        }
        else if (air.delivery)
            otherBursts.push_back(air);
    }

    virtual void finish() override
    {
        const auto& deliveries = endpoints[1].deliveries;
        const auto& outcomes = endpoints[0].outcomes;
        if (scenario == "ratdmaDelivery") {
            verifyRatdmaDelivery();
            EV << "ASM delivery observations passed\n";
            return;
        }
        if (scenario == "individualExhaustion" || scenario == "standaloneQuiet") {
            if (scenario == "individualExhaustion")
                verifyIndividualExhaustion();
            else
                verifyStandaloneQuiet();
            EV << "ASM delivery observations passed\n";
            return;
        }
        if (scenario == "geographic") {
            ASM_CHECK((stationDepartures == std::array<unsigned, 4>{1, 0, 0, 0}));
            ASM_CHECK(otherBursts.size() == 1 && acknowledgments.empty());
            ASM_CHECK(outcomes.size() == 1 && outcomes.front().second == ASM_SUCCESS);
            // All stations are in radio range. Station 3 reports a boundary position
            // in variant 2. Otherwise its position is outside the area or unavailable.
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
            if (variant >= 2) {
                const bool repeats = variant == 2;
                const auto& first = addressedBursts.at(0);
                const auto& last = addressedBursts.back();
                ASM_CHECK((stationDepartures == std::array<unsigned, 4>{repeats ? 4u : 2u, 0, 0, 0}));
                ASM_CHECK(addressedBursts.size() == (repeats ? 4 : 2) && otherBursts.empty() && acknowledgments.empty() &&
                    outcomes.size() == 1 && outcomes.front().second == (repeats ? ASM_SUCCESS : ASM_INTERRUPTED));
                ASM_CHECK(simTime() > first.start + SimTime(1200) && last.end <= first.start + SimTime(1200));
                if (repeats)
                    ASM_CHECK(addressedBursts[2].start >= first.start + SimTime(170) && addressedBursts[2].start < first.start + SimTime(180));
                for (const auto& air : addressedBursts)
                    ASM_CHECK(air.scheduled->getRetransmit() && air.scheduled->getSessionId() == first.scheduled->getSessionId() &&
                        air.frequency == first.frequency);
                for (size_t i = 1; i < endpoints.size(); ++i) {
                    ASM_CHECK(endpoints[i].deliveries.size() == 1);
                    const auto data = dynamicPtrCast<const AsmScheduledBroadcastData>(endpoints[i].deliveries.front());
                    ASM_CHECK(data);
                    verifyPayload(*data, 0x1082, payload);
                }
                EV << "ASM delivery observations passed\n";
                return;
            }
            ASM_CHECK((stationDepartures == std::array<unsigned, 4>{4, 0, 0, 0}));
            ASM_CHECK(deliveries.size() == 1 && outcomes.size() == 1 && outcomes.front().second == ASM_SUCCESS);
            ASM_CHECK(otherBursts.empty() && acknowledgments.empty() && addressedBursts.size() == 6);
            for (int i = 1; i < 4; ++i) {
                const auto mac = getParentModule()->getSubmodule("station", i)->getSubmodule("mac");
                ASM_CHECK(check_and_cast<DeliveryFixtureMac *>(mac)->getLateBlocks() == 2);
            }
            // The late scripted replay must never rescue a failed automatic repeat.
            ASM_CHECK(endpoints[1].deliveryTimes.back() < addressedBursts[4].start);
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
            ASM_CHECK((stationDepartures == std::array<unsigned, 4>{4, 3, 0, 0}));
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
                const auto message = dynamicPtrCast<const AsmIndividualMessage>(deliveries[2 * i]);
                if (!message || message->getDestinationId() != receiver || message->getRetransmit() != (i == 1))
                    throw cRuntimeError("Unexpected individual delivery or retry");
                verifyPayload(*message, 0x5bc0, {0xaa, 0x55});
                const auto& ack = acknowledgments[2 * i];
                verifyAck(ack, otherBursts[i], 0);
                if (ack.start > otherBursts[i].end + SimTime(16))
                    throw cRuntimeError("Late individual ACK");
            }
            verifyPayload(*first, 0x5bc0, {0xaa, 0x55});
            verifyPayload(*retry, 0x5bc0, {0xaa, 0x55});
            verifyChain(0, {0, 1}, false, acknowledgments[1], 0);
            const auto scheduled = dynamicPtrCast<const AsmScheduledAddressedData>(deliveries[1]);
            if (!scheduled || scheduled->getDestinationId() != receiver || scheduled->getRetransmit())
                throw cRuntimeError("Missing scheduled delivery between individual transmissions");
            verifyPayload(*scheduled, 0x31c8, payload);
        }
        else if (scenario == "allowance")
            verifyAllowance();
        else if (variant == 4) {
            ASM_CHECK(deliveries.empty() && outcomes.size() == 1 && outcomes.front().second == ASM_NO_ACK &&
                addressedBursts.size() == 9 && acknowledgments.size() == 4 && otherBursts.empty());
            verifyChain(0, {0, 1, 2}, false, acknowledgments.front(), 2);
            std::vector<int64_t> occupied;
            for (int attempt = 0; attempt < 3; ++attempt) {
                const int start = 3 + 2 * attempt;
                verifyChain(start, {0, 1}, true, acknowledgments[attempt + 1], 2);
                ASM_CHECK(addressedBursts[start].start > acknowledgments[attempt].end);
                for (int block = 0; block < 2; ++block) {
                    const auto& burst = addressedBursts[start + block];
                    for (int i = 0; i < occupiedSlots(burst); ++i) {
                        const auto slot = burst.slot + i;
                        occupied.push_back(slot);
                        const auto first = std::lower_bound(occupied.begin(), occupied.end(), slot - 2249);
                        ASM_CHECK(std::distance(first, occupied.end()) <= 22);
                    }
                }
            }
        }
        else if (variant == 5) {
            ASM_CHECK(deliveries.size() == 1 && outcomes.size() == 1 && outcomes.front().second == ASM_NO_ACK &&
                addressedBursts.size() == 3 && acknowledgments.size() == 1 && otherBursts.empty());
            const auto sent = addressedBursts.front().scheduled;
            const auto& response = acknowledgments.front();
            const auto foreign = dynamicPtrCast<const AsmAcknowledgment>(response.delivery);
            const auto& last = addressedBursts.back();
            ASM_CHECK(foreign && foreign->getSourceId() == 244001003 && foreign->getDestinationId() == sender &&
                foreign->getSessionId() == sent->getSessionId() && foreign->getNackMask() == 2 &&
                response.frequency == last.frequency && response.slot == last.slot + last.scheduled->getReservations(0).increment);
            ASM_CHECK(senderMac()->getForeignAcks() == 1);
            verifyPayload(*check_and_cast<const AsmScheduledAddressedData *>(deliveries.front().get()), 0x31c8, payload);
        }
        else {
            const auto losses = variant == 6 ? 0 : variant;
            const size_t attempts = losses == 2 ? 1 : losses == 3 ? 2 : losses + 2;
            if (deliveries.size() != 1 || outcomes.size() != 1 || outcomes.front().first != 1 ||
                outcomes.front().second != (losses == 2 ? ASM_NO_ACK : ASM_SUCCESS) ||
                acknowledgments.size() != attempts || !otherBursts.empty() ||
                addressedBursts.size() != (losses == 2 ? 3 : losses == 0 ? 4 : 7))
                throw cRuntimeError("Unexpected selective retry traffic or outcome");
            verifyChain(0, losses == 3 ? std::vector<int>{0, 1, 2, 3} : std::vector<int>{0, 1, 2}, false,
                acknowledgments[0], losses == 3 ? 10 : losses == 2 ? 0 : losses == 0 ? 1 : 5);
            if (variant == 6)
                ASM_CHECK(addressedBursts[3].start >= acknowledgments.front().end + SimTime(8));
            for (size_t i = 1; i < attempts; ++i) {
                const size_t first = (losses == 3 ? 4 : 3) + 2 * (i - 1);
                const auto& air = addressedBursts[first];
                if (air.scheduled->getSessionId() != addressedBursts[0].scheduled->getSessionId() ||
                    air.frequency != addressedBursts[0].frequency || air.start < acknowledgments[i - 1].end)
                    throw cRuntimeError("Retry changed session or preceded its NACK");
                // Table 23 requires block zero even when only bit 2 remains set.
                verifyChain(first, losses == 3 ? std::vector<int>{0, 1, 3} : losses == 0 ? std::vector<int>{0} : std::vector<int>{0, 2},
                            true, acknowledgments[i], i + 1 == attempts ? 0 : 4);
            }
            const auto received = dynamicPtrCast<const AsmScheduledAddressedData>(deliveries.front());
            if (!received || received->getDestinationId() != receiver || received->getRetransmit() != (losses != 2))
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

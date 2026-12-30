// SPDX-License-Identifier: LGPL-3.0-or-later

#ifndef __INET_ASMMITDMATESTSUPPORT_H
#define __INET_ASMMITDMATESTSUPPORT_H

#include "AsmSocketTestSupport.h"
#include "AsmAccessTestSupport.h"
#include "ardora/physicallayer/wireless/vdes/VdesPhyMode.h"

namespace inet::vdes::test {

class AsmMitdmaProbe : public cSimpleModule, public cListener
{
  private:
    struct Endpoint : AsmSocket::Callback
    {
        AsmSocket socket;
        std::vector<std::pair<uint64_t, AsmServiceResult>> outcomes;
        std::vector<Ptr<const AsmScheduledBroadcastData>> deliveries;

        virtual void socketBound(AsmServiceResult result) override { ASM_CHECK(result == ASM_SUCCESS); }
        virtual void socketClosed() override {}
        virtual void broadcastCompleted(uint64_t id, AsmServiceResult result) override { outcomes.emplace_back(id, result); }
        virtual void broadcastReceived(const Packet& packet) override
        {
            if (const auto data = dynamicPtrCast<const AsmScheduledBroadcastData>(packet.peekData()))
                deliveries.push_back(data);
        }
    };

    struct Burst
    {
        int64_t slot;
        int linkId;
        Hz frequency;
        simtime_t end;
        Ptr<const AsmMitdmaMessage> message;
    };

    std::array<Endpoint, 2> endpoints;
    std::vector<Burst> bursts;
    std::string scenario;
    int reservedSlot = 0;
    cMessage *action = nullptr;
    cMessage *followup = nullptr;
    int step = 0;
    VdesSlotClock clock;
    std::vector<uint8_t> payload;
    simtime_t ordinaryStart = SIMTIME_ZERO;
    std::vector<std::pair<int64_t, int>> usedSlots;
    int ordinaryBursts = 0;
    int loadSent = 0;
    int loadObserved = 0;

    AsmMac *mac(int index) const
    {
        return check_and_cast<AsmMac *>(getParentModule()->getSubmodule("station", index)->getSubmodule("mac"));
    }

    void submitScripted(const Ptr<const Chunk>& chunk, Hz frequency)
    {
        auto packet = new Packet("Scripted MITDMA observation", chunk);
        packet->addTag<PacketProtocolTag>()->setProtocol(&asmProtocol);
        auto band = packet->addTag<SignalBandReq>();
        band->setCenterFrequency(frequency);
        band->setBandwidth(Hz(16000));
        packet->addTag<SignalPowerReq>()->setPower(W(12.5));
        send(packet, "scriptedOut");
    }

    void injectChainBlock(uint8_t counter, uint8_t block, bool corrupt = false)
    {
        const auto message = makeShared<AsmMitdmaMessage>();
        message->setSessionId(7);
        message->setSourceId(244001003);
        message->setBlockCounter(counter);
        message->setBlockId(block);
        message->setApplicationBitsArraySize(block == 0 ? 24 : 8);
        for (size_t i = 0; i < message->getApplicationBitsArraySize(); i++)
            message->setApplicationBits(i, counter == 1);
        if (counter > 1) {
            AsmMitdmaReservation next;
            next.increment = 30;
            next.slots = 3;
            message->setReservations(0, next);
        }
        auto chunk = encodeAsmMitdmaFrame(block == 0 ? 1 : 3, message);
        if (corrupt) {
            auto bytes = chunk->getBytes();
            bytes.back() ^= 1;
            chunk = makeShared<BytesChunk>(bytes);
        }
        submitScripted(chunk, Hz(162000000));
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
        auto radioMedium = getParentModule()->getSubmodule("radioMedium");
        check_and_cast<IRadioMedium *>(radioMedium);
        radioMedium->subscribe(IRadioMedium::signalAddedSignal, this);
        for (size_t i = 0; i < endpoints.size(); i++) {
            auto& endpoint = endpoints[i];
            endpoint.socket.setOutputGate(gate("appOut", i));
            endpoint.socket.setCallback(&endpoint);
            endpoint.socket.bind();
        }
        action = new cMessage("submit MITDMA");
        followup = new cMessage("observe MITDMA");
        reservedSlot = scenario == "contested" ? 2443 : scenario == "opening" ? 2250 :
            scenario == "firstSlot" ? 2442 : scenario == "lastSlot" ? 2444 : 0;
        if (reservedSlot) {
            scenario = "chain";
            scheduleAt(clock.atSlot(2210), followup);
        }
        else if (par("loadSlots").intValue() > 0)
            scheduleAt(clock.atSlot(1450), followup);
        scheduleAt(scenario == "periodic" ? SimTime(119) : scenario == "expiry" ? SimTime(60) : SimTime(59), action);
    }

    virtual void handleMessage(cMessage *message) override
    {
        auto& socket = endpoints[0].socket;
        if (message == followup) {
            if (reservedSlot) {
                // In the clear run the opening uses 2250 and the first
                // three-slot continuation uses 2442–2444. Block one slot.
                auto frame = makeShared<AsmMitdmaMessage>();
                frame->setSourceId(244002000);
                frame->setSessionId(1);
                frame->setBlockCounter(0);
                frame->setApplicationBitsArraySize(24);
                AsmMitdmaReservation next;
                next.increment = reservedSlot - 2210;
                next.slots = 1;
                frame->setReservations(1, next);
                submitScripted(encodeAsmMitdmaFrame(1, frame), Hz(161950000));
                return;
            }
            if (loadSent < par("loadSlots").intValue()) {
                auto ordinary = makeShared<AsmBroadcastMessage>();
                ordinary->setSourceId(244001004);
                submitScripted(encodeAsmFrame(ordinary), Hz(161950000));
                if (++loadSent < par("loadSlots").intValue())
                    scheduleAt(clock.atSlot(1450 + loadSent), followup);
                return;
            }
            if (scenario == "interrupt") {
                const auto ordinary = makeShared<AsmBroadcastMessage>();
                ordinary->setSourceId(244001004);
                submitScripted(encodeAsmFrame(ordinary), bursts.front().frequency);
            }
            else if (scenario == "chainQuiet")
                socket.broadcast(0x2718, {0xaa});
            else {
                const auto next = bursts.back().slot + mac(0)->par("periodicIntervalSlots").intValue();
                ASM_CHECK(mac(1)->isMitdmaExcluded(next));
                ASM_CHECK(!mac(1)->isMitdmaExcluded(next - 1) && !mac(1)->isMitdmaExcluded(next + 1));
            }
            return;
        }
        if (message != action) {
            endpoints.at(message->getArrivalGate()->getIndex()).socket.processMessage(message);
            return;
        }
        if (reservedSlot)
            ASM_CHECK(!mac(0)->isMitdmaExcluded(reservedSlot - 1) && mac(0)->isMitdmaExcluded(reservedSlot) &&
                !mac(0)->isMitdmaExcluded(reservedSlot + 1));
        const auto index = step++;
        if (scenario == "periodic") {
            const bool coded = par("coded").boolValue();
            socket.scheduledBroadcast(0x7476, {uint8_t(index)}, 0, SIMTIME_ZERO, coded, true);
            if (par("queueTogether").boolValue())
                socket.scheduledBroadcast(0x7477, {1}, 0, SIMTIME_ZERO, coded, true);
            else if (index == 0)
                scheduleAt(SimTime(123), action);
        }
        else if (scenario == "expiry") {
            if (index == 0) {
                injectChainBlock(2, 0);
                scheduleAt(SimTime(60.2), action);
            }
            else if (index == 1) {
                ASM_CHECK(!mac(1)->isMitdmaExcluded(2279));
                for (int i = 2280; i < 2283; i++)
                    ASM_CHECK(mac(1)->isMitdmaExcluded(i));
                ASM_CHECK(!mac(1)->isMitdmaExcluded(2283));
                scheduleAt(clock.atSlot(2280), action);
            }
            else if (index == 2) {
                injectChainBlock(1, 1, true);
                scheduleAt(SimTime(121), action);
            }
            else {
                ASM_CHECK(endpoints[1].deliveries.empty());
                injectChainBlock(1, 0);
            }
        }
        else if (scenario == "queued") {
            for (int i = 0; i < 2; ++i)
                socket.scheduledBroadcast(0x3710 + i, std::vector<uint8_t>(65, 0x40 + i), 0, SIMTIME_ZERO, par("coded").boolValue());
        }
        else if (scenario == "dutyChain" && index == 0) {
            for (int i = 0; i < 48; ++i)
                socket.broadcast(0x1000 + i, {});
        }
        else {
            const auto size = scenario == "interrupt" ? 65 : scenario == "chainQuiet" ? 520 : scenario == "dutyChain" ? 160 :
                (par("coded").boolValue() ? 1642 : 2270);
            payload.resize(size);
            for (int i = 0; i < size; i++)
                payload[i] = i % 251;
            socket.scheduledBroadcast(0x3c7d, payload, 1, SIMTIME_ZERO, par("coded").boolValue());
            if (scenario == "interrupt")
                socket.broadcast(0x2718, {0xaa});
            else if (scenario == "chain")
                socket.scheduledBroadcast(0, std::vector<uint8_t>(size + 1), 0, SIMTIME_ZERO, par("coded").boolValue());
        }
    }

    virtual void receiveSignal(cComponent *, simsignal_t, cObject *value, cObject *) override
    {
        Enter_Method_Silent();
        const auto tx = check_and_cast<const ITransmission *>(value);
        if (scenario == "interrupt" && strcmp(tx->getPacket()->getName(), "Scripted MITDMA observation") == 0) {
            ASM_CHECK(bursts.size() == 1);
            const auto& first = bursts.front();
            const auto next = clock.atSlot(first.slot + first.message->getReservations(0).increment);
            const auto analog = check_and_cast<const ScalarTransmissionAnalogModel *>(tx->getAnalogModel());
            ASM_CHECK(analog->getCenterFrequency() == first.frequency);
            ASM_CHECK(tx->getStartTime() == next - SimTime(1, SIMTIME_MS) && tx->getEndTime() > next);
            ++loadObserved;
        }
        if (scenario == "chainQuiet" && strcmp(tx->getPacket()->getName(), "Scripted MITDMA observation") == 0) {
            const auto analog = check_and_cast<const ScalarTransmissionAnalogModel *>(tx->getAnalogModel());
            ASM_CHECK(analog->getCenterFrequency() == Hz(161950000));
            ASM_CHECK(tx->getStartTime() == clock.atSlot(1450 + loadObserved));
            ++loadObserved;
        }
        if (strcmp(tx->getPacket()->getName(), "ASM broadcast") == 0) {
            ASM_CHECK(tx->getEndTime() - tx->getStartTime() == SimTime(248) / 9600);
            ordinaryStart = tx->getStartTime();
            ordinaryBursts++;
            if (scenario == "dutyChain") {
                usedSlots.emplace_back(clock.slotAt(ordinaryStart), 1);
                if (ordinaryBursts == 48)
                    scheduleAt(tx->getEndTime() + SimTime::fromRaw(1), action);
            }
            return;
        }
        if (strcmp(tx->getPacket()->getName(), "ASM Message 1") != 0)
            return;
        const auto packet = tx->getPacket();
        const auto analog = check_and_cast<const ScalarTransmissionAnalogModel *>(tx->getAnalogModel());
        const auto linkId = packet->peekAtFront<BytesChunk>(B(1))->getByte(0);
        const auto frame = decodeAsmMitdmaFrame(*packet);
        ASM_CHECK(frame);
        if (scenario == "queued") {
            // Tables 20 and 27. The final five octets before the CRC
            // hold the counter, ID, three 10-bit reservations and spare bits.
            const auto bytes = packet->peekDataAsBytes()->getBytes();
            ASM_CHECK(bytes.size() >= 9);
            const auto offset = bytes.size() - 9;
            ASM_CHECK(bytes[offset] == (frame->getBlockCounter() << 4 | frame->getBlockId()));
            uint32_t fields = 0;
            for (int i = 1; i <= 4; ++i)
                fields = (fields << 8) | bytes[offset + i];
            ASM_CHECK((fields & 3) == 0);
            for (int i = 0; i < 3; ++i) {
                const auto& booking = frame->getReservations(i);
                const auto field = (fields >> (22 - 10 * i)) & 0x3ff;
                ASM_CHECK((field >> 2) == booking.increment && (field & 3) == booking.slots);
            }
        }
        const auto slot = clock.slotAt(tx->getStartTime());
        ASM_CHECK(clock.atSlot(slot) == tx->getStartTime());
        ASM_CHECK(tx->getEndTime() - tx->getStartTime() == getVdesPhyMode(linkId).getDuration());
        if (!bursts.empty() && (scenario != "queued" || frame->getBlockId() != 0) &&
            (scenario != "dutyChain" || bursts.back().message->getSessionId() == frame->getSessionId())) {
            const auto& prior = bursts.back();
            const auto& next = prior.message->getReservations(0);
            const auto increment = scenario == "periodic" ?
                ((next.increment << 8) | prior.message->getReservations(1).increment) : next.increment;
            ASM_CHECK(prior.slot + increment == slot && prior.frequency == analog->getCenterFrequency());
            if (scenario == "chain" || scenario == "queued")
                ASM_CHECK(next.slots == getVdesPhyMode(linkId).slots && prior.message->getSessionId() == frame->getSessionId());
        }
        else if (scenario == "interrupt")
            scheduleAt(clock.atSlot(slot + frame->getReservations(0).increment) - SimTime(0.001), followup);
        if (scenario == "periodic")
            scheduleAt(tx->getEndTime() + SimTime(0.001), followup);
        bursts.push_back({slot, linkId, analog->getCenterFrequency(), tx->getEndTime(), frame});
        if (scenario == "chainQuiet" && frame->getBlockCounter() == 1)
            scheduleAt(tx->getEndTime() + SimTime::fromRaw(1), followup);
        if (scenario == "dutyChain") {
            usedSlots.emplace_back(slot, linkId == 1 || linkId == 5 ? 1 : linkId == 2 || linkId == 6 ? 2 : 3);
            if (bursts.size() == 1)
                scheduleAt(SimTime(125), action);
        }
    }

    virtual void finish() override
    {
        const auto& deliveries = endpoints[1].deliveries;
        const auto& outcomes = endpoints[0].outcomes;
        if (scenario == "chain") {
            if (deliveries.size() != (reservedSlot ? 2 : 1) || bursts.size() != 15 || outcomes.size() != 2)
                throw cRuntimeError("Expected a complete 15-burst chain, got %zu deliveries, %zu bursts, %zu outcomes (coded=%d)",
                    deliveries.size(), bursts.size(), outcomes.size(), par("coded").boolValue());
            ASM_CHECK(outcomes[0].first == 2 && outcomes[0].second == ASM_FRAME_TOO_LONG);
            ASM_CHECK(outcomes[1].first == 1 && outcomes[1].second == ASM_SUCCESS);
            ASM_CHECK(bursts.front().slot / 2250 == bursts.back().slot / 2250);
            ASM_CHECK(bursts.front().linkId == (par("coded").boolValue() ? 5 : 1));
            ASM_CHECK(bursts.front().slot == (reservedSlot == 2250 ? 2251 : 2250) && bursts.front().frequency == Hz(161950000));
            if (reservedSlot) {
                for (const auto& burst : bursts)
                    ASM_CHECK(burst.slot > reservedSlot || burst.end <= clock.atSlot(reservedSlot));
            }
            else
                ASM_CHECK(bursts[1].slot == 2442);
            // Every announced reservation must identify the corresponding later RF burst.
            for (size_t i = 0; i < bursts.size(); ++i) {
                const auto& burst = bursts[i];
                ASM_CHECK(burst.message->getBlockId() == i);
                ASM_CHECK(burst.message->getBlockCounter() == bursts.size() - i);
                if (i > 0)
                    ASM_CHECK(burst.linkId == (par("coded").boolValue() ? 7 : 3));
                auto slot = burst.slot;
                for (size_t j = 0; j < 3; ++j) {
                    const auto& reservation = burst.message->getReservations(j);
                    if (i + j + 1 < bursts.size()) {
                        ASM_CHECK(reservation.increment >= 20 && reservation.slots == 3);
                        slot += reservation.increment;
                        ASM_CHECK(slot == bursts[i + j + 1].slot);
                    }
                    else
                        ASM_CHECK(reservation.increment == 0 && reservation.slots == 0);
                }
            }
            if (reservedSlot)
                verifyPayload(*deliveries.front(), 0, {0});
            verifyPayload(*deliveries.back(), 0x3c7d, payload);
        }
        else if (scenario == "queued") {
            ASM_CHECK(deliveries.size() == 2 && outcomes.size() == 2 && bursts.size() == 4);
            ASM_CHECK(bursts[2].slot > bursts[1].slot);
            // Table 20 offsets are relative to the preceding reservation.
            // A booking for the next message can appear before the final
            // block. Check every nonzero field against the actual radio.
            bool announced = false;
            for (size_t i = 0; i < bursts.size(); ++i) {
                auto slot = bursts[i].slot;
                bool ended = false;
                for (size_t j = 0; j < 3; ++j) {
                    const auto& booking = bursts[i].message->getReservations(j);
                    if (booking.increment == 0) {
                        ASM_CHECK(booking.slots == 0);
                        ended = true;
                        continue;
                    }
                    const auto target = i + j + 1;
                    ASM_CHECK(!ended && booking.increment >= 20 && target < bursts.size());
                    slot += booking.increment;
                    const auto& next = bursts[target];
                    ASM_CHECK(slot == next.slot && bursts[i].frequency == next.frequency);
                    ASM_CHECK(booking.slots == (target % 2 == 0 ? 1 : 2));
                    if (target == 2)
                        announced = true;
                }
            }
            if (announced)
                EV_INFO << "Queued MITDMA transition announced\n";
            else {
                // A3-5.3.1. One plus two slots at low load require three
                // seconds of quiet before a new independent chain.
                const auto deadline = bursts[1].end + SimTime(3);
                const auto start = clock.atSlot(bursts[2].slot);
                ASM_CHECK(start >= deadline && start < deadline + SimTime(236 * 60) / 2250);
                const bool dual = mac(0)->par("asm2Enabled").boolValue();
                ASM_CHECK(bursts[0].frequency == Hz(161950000));
                ASM_CHECK(bursts[2].frequency == Hz(dual ? 162000000 : 161950000));
                EV_INFO << "Queued MITDMA independent chains after quiet time\n";
            }
            for (int i = 0; i < 2; ++i) {
                ASM_CHECK(outcomes[i].first == i + 1 && outcomes[i].second == ASM_SUCCESS);
                const auto& start = bursts[2 * i];
                const auto& tail = bursts[2 * i + 1];
                ASM_CHECK(start.linkId == (par("coded").boolValue() ? 5 : 1));
                ASM_CHECK(start.message->getSessionId() == tail.message->getSessionId());
                ASM_CHECK(tail.linkId == (par("coded").boolValue() ? 6 : 2));
                ASM_CHECK(start.message->getReservations(0).slots == 2);
                ASM_CHECK(start.message->getBlockCounter() == 2 && tail.message->getBlockCounter() == 1);
                ASM_CHECK(start.message->getBlockId() == 0 && tail.message->getBlockId() == 1);
                verifyPayload(*deliveries[i], 0x3710 + i, std::vector<uint8_t>(65, 0x40 + i));
            }
        }
        else if (scenario == "chainQuiet") {
            ASM_CHECK(deliveries.size() == 1 && outcomes.size() == 2 && bursts.size() >= 2 && ordinaryBursts == 1);
            ASM_CHECK(bursts.size() <= 15 && bursts.front().linkId == 1);
            ASM_CHECK(bursts.front().slot / 2250 == bursts.back().slot / 2250);
            int slots = 0;
            for (const auto& burst : bursts)
                slots += burst.linkId == 1 || burst.linkId == 5 ? 1 : burst.linkId == 2 || burst.linkId == 6 ? 2 : 3;
            ASM_CHECK(loadObserved == par("loadSlots").intValue());
            ASM_CHECK(!loadObserved || bursts.back().end < clock.atSlot(1450 + 2250));
            const int multiplier = loadObserved < 225 ? 1 : loadObserved <= 675 ? 2 : 3;
            const auto deadline = bursts.back().end + SimTime(slots * multiplier);
            // Fixture access always accepts the first free start. Derive that
            // boundary from the measured end and the 2250 slots per UTC minute.
            const auto minuteTicks = 60 * SimTime::getScale();
            const auto nextSlot = (deadline.raw() * 2250 + minuteTicks - 1) / minuteTicks;
            const auto expected = SimTime::fromRaw((nextSlot * minuteTicks + 1125) / 2250);
            ASM_CHECK(ordinaryStart == expected);
            verifyPayload(*deliveries[0], 0x3c7d, payload);
        }
        else if (scenario == "dutyChain") {
            if (ordinaryBursts != 48 || deliveries.size() != 1 || outcomes.size() != 50 || bursts.size() < 3)
                throw cRuntimeError("Expected rolling duty interruption and recovery, got %d broadcasts, %zu deliveries, %zu outcomes, %zu chain bursts",
                    ordinaryBursts, deliveries.size(), outcomes.size(), bursts.size());
            ASM_CHECK(outcomes[48].second == ASM_INTERRUPTED && outcomes[49].second == ASM_SUCCESS);
            int total = 0;
            std::vector<int64_t> occupied;
            for (const auto& [start, count] : usedSlots) {
                total += count;
                for (int i = 0; i < count; ++i) {
                    const auto slot = start + i;
                    occupied.push_back(slot);
                    const auto first = std::lower_bound(occupied.begin(), occupied.end(), slot - 2249);
                    ASM_CHECK(std::distance(first, occupied.end()) <= 50);
                }
            }
            ASM_CHECK(total > 50 && usedSlots[47].first < usedSlots.front().first + 2250);
            verifyPayload(*deliveries[0], 0x3c7d, payload);
        }
        else if (scenario == "periodic") {
            ASM_CHECK(deliveries.size() == 2 && bursts.size() == 2 && outcomes.size() == 2);
            const auto interval = mac(0)->par("periodicIntervalSlots").intValue();
            ASM_CHECK(bursts.back().slot - bursts.front().slot == interval);
            for (const auto& burst : bursts) {
                const auto& high = burst.message->getReservations(0);
                const auto& low = burst.message->getReservations(1);
                const auto& unused = burst.message->getReservations(2);
                ASM_CHECK(burst.message->getBlockCounter() == 0 && high.slots == 0 && low.slots == 1);
                ASM_CHECK((high.increment << 8) + low.increment == interval && unused.increment == 0 && unused.slots == 0);
            }
            const auto third = bursts.back().slot + interval;
            // The silent third opportunity carries no new announcement.
            ASM_CHECK(simTime() > VdesSlotClock().atSlot(third + 1));
            ASM_CHECK(!mac(1)->isMitdmaExcluded(third + interval));
            verifyPayload(*deliveries[0], 0x7476, {0});
            const bool queued = par("queueTogether").boolValue();
            verifyPayload(*deliveries[1], queued ? 0x7477 : 0x7476, {1});
            if (queued) {
                ASM_CHECK(bursts[0].frequency == bursts[1].frequency &&
                    bursts[0].linkId == (par("coded").boolValue() ? 5 : 1) && bursts[0].linkId == bursts[1].linkId);
                for (int i = 0; i < 2; ++i)
                    ASM_CHECK(outcomes[i].first == i + 1 && outcomes[i].second == ASM_SUCCESS);
                EV_INFO << "Queued recurring MITDMA transmission used its announced slot\n";
            }
        }
        else if (scenario == "expiry") {
            ASM_CHECK(deliveries.size() == 1 && deliveries.front()->getSessionId() == 7);
            verifyPayload(*deliveries[0], 0xffff, {0xff});
        }
        else {
            ASM_CHECK(bursts.size() == 1 && deliveries.empty() && outcomes.size() == 2);
            ASM_CHECK(outcomes[0].first == 1 && outcomes[0].second == ASM_INTERRUPTED);
            ASM_CHECK(outcomes[1].first == 2 && outcomes[1].second == ASM_SUCCESS);
            ASM_CHECK(loadObserved == 1 && ordinaryBursts == 1);
            ASM_CHECK(ordinaryStart >= bursts.front().end + SimTime(1));
        }
        EV << "ASM MITDMA observations passed\n";
    }

  public:
    virtual ~AsmMitdmaProbe()
    {
        cancelAndDelete(action);
        cancelAndDelete(followup);
    }
};

Define_Module(AsmMitdmaProbe);

} // namespace inet::vdes::test

#endif

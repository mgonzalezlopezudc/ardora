// SPDX-License-Identifier: LGPL-3.0-or-later

#ifndef __INET_ASMACCESSTESTSUPPORT_H
#define __INET_ASMACCESSTESTSUPPORT_H

#include "AsmSocketTestSupport.h"
#include <set>
#include "inet/common/ProtocolTag_m.h"
#include "inet/physicallayer/wireless/common/contract/packetlevel/IRadio.h"
#include "ardora/linklayer/ais/AisMessage_m.h"
#include "ardora/linklayer/vdes/asm/AsmFrameCodec.h"
#include "ardora/linklayer/vdes/asm/AsmMac.h"
#include "inet/physicallayer/wireless/common/analogmodel/scalar/ScalarTransmissionAnalogModel.h"
#include "inet/physicallayer/wireless/common/contract/packetlevel/IRadioMedium.h"
#include "inet/physicallayer/wireless/common/contract/packetlevel/SignalTag_m.h"

namespace inet::vdes::test {

using namespace units::values;
using namespace physicallayer;
using namespace asm_;

class FixtureAsmMac : public AsmMac
{
  private:
    unsigned draws = 0;
    mutable bool spareWithheld = false;
    mutable bool spareOffered = false;

    // Eight candidates give 12.5%, then 12.5 + (100 - 12.5) / 8.
    // Test below, at and above each threshold on its corresponding attempt.
    static double boundaryDraw(int trial, unsigned attempt, unsigned candidates = 8)
    {
        if (attempt < unsigned(trial / 3))
            return 99;
        if (attempt > unsigned(trial / 3))
            return 0;
        const double initial = 100.0 / candidates;
        const double threshold = trial < 3 ? initial : initial + (100.0 - initial) / candidates;
        return threshold + (trial % 3 - 1) * 0.0001;
    }

  public:
    bool observedSpare(bool offered) const { return spareWithheld && spareOffered == offered; }

  protected:
    virtual double drawAccessProbability() override
    {
        if (par("scenario").stdstringValue() == "liveRatdma") {
            const int pattern = par("accessPattern").intValue();
            if (pattern >= 23)
                return 0;
            if (pattern >= 17)
                return boundaryDraw(pattern - 17, draws++, 12);
            if (pattern >= 15)
                return draws++ < 7 ? 99 : 0;
            if (pattern < 2 || pattern == 14)
                return 0;
            return boundaryDraw((pattern - 2) % 6, draws++);
        }
        if (par("scenario").stdstringValue() != "ratdma")
            return 0;
        const auto pattern = par("accessPattern").intValue();
        // Decline the first (tier 2) slot to expose the next admitted tier.
        if (pattern >= 20)
            return draws++ == 0 ? 99 : 0;
        if (pattern >= 16)
            return 0;
        const auto attempt = draws++;
        // Repeat the static trials after replacing the unavailable slot 2486 with 2494.
        if (pattern >= 4)
            return boundaryDraw((pattern - 4) % 6, attempt);
        if (pattern == 1)
            return attempt < 8 ? 99 : 0;
        if (pattern == 2 && attempt == 0)
            return 13;
        if (pattern == 3)
            return 0;
        if (attempt == 0)
            return 99;
        return attempt == 1 ? 23.4375 : 0;
    }

    virtual bool isCandidateFree(int channel, int64_t slot) const override
    {
        // The late reservation arrives over the radio. Control only the
        // availability of the last spare in the original selection interval.
        if (par("scenario").stdstringValue() == "liveRatdma" && slot == 2734 &&
            par("accessPattern").intValue() >= 15 && par("accessPattern").intValue() <= 16) {
            if (par("accessPattern").intValue() == 16 || simTime() < VdesSlotClock().atSlot(2700)) {
                spareWithheld = true;
                return false;
            }
            const bool free = AsmMac::isCandidateFree(channel, slot);
            spareOffered |= free;
            return free;
        }
        if (par("scenario").stdstringValue() == "ratdma") {
            const auto pattern = par("accessPattern").intValue();
            // A terrestrial arrival covers 2250. Decoded AIS bookings
            // cover both channels at 2251 and just A at 2252.
            // Omit slot 2253 because the local equipment can claim it at frame start.
            if (pattern >= 18)
                return slot >= 2250 && slot != 2253 && slot <= 2262 - (pattern - 18) &&
                    (channel == 0 || slot != 2254);
            // A3-4.5.3. On ASM1 slot 2250 has tier 3. Slots 2251
            // onwards have tier 1 until the transmitting channel closes.
            if (pattern >= 16)
                return slot >= (channel == 0 ? 2250 : 2251) && slot <= (pattern == 16 ? 2258 : 2257);
            const auto changed = simTime() >= VdesSlotClock().atSlot(2486);
            if ((pattern == 2 || pattern == 3 || pattern >= 10) && slot == 2486 && changed)
                return false;
            if ((pattern == 2 || pattern >= 10) && slot == 2494 && changed)
                return true;
            return (slot >= 2250 && slot < 2257) || (slot >= 2486 && slot < 2494) ||
                   (slot >= 2721 && slot < 2729);
        }
        if (par("scenario").stdstringValue() == "channel" && channel == 0 && slot >= 2325)
            return false;
        return AsmMac::isCandidateFree(channel, slot);
    }
};

Define_Module(FixtureAsmMac);

class AsmAccessProbe : public cSimpleModule, public cListener
{
  private:
    struct Sent
    {
        simtime_t start;
        simtime_t end;
        Hz frequency;
        Ptr<const AsmBroadcastMessage> frame;
    };

    std::array<AsmEndpoint, 2> endpoints;
    std::vector<Sent> sent;
    int entryBursts = 0;
    std::string scenario;
    cMessage *action = nullptr;
    std::array<uint64_t, 3> queuedIds;
    int loadSlots = 0;
    bool peerChannelChecked = false;
    std::vector<simtime_t> relayReceptions;

    std::array<bool, 2> externalArrivals{};

    std::array<simtime_t, 2> presentationTimes{};
    std::vector<std::pair<simtime_t, std::string>> repeatedVdm;

    bool automaticRelay() const { return scenario == "encapsulation" && par("accessPattern").intValue() == 10; }

    int innerType() const
    {
        switch (par("accessPattern").intValue()) {
            case 5: return 26;
            case 8: return 25;
            case 9: return 14;
            case 11: return 6;
            case 12: return 12;
            case 13: return 21;
            default: return 8;
        }
    }

    // M.2092-2 Table 26. The repeater and original AIS sender have
    // different identities. Pack the header and inner data MSB first.
    std::vector<uint8_t> repeatedBlock() const
    {
        const bool shortVector = par("accessPattern").intValue() == 4;
        std::vector<uint8_t> bytes(45);
        bytes[0] = 1; // Link ID, outside the CRC
        int bit = 8;
        const auto append = [&](uint32_t value, int width) {
            for (int i = width - 1; i >= 0; --i, ++bit)
                bytes.at(bit / 8) |= ((value >> i) & 1) << (7 - bit % 8);
        };
        append(0, 5); // Message 0, retransmit flag clear
        append(1, 2);
        append(7, 6);
        append(244001003, 32);
        const int length = shortVector ? 72 : innerType() == 21 ? 272 : innerType() == 12 ? 96 : 88;
        append(length, 11);
        append(innerType(), 6);
        append(0, 2);
        append(244001099, 30);
        append(0, 2);
        if (shortVector)
            append(0x45abaa55, 32);
        else if (innerType() == 6 || innerType() == 12) {
            append(244001002, 30);
            append(0, 2);
            if (innerType() == 6)
                append(0xabcd, 16);
            else
                append(0x5054d4, 24);
        }
        else if (innerType() == 21) {
            while (bit < 64 + length)
                append(0, 1);
        }
        else if (innerType() == 14) {
            append(0x5054d4, 24); // Table 61 six-bit text TESTTEST
            append(0x5054d4, 24);
        }
        else {
            // Only the six-bit message ID differs for 8, 25 and 26.
            // Table 81 uses four spare bits and a cleared selector/state.
            // Table 79 treats all 48 bits as unstructured binary data.
            append(0xabcdef, 24);
            append(0, 4);
            append(0, 20);
        }
        ASM_CHECK(bit == 8 + 56 + length);
        uint32_t crc = 0xffffffff;
        for (size_t i = 1; i < bytes.size(); ++i) {
            crc ^= uint32_t(bytes[i]) << 24;
            for (int j = 0; j < 8; ++j)
                crc = (crc << 1) ^ (crc & 0x80000000 ? 0x04c11db7 : 0);
        }
        for (int shift = 24; shift >= 0; shift -= 8)
            bytes.push_back(crc >> shift);
        return bytes;
    }

    bool externalRelay() const
    {
        const auto pattern = par("accessPattern").intValue();
        return scenario == "encapsulation" && (pattern == 4 || pattern == 5 || (pattern >= 7 && pattern <= 9) || (pattern >= 11 && pattern <= 13));
    }

    bool passive() const { return scenario == "encapsulation" && par("accessPattern").intValue() == 6; }
    bool relay() const { return automaticRelay() || passive() || (scenario == "encapsulation" && par("accessPattern").intValue() == 3); }
    int originalMmsi() const { return passive() || automaticRelay() ? 244001099 : 244001001; }

    simtime_t encapsulationTime(int index) const
    {
        const int pattern = par("accessPattern").intValue();
        if (relay())
            return VdesSlotClock().atSlot(index ? 2625 : 2288);
        if (!pattern)
            return SimTime(index ? 70 : 61);
        return VdesSlotClock().atSlot(index ? 2625 : 2288) + SimTime::fromRaw(pattern == 1 ? -1 : 1);
    }

    bool peerSelection() const
    {
        return scenario == "entryLearned" && par("accessPattern").intValue() >= 8;
    }
    int loadSent = -2;
    int reservedSlots = 0;
    bool submitted = false;
    bool lateReservationChecked = false;
    int offChannelArrivals = 0;
    unsigned advertisedCount = 0;
    std::array<std::set<int64_t>, 2> detectedLoad;
    std::array<std::set<int64_t>, 2> emittedLoad;
    std::set<uint32_t> startupSources;
    std::vector<uint32_t> laterSources;
    std::vector<uint32_t> startupTails;
    size_t startupBlocksSent = 0;
    bool earlyLoad = false;

    int liveBlockedSlots() const
    {
        const int pattern = par("accessPattern").intValue();
        return pattern >= 17 ? 223 : pattern >= 14 ? 226 : pattern == 1 ? 228 : 227;
    }

    void sendScripted(Packet *packet, int channel = 0, W power = W(12.5))
    {
        packet->addTag<PacketProtocolTag>()->setProtocol(&asmProtocol);
        auto band = packet->addTag<SignalBandReq>();
        band->setCenterFrequency(Hz(channel == 0 ? 161950000 : 162000000));
        band->setBandwidth(Hz(16000));
        packet->addTag<SignalPowerReq>()->setPower(power);
        send(packet, "scriptedOut");
    }

    void reserveSlots(int64_t first, int span, int channel = 0)
    {
        const auto message = makeShared<AsmMitdmaMessage>();
        message->setSessionId(1);
        message->setSourceId(244002000 + advertisedCount++);
        message->setBlockCounter(2);
        message->setApplicationBitsArraySize(24);
        const auto now = VdesSlotClock().slotAt(simTime());
        AsmMitdmaReservation next;
        next.increment = first - now;
        next.slots = span;
        message->setReservations(0, next);
        auto packet = new Packet("Scripted reservation", encodeAsmMitdmaFrame(1, message));
        sendScripted(packet, channel);
    }

    void sendStartupBlock(const Ptr<AsmMitdmaMessage>& message)
    {
        auto packet = new Packet("Startup reservation", encodeAsmMitdmaFrame(message->getBlockId() == 1 ? 3 : 1, message));
        sendScripted(packet);
    }

    // Table 27. The two chains share a session and application ID.
    // Reverse the completion order, then change just the first tail's
    // source to distinguish source matching from matching by slot.
    void sendStartupChains(int pattern)
    {
        // Repeat the first completed session and use a third source as
        // a positive control for the same application and session IDs.
        // Preserve the original 20-slot reservation increment in the
        // repeated chain. Only the frame of the second pair changes.
        const int firstTail = pattern >= 6 ? 2160 : 2200;
        const int repeat = pattern == 7 ? 2260 : 2210;
        const std::array<int, 8> slots{2140, 2142, firstTail, firstTail + 3,
            repeat, repeat + 2, repeat + 20, repeat + 23};
        const size_t index = startupBlocksSent++;
        ASM_CHECK(index < slots.size() && simTime() == VdesSlotClock().atSlot(slots[index]));
        const bool tail = index % 4 >= 2;
        const bool reverse = pattern == 4;
        const bool second = tail ? ((index == 3) != reverse) : index == 1;
        const bool unmatched = pattern == 5 && index == 2;
        auto message = makeShared<AsmMitdmaMessage>();
        message->setSessionId(1);
        message->setSourceId(index >= 4 ? (index % 2 ? 244002002 : 244002000) :
            unmatched ? 244002002 : 244002000 + second);
        message->setBlockCounter(tail ? 1 : 2);
        message->setBlockId(tail ? 1 : 0);
        message->setApplicationBitsArraySize(tail ? 1280 : 256);
        for (size_t i = 0; i < message->getApplicationBitsArraySize(); ++i) {
            if (!tail && i < 16)
                message->setApplicationBits(i, (0x3711 >> (15 - i)) & 1);
            else
                message->setApplicationBits(i, tail ? (i % 2 == second) : second);
        }
        if (!tail) {
            AsmMitdmaReservation next;
            next.increment = slots[index >= 4 ? index + 2 : second != reverse ? 3 : 2] - slots[index];
            next.slots = 3;
            message->setReservations(0, next);
        }
        sendStartupBlock(message);
        if (index + 1 < (pattern >= 6 ? slots.size() : 4))
            scheduleAt(VdesSlotClock().atSlot(slots[index + 1]), action);
    }

    bool pairedLoad() const
    {
        return scenario == "quietWindow" && par("accessPattern").intValue() >= 8;
    }

    bool straddlesWindow() const
    {
        const int pattern = par("accessPattern").intValue();
        return scenario == "quietWindow" && (pattern == 6 || pattern == 7);
    }

    void submitLoadBlock(bool continuation)
    {
        auto msg = makeShared<AsmMitdmaMessage>();
        msg->setSessionId(1);
        msg->setSourceId(244001004);
        msg->setBlockCounter(continuation ? 1 : 2);
        msg->setBlockId(continuation ? 1 : 0);
        msg->setApplicationBitsArraySize(continuation ? 1280 : 256);
        if (!continuation) {
            AsmMitdmaReservation next;
            next.increment = 20;
            next.slots = 3;
            msg->setReservations(0, next);
        }
        auto packet = new Packet("Scripted ASM", encodeAsmMitdmaFrame(continuation ? 3 : 1, msg));
        sendScripted(packet);
    }

    void submitScripted(int channel = 0, W power = W(12.5), bool corrupt = false)
    {
        auto msg = makeShared<AsmBroadcastMessage>();
        msg->setSourceId(244001003);
        msg->setApplicationId(0x0123);
        auto block = encodeAsmFrame(msg);
        if (corrupt) {
            auto bytes = block->getBytes();
            bytes.back() ^= 1;
            block = makeShared<BytesChunk>(bytes);
        }
        auto packet = new Packet("Scripted ASM", block);
        sendScripted(packet, channel, power);
    }

  protected:
    using cListener::finish;

    virtual void initialize() override
    {
        scenario = par("scenario").stdstringValue();
        if (scenario == "quietWindow" || scenario == "entryLearned")
            getParentModule()->getSubmodule("station", 0)->getSubmodule("radioPort")->subscribe("packetSentToUpper", this);
        if (scenario == "liveRatdma" && par("accessPattern").intValue() >= 23)
            getParentModule()->getSubmodule("station", 0)->getSubmodule("radioPort")->subscribe("packetSentToUpper", this);
        if (externalRelay())
            for (int i : {0, 1}) {
                auto station = getParentModule()->getSubmodule("station", i);
                station->getSubmodule("radioPort")->subscribe("packetSentToUpper", this);
                station->getSubmodule("mac")->subscribe("encapsulatedVdm", this);
            }
        if (automaticRelay())
            getParentModule()->getSubmodule("station", 1)->getSubmodule("mac")->subscribe("encapsulatedVdm", this);
        if (relay())
            getParentModule()->getSubmodule("listener")->subscribe("reportReceived", this);
        loadSlots = par("loadSlots").intValue();
        getParentModule()->getSubmodule("radioMedium")->subscribe(IRadioMedium::signalAddedSignal, this);
        for (size_t i = 0; i < endpoints.size(); i++) {
            auto& endpoint = endpoints[i];
            endpoint.socket.setOutputGate(gate("appOut", i));
            endpoint.socket.setCallback(&endpoint);
            endpoint.socket.bind();
        }
        action = new cMessage("submit ASM");
        if (scenario == "quietWindow" && !pairedLoad()) {
            const int pattern = par("accessPattern").intValue();
            scheduleAt(VdesSlotClock().atSlot(pattern >= 1 && pattern <= 4 ? 2 : 0), action);
        }
        else
            scheduleAt(scenario == "encapsulation" ? encapsulationTime(0) : SimTime(1), action);
    }

    virtual void handleMessage(cMessage *message) override
    {
        if (message != action) {
            endpoints.at(message->getArrivalGate()->getIndex()).socket.processMessage(message);
            return;
        }
        auto& socket = endpoints[0].socket;
        if (peerSelection()) {
            const int pattern = par("accessPattern").intValue();
            if (simTime() == SimTime(1)) {
                submitScripted(1, W(12.5), pattern == 11);
                scheduleAt(VdesSlotClock().atSlot(pattern == 12 ? 2287 : 2286), action);
            }
            else {
                const auto mac = check_and_cast<AsmMac *>(getParentModule()->getSubmodule("station", 0)->getSubmodule("mac"));
                ASM_CHECK(!mac->heardPeer(244001003, 0) && mac->heardPeer(244001003, 1) == (pattern < 11));
                ASM_CHECK(!mac->heardPeer(244001004, 1));
                socket.sendAddressed(pattern == 9 ? 244001004 : 244001003, 0x3711, {0xaa});
            }
        }
        else if (externalRelay()) {
            auto packet = new Packet("External repeater", makeShared<BytesChunk>(repeatedBlock()));
            sendScripted(packet);
        }
        else if (relay()) {
            const bool first = simTime() == encapsulationTime(0);
            const auto identifier = first ? 0x45ab : 0x72cd;
            auto data = makeShared<ais::AisBinaryBroadcast>();
            data->setMmsi(originalMmsi());
            data->setDac(identifier >> 6);
            data->setFi(identifier & 63);
            data->setChunkLength(b(72));
            data->setApplicationDataArraySize(2);
            data->setApplicationData(0, first ? 0xaa : 0x3c);
            data->setApplicationData(1, first ? 0x55 : 0x96);
            if (automaticRelay() && !first) {
                // Message 26. One 24-bit application word, four spare bits
                // and an ITDMA selector with a nonzero communication state.
                auto binary = makeShared<ais::AisRelayPayload>();
                binary->setMessageId(26);
                binary->setMmsi(originalMmsi());
                binary->setChunkLength(b(88));
                binary->setBodyArraySize(50);
                for (int i = 0; i < 50; ++i)
                    binary->setBody(i, (0xabcdef0abcdeULL >> (49 - i)) & 1);
                auto packet = new Packet("Original Message 26", binary);
                packet->setKind(1);
                sendDirect(packet, getParentModule()->getSubmodule("original")->getSubmodule("aisMac")->gate("scriptedIn"));
                return;
            }
            auto packet = new Packet("Original Message 8", data);
            packet->setKind(first ? 0 : 1);
            sendDirect(packet, getParentModule()->getSubmodule("original")->getSubmodule("aisMac")->gate("scriptedIn"));
            if (first)
                scheduleAt(encapsulationTime(1), action);
        }
        else if (scenario == "encapsulation") {
            if (simTime() == encapsulationTime(0)) {
                socket.broadcast(0x45ab, {0xaa, 0x55}, 0, SIMTIME_ZERO, 0);
                scheduleAt(encapsulationTime(1), action);
            }
            else
                socket.broadcast(0x72cd, {0x3c, 0x96}, 0, SIMTIME_ZERO, 0);
        }
        else if (scenario == "quietWindow" && !pairedLoad() && !earlyLoad) {
            const int pattern = par("accessPattern").intValue();
            // The receiver powers up during a chain. Only its three-slot
            // continuation reaches the receiver, starting at slot zero.
            if (straddlesWindow())
                submitLoadBlock(true);
            else
                submitScripted(pattern == 2 ? 1 : 0, pattern == 3 ? W(1e-18) : W(12.5));
            earlyLoad = true;
            scheduleAt(SimTime(1), action);
        }
        else if (simTime() == SimTime(1)) {
            if (scenario == "delivery") {
                socket.broadcast(0x45ab, {0xaa, 0x55}, 0, SIMTIME_ZERO, 0);
                socket.broadcast(0x1234, {0x87});
                socket.broadcast(0x45ab, {}, 0, SIMTIME_ZERO, 0, 6);
                socket.broadcast(0, std::vector<uint8_t>(36));
            }
            else if (scenario == "queue") {
                socket.broadcast(7, {1});
                socket.broadcast(8, {2});
                socket.broadcast(9, {3}, 1);
                socket.broadcast(10, {4}, 2, SimTime(1.25));
                scheduleAt(SimTime(3.1), action);
            }
            else if (scenario == "liveRatdma") {
                scheduleAt(VdesSlotClock().atSlot(2266), action);
            }
            else if (scenario == "entry") {
                socket.broadcast(11, {});
                socket.broadcast(12, {}, 0, SimTime(2));
                scheduleAt(SimTime(3), action);
            }
            else if (scenario == "entryLearned") {
                socket.broadcast(0x3711, {});
                scheduleAt(VdesSlotClock().atSlot(par("accessPattern").intValue() >= 3 ? 2140 : 2200), action);
            }
            else if (scenario == "quiet" && loadSlots == 0) {
                for (int i = 0; i < 51; i++)
                    socket.broadcast(16 + i, {});
            }
            else {
                socket.broadcast(13, {});
                if (scenario == "channel" || scenario == "quiet" || scenario == "quietWindow")
                    socket.broadcast(14, {});
                if (scenario == "channel" || pairedLoad())
                    socket.broadcast(15, {});
                if (pairedLoad()) {
                    // Start at slot 1500 without the off-grid sensitivity
                    // controls. Each detected burst occupies just one slot.
                    loadSent = 0;
                    scheduleAt(SimTime(40), action);
                }
                else if (scenario == "quiet" || scenario == "quietWindow")
                    scheduleAt(SimTime(39), action);
            }
        }
        else if (scenario == "liveRatdma") {
            const int blocked = liveBlockedSlots();
            if (reservedSlots < blocked) {
                const int span = std::min(3, blocked - reservedSlots);
                reserveSlots(2500 + reservedSlots, span);
                reservedSlots += span;
                scheduleAt(reservedSlots < blocked ? VdesSlotClock().atSlot(2266 + reservedSlots) : VdesSlotClock().atSlot(2500) - SimTime::fromRaw(1), action);
            }
            else if (submitted) {
                const int pattern = par("accessPattern").intValue();
                if (!lateReservationChecked) {
                    if (pattern == 23) {
                        auto frame = makeShared<AsmBroadcastMessage>();
                        frame->setSourceId(244002099);
                        sendScripted(new Packet("Off-channel ordinary ASM", encodeAsmFrame(frame)), 1);
                    }
                    else
                        reserveSlots(2500 + blocked, 1, pattern == 24 || pattern == 25 ? 1 : 0);
                    lateReservationChecked = true;
                    scheduleAt(VdesSlotClock().atSlot(2701), action);
                }
                else {
                    const auto mac = check_and_cast<AsmMac *>(getParentModule()->getSubmodule("station", 0)->getSubmodule("mac"));
                    ASM_CHECK(mac->isMitdmaExcluded(2500 + blocked) == (pattern != 23 && pattern != 25));
                }
            }
            else {
                const auto mac = check_and_cast<AsmMac *>(getParentModule()->getSubmodule("station", 0)->getSubmodule("mac"));
                // Confirm the live MAC learned every independently advertised slot before its first access.
                for (int i = 0; i < 235; ++i)
                    if (mac->isMitdmaExcluded(2500 + i) != (i < blocked))
                        throw cRuntimeError("Live reservation differs at slot %d", 2500 + i);
                const int pattern = par("accessPattern").intValue();
                socket.broadcast(0x7365, {});
                submitted = true;
                if ((pattern >= 8 && pattern <= 16) || pattern >= 23)
                    scheduleAt(VdesSlotClock().atSlot(2700), action);
            }
        }
        else if (scenario == "entryLearned") {
            const int pattern = par("accessPattern").intValue();
            if (pattern >= 3) {
                sendStartupChains(pattern);
                return;
            }
            const bool second = simTime() == VdesSlotClock().atSlot(2202);
            if (simTime() == VdesSlotClock().atSlot(2200) || second) {
                auto message = makeShared<AsmMitdmaMessage>();
                message->setSessionId(1);
                message->setSourceId(244002000 + (pattern == 2 ? int(second) : pattern));
                message->setBlockCounter(0);
                message->setApplicationBitsArraySize(24);
                AsmMitdmaReservation high;
                AsmMitdmaReservation low;
                low.increment = second ? 49 : 50;
                low.slots = 1;
                message->setReservations(0, high);
                message->setReservations(1, low);
                sendStartupBlock(message);
                scheduleAt(pattern == 2 && !second ? VdesSlotClock().atSlot(2202) : SimTime(59), action);
            }
            else {
                const auto mac = check_and_cast<AsmMac *>(getParentModule()->getSubmodule("station", 0)->getSubmodule("mac"));
                for (auto source : startupSources)
                    ASM_CHECK(mac->heardPeer(source, 0) && !mac->heardPeer(source, 1));
                ASM_CHECK(startupSources.size() == (pattern == 2 ? 2 : 1) && mac->isMitdmaExcluded(2250));
                ASM_CHECK(mac->isMitdmaExcluded(2251) == (pattern == 2) && !mac->isMitdmaExcluded(2252));
            }
        }
        else if (scenario == "quiet" || scenario == "quietWindow") {
            if (loadSent == -2) {
                submitScripted(0, W(1e-12));
                scheduleAt(SimTime(39.1), action);
            }
            else if (loadSent == -1) {
                submitScripted(1);
                scheduleAt(SimTime(40), action);
            }
            else {
                // Replace four single slots with a two-block chain at 1501 and 1521–1523.
                const int pattern = par("accessPattern").intValue();
                if (scenario == "quietWindow" && (pattern == 4 || pattern == 5) && (loadSent == 1 || loadSent == 21)) {
                    submitLoadBlock(loadSent == 21);
                    if (loadSent == 21)
                        loadSent += 2;
                }
                else
                    submitScripted(scenario == "quietWindow" && pattern >= 10 ? 1 : 0, W(12.5), loadSent == 0);
                if (loadSent + 1 < loadSlots)
                    scheduleAt(VdesSlotClock().atSlot(1500 + loadSent + 1), action);
            }
            loadSent++;
        }
        else if (scenario == "queue" && simTime() == SimTime(3.1)) {
            socket.destroy();
            socket.bind();
            scheduleAt(SimTime(4), action);
        }
        else if (scenario == "queue") {
            queuedIds[0] = socket.broadcast(7, {1});
            queuedIds[1] = socket.broadcast(8, {2});
            queuedIds[2] = socket.broadcast(9, {3}, 1);
        }
        else
            submitScripted();
    }

    virtual void receiveSignal(cComponent *source, simsignal_t signal, const char *value, cObject *) override
    {
        ASM_CHECK(signal == registerSignal("encapsulatedVdm"));
        if (automaticRelay()) {
            repeatedVdm.emplace_back(simTime(), value);
            return;
        }
        const auto index = source->getParentModule()->getIndex();
        ASM_CHECK(externalArrivals.at(index) && presentationTimes.at(index) == SIMTIME_ZERO);
        presentationTimes[index] = simTime();
        // Frozen six-bit armoring, fill count and XOR checksum for ASM 1.
        const char *expected = nullptr;
        switch (innerType()) {
            case 6: expected = "!AIVDM,1,1,,A,63`daBhr;:>`btl,2*39\r\n"; break;
            case 8: expected = "!AIVDM,1,1,,A,83`daBjckNt0000,2*50\r\n"; break;
            case 12: expected = "!AIVDM,1,1,,A,<3`daBhr;:>`D5CD,0*3D\r\n"; break;
            case 14: expected = "!AIVDM,1,1,,A,>3`daBi@E=A@E=@,2*66\r\n"; break;
            case 21: expected = "!AIVDM,1,1,,A,E3`daBh000000000000000000000000000000000000000,4*2B\r\n"; break;
            case 25: expected = "!AIVDM,1,1,,A,I3`daBjckNt0000,2*21\r\n"; break;
            case 26: expected = "!AIVDM,1,1,,A,J3`daBjckNt0000,2*22\r\n"; break;
        }
        if (par("accessPattern").intValue() == 4)
            expected = "!AIVDM,1,1,,A,83`daBi5braE,0*62\r\n";
        ASM_CHECK(expected && std::string(value) == expected);
    }

    virtual void receiveSignal(cComponent *source, simsignal_t signal, cObject *object, cObject *) override
    {
        if (signal == registerSignal("reportReceived")) {
            Enter_Method_Silent();
            const auto packet = check_and_cast<const Packet *>(object);
            const auto index = relayReceptions.size();
            if (automaticRelay() && index == 1) {
                const auto binary = packet->peekAtFront<ais::AisRelayPayload>();
                ASM_CHECK(binary->getMessageId() == 26 && binary->getMmsi() == originalMmsi() &&
                    binary->getBodyArraySize() == 50 && binary->getBody(30));
                relayReceptions.push_back(simTime());
                return;
            }
            const auto data = packet->peekAtFront<ais::AisBinaryBroadcast>();
            ASM_CHECK(index < 2 && data->getMmsi() == originalMmsi() && data->getApplicationDataArraySize() == 2);
            ASM_CHECK(packet->getTag<SignalBandInd>()->getCenterFrequency() == Hz(index ? 162025000 : 161975000));
            ASM_CHECK(simTime() > encapsulationTime(index) && simTime() < encapsulationTime(index) + SimTime(2) / 75);
            relayReceptions.push_back(simTime());
            if (passive() || automaticRelay())
                return;
            endpoints[0].socket.broadcast((data->getDac() << 6) | data->getFi(),
                {data->getApplicationData(0), data->getApplicationData(1)}, 0, SIMTIME_ZERO, 0);
            return;
        }
        if (signal == registerSignal("packetSentToUpper")) {
            const auto packet = check_and_cast<const Packet *>(object);
            if (scenario == "liveRatdma" && packet->getTag<SignalBandInd>()->getCenterFrequency() == Hz(162000000)) {
                ASM_CHECK(!packet->hasBitError() && simTime() > VdesSlotClock().atSlot(2700));
                const int pattern = par("accessPattern").intValue();
                if (pattern == 23)
                    ASM_CHECK(packet->isName("Off-channel ordinary ASM") && decodeAsmFrame(*packet));
                else {
                    const auto frame = decodeAsmMitdmaFrame(*packet);
                    ASM_CHECK(frame && frame->getReservations(0).increment == 23 && frame->getReservations(0).slots == 1);
                }
                ++offChannelArrivals;
            }
            if (packet->isName("External repeater")) {
                ASM_CHECK(!packet->hasBitError() && packet->peekDataAsBytes()->getBytes() == repeatedBlock());
                const auto index = source->getParentModule()->getParentModule()->getIndex();
                ASM_CHECK(!externalArrivals.at(index));
                externalArrivals[index] = true;
            }
            if (scenario == "quietWindow" && packet->isName("Scripted ASM")) {
                const bool continuation = packet->getDataLength() == B(177);
                const auto slot = VdesSlotClock().slotAt(simTime() - SimTime(continuation ? 760 : 248) / 9600);
                if (continuation) {
                    const auto frame = decodeAsmMitdmaFrame(*packet);
                    ASM_CHECK(slot == (straddlesWindow() ? 0 : 1521) && frame && frame->getSourceId() == 244001004 && frame->getBlockId() == 1);
                }
                const int channel = check_and_cast<cModule *>(source)->getIndex();
                // Off-grid bursts can occupy two slots even with a one-slot payload.
                const auto last = VdesSlotClock().slotAt(simTime() - SimTime::fromRaw(1));
                for (auto current = slot; current <= last; ++current) {
                    ASM_CHECK(emittedLoad.at(channel).count(current) == 1);
                    ASM_CHECK(detectedLoad.at(channel).insert(current).second);
                }
            }
            if (scenario == "entryLearned" && packet->isName("Startup reservation")) {
                const auto frame = decodeAsmMitdmaFrame(*packet);
                const int pattern = par("accessPattern").intValue();
                if (pattern >= 6 && simTime() >= VdesSlotClock().atSlot(2210)) {
                    ASM_CHECK(frame && frame->getSessionId() == 1 && frame->getBlockId() == laterSources.size() / 2);
                    laterSources.push_back(frame->getSourceId());
                    return;
                }
                if (pattern >= 3 && frame && frame->getBlockId() == 1) {
                    ASM_CHECK(frame->getSessionId() == 1 && frame->getBlockCounter() == 1);
                    startupTails.push_back(frame->getSourceId());
                    return;
                }
                const auto expected = pattern >= 2 ? startupSources.size() : size_t(pattern);
                ASM_CHECK(frame && frame->getSessionId() == 1 && frame->getSourceId() == 244002000 + expected);
                ASM_CHECK(startupSources.insert(frame->getSourceId()).second);
            }
            return;
        }
        const auto tx = check_and_cast<const ITransmission *>(object);
        if (externalRelay()) {
            // Neither addressed nor broadcast Message 0 allows a return ACK.
            const auto radio = dynamic_cast<const cModule *>(tx->getTransmitterRadio());
            ASM_CHECK(radio && radio == getParentModule()->getSubmodule("scripted"));
        }
        if (scenario == "entry" || scenario == "entryLearned") {
            const auto medium = check_and_cast<IRadioMedium *>(source);
            const auto radio = dynamic_cast<const cModule *>(medium->getRadio(tx->getTransmitterRadioId()));
            ASM_CHECK(radio);
            if (radio->getParentModule() == getParentModule()->getSubmodule("station", 0)->getSubmodule("radioPort")) {
                ASM_CHECK(tx->getStartTime() >= SimTime(60));
                ++entryBursts;
            }
        }
        const auto packet = tx->getPacket();
        if (packet == nullptr)
            return;
        if (scenario == "quietWindow" && packet->isName("Scripted ASM")) {
            const auto band = check_and_cast<const ScalarTransmissionAnalogModel *>(tx->getAnalogModel());
            const auto first = VdesSlotClock().slotAt(tx->getStartTime());
            const int pattern = par("accessPattern").intValue();
            const bool continuation = pattern >= 4 && pattern <= 7 && first == (straddlesWindow() ? 0 : 1521);
            const auto last = VdesSlotClock().slotAt(tx->getEndTime() - SimTime::fromRaw(1));
            if (pairedLoad())
                ASM_CHECK(last == first);
            ASM_CHECK(tx->getEndTime() - tx->getStartTime() == SimTime(continuation ? 760 : 248) / 9600);
            auto& occupied = emittedLoad[band->getCenterFrequency() == Hz(161950000) ? 0 : 1];
            for (auto slot = first; slot <= last; ++slot)
                ASM_CHECK(occupied.insert(slot).second);
        }
        if (peerSelection() && packet->isName("ASM Message 4") && !peerChannelChecked) {
            const int pattern = par("accessPattern").intValue();
            const auto frame = dynamicPtrCast<const AsmIndividualMessage>(decodeAsmDeliveryFrame(*packet));
            const auto band = check_and_cast<const ScalarTransmissionAnalogModel *>(tx->getAnalogModel());
            ASM_CHECK(tx->getStartTime() >= VdesSlotClock().atSlot(pattern == 12 ? 2287 : 2286));
            ASM_CHECK(frame && !frame->getRetransmit() && frame->getSourceId() == 244001001 &&
                frame->getApplicationId() == 0x3711 && frame->getPayloadBitsArraySize() == 8 &&
                frame->getDestinationId() == (pattern == 9 ? 244001004 : 244001003));
            ASM_CHECK(band->getCenterFrequency() == Hz(pattern == 8 ? 162000000 : 161950000));
            for (int bit = 0; bit < 8; ++bit)
                ASM_CHECK(frame->getPayloadBits(bit) == (bit % 2 == 0));
            peerChannelChecked = true;
        }
        if (packet->isName("External repeater")) {
            const auto frame = decodeAsmFrame(*packet);
            ASM_CHECK(frame && frame->getMessageId() == 0 && frame->getSourceId() == 244001003 &&
                frame->getRepeatIndicator() == 1 && frame->getSessionId() == 7);
            sent.push_back({tx->getStartTime(), tx->getEndTime(), Hz(161950000), frame});
            return;
        }
        if (!packet->isName("ASM broadcast"))
            return;
        const auto analog = check_and_cast<const ScalarTransmissionAnalogModel *>(tx->getAnalogModel());
        const auto frame = decodeAsmFrame(*packet);
        if (!frame)
            throw cRuntimeError("Could not decode ASM broadcast at %s", simTime().str().c_str());
        // Table 26 follows the link ID. Check Message 0, reserved retransmit
        // and the initial repeat count directly, leaving the session bit free.
        if (scenario == "encapsulation")
            ASM_CHECK((packet->peekDataAsBytes()->getByte(1) & 0xfe) == (automaticRelay() ? 2 : 0));
        sent.push_back({tx->getStartTime(), tx->getEndTime(), analog->getCenterFrequency(), frame});
    }

    virtual void finish() override
    {
        if (scenario == "entry" || scenario == "entryLearned")
            ASM_CHECK(entryBursts >= 1);
        if (peerSelection()) {
            ASM_CHECK(peerChannelChecked && sent.empty());
            EV << "ASM access observations passed\n";
            return;
        }
        if (passive()) {
            ASM_CHECK(relayReceptions.size() == 2 && sent.empty());
            EV << "Two AIS receptions without a fixture submission produced no ASM broadcast\n";
            EV << "ASM access observations passed\n";
            return;
        }
        if (sent.empty() || sent.front().start < SimTime(60))
            throw cRuntimeError("Missing ASM broadcast or transmission before network entry");
        const auto& from = endpoints[0];
        const auto& to = endpoints[1];
        if (automaticRelay()) {
            ASM_CHECK(relayReceptions.size() == 2 && sent.size() == 2 && to.deliveries.size() == 2 && repeatedVdm.size() == 2);
            for (int i = 0; i < 2; ++i) {
                const auto& burst = sent[i];
                const auto data = dynamicPtrCast<const ais::AisMessage>(to.deliveries[i]);
                const bool firstChannel = burst.frequency == Hz(161950000);
                ASM_CHECK(firstChannel || burst.frequency == Hz(162000000));
                const auto expected = i ?
                    (firstChannel ? "!AIVDM,1,1,,A,J3`daBjckNt0000,2*22\r\n" : "!AIVDM,1,1,,B,J3`daBjckNt0000,2*21\r\n") :
                    (firstChannel ? "!AIVDM,1,1,,A,83`daBi5braE,0*62\r\n" : "!AIVDM,1,1,,B,83`daBi5braE,0*61\r\n");
                ASM_CHECK(repeatedVdm[i].first == to.deliveryTimes.at(i) && repeatedVdm[i].second == expected);
                ASM_CHECK(burst.start >= relayReceptions[i] && burst.start <= relayReceptions[i] + SimTime(2) / 75);
                ASM_CHECK(burst.frame->getMessageId() == 0 && burst.frame->getSourceId() == 244001001 &&
                    burst.frame->getRepeatIndicator() == 1 && data && data->getMmsi() == originalMmsi() &&
                    data->getMessageId() == (i ? 26 : 8));
            }
            const auto& binary = sent[1].frame;
            ASM_CHECK(binary->getPayloadBitsArraySize() == 88);
            for (int i = 0; i < 48; ++i)
                ASM_CHECK(binary->getPayloadBits(40 + i) == bool((0xabcdef000000ULL >> (47 - i)) & 1));
            EV << "ASM access observations passed\n";
            return;
        }
        if (externalRelay()) {
            ASM_CHECK(sent.size() == 1 && externalArrivals[0] && externalArrivals[1]);
            for (int i : {0, 1})
                ASM_CHECK(endpoints[i].deliveryTimes.size() == 1 && presentationTimes[i] == endpoints[i].deliveryTimes.front());
            for (const auto& endpoint : endpoints) {
                ASM_CHECK(endpoint.deliveries.size() == 1);
                const auto inner = dynamicPtrCast<const ais::AisMessage>(endpoint.deliveries.front());
                ASM_CHECK(inner && inner->getMmsi() == 244001099 && inner->getRepeatIndicator() == 0);
                ASM_CHECK(std::abs((endpoint.deliveryTimes.front() - sent.front().end).dbl() - 100 / 299792458.) <= 1e-9);
                if (par("accessPattern").intValue() == 4) {
                    const auto data = dynamicPtrCast<const ais::AisBinaryBroadcast>(inner);
                    ASM_CHECK(data && data->getDac() == (0x45ab >> 6) && data->getFi() == (0x45ab & 63) &&
                        data->getApplicationDataArraySize() == 2 && data->getApplicationData(0) == 0xaa && data->getApplicationData(1) == 0x55);
                }
                else if (innerType() == 8) {
                    const auto data = dynamicPtrCast<const ais::AisBinaryBroadcast>(inner);
                    ASM_CHECK(data && data->getDac() == (0xabcd >> 6) && data->getFi() == (0xabcd & 63) &&
                        data->getApplicationDataArraySize() == 4 && data->getApplicationData(0) == 0xef);
                    for (int i = 1; i < 4; ++i)
                        ASM_CHECK(data->getApplicationData(i) == 0);
                }
                else if (innerType() == 14) {
                    const auto text = dynamicPtrCast<const ais::AisSafetyBroadcast>(inner);
                    ASM_CHECK(text && std::string(text->getText()) == "TESTTEST");
                }
                else
                    ASM_CHECK(inner->getMessageId() == innerType());
            }
            EV << "Both sockets received the encapsulated AIS message\n";
        }
        else if (scenario == "delivery") {
            if (sent.size() != 2 || sent[0].frame->getMessageId() != 0 ||
                sent[0].frame->getPayloadBitsArraySize() != 72 || sent[1].frame->getApplicationId() != 0x1234)
                throw cRuntimeError("Expected a 72-bit encapsulation followed by ASM application 0x1234");
            if (to.deliveries.size() != 2 || from.outcomes.size() != 4)
                throw cRuntimeError("Expected two deliveries and two successful submissions out of four");
            const auto received = dynamicPtrCast<const AsmBroadcastMessage>(to.deliveries.back());
            for (const auto& frame : {sent[1].frame, received}) {
                ASM_CHECK(frame && frame->getSourceId() == 244001001 && frame->getMessageId() == 2 &&
                    frame->getApplicationId() == 0x1234 && frame->getPayloadBitsArraySize() == 8);
                for (int bit = 0; bit < 8; ++bit)
                    ASM_CHECK(frame->getPayloadBits(bit) == bool(0x87 & (0x80 >> bit)));
            }
            ASM_CHECK(to.deliveryTimes.back() >= sent[1].end);
            for (uint64_t id = 1; id <= 4; ++id)
                ASM_CHECK(std::count_if(from.outcomes.begin(), from.outcomes.end(), [id](const auto& item) {
                    return item.first == id && (item.second == ASM_SUCCESS) == (id <= 2);
                }) == 1);
            const auto inner = dynamicPtrCast<const ais::AisBinaryBroadcast>(to.deliveries.front());
            if (!inner || inner->getDac() != (0x45ab >> 6) || inner->getFi() != (0x45ab & 63) ||
                inner->getApplicationDataArraySize() != 2 || inner->getApplicationData(0) != 0xaa || inner->getApplicationData(1) != 0x55)
                throw cRuntimeError("Encapsulated AIS Message 8 identity or data changed");
        }
        else if (scenario == "encapsulation") {
            ASM_CHECK(sent.size() == 2 && to.deliveries.size() == 2 && from.outcomes.size() == 2);
            const auto distance = getParentModule()->getSubmodule("station", 1)->getSubmodule("mobility")->par("initialX").doubleValueInUnit("m");
            const std::array<uint16_t, 2> identifiers{0x45ab, 0x72cd};
            const std::array<std::array<uint8_t, 2>, 2> data{{{0xaa, 0x55}, {0x3c, 0x96}}};
            ASM_CHECK(relayReceptions.size() == (relay() ? 2u : 0u));
            const std::array<simtime_t, 2> submitted{relay() ? relayReceptions[0] : encapsulationTime(0),
                relay() ? relayReceptions[1] : encapsulationTime(1)};
            for (size_t i = 0; i < sent.size(); ++i) {
                // AIS Message 8: message ID, repeat, MMSI, spare, DAC/FI and application bytes.
                std::vector<bool> bits;
                const auto append = [&bits](uint32_t value, unsigned width) {
                    for (int bit = width - 1; bit >= 0; --bit)
                        bits.push_back((value >> bit) & 1);
                };
                append(8, 6);
                append(0, 2);
                append(244001001, 30);
                append(0, 2);
                append(identifiers[i], 16);
                append(data[i][0], 8);
                append(data[i][1], 8);
                const auto& burst = sent[i];
                ASM_CHECK(burst.frame->getMessageId() == 0 && burst.frame->getSourceId() == 244001001 &&
                    burst.frame->getPayloadBitsArraySize() == bits.size() && burst.start >= submitted[i] &&
                    burst.start <= submitted[i] + SimTime(60) / 2250 && from.outcomes[i].second == ASM_SUCCESS);
                if (par("accessPattern").intValue()) {
                    const auto boundary = i ? 2625 : 2288;
                    ASM_CHECK(burst.start == VdesSlotClock().atSlot(boundary + (par("accessPattern").intValue() >= 2)));
                }
                for (size_t bit = 0; bit < bits.size(); ++bit)
                    ASM_CHECK(burst.frame->getPayloadBits(bit) == bits[bit]);
                const auto inner = dynamicPtrCast<const ais::AisBinaryBroadcast>(to.deliveries[i]);
                ASM_CHECK(from.outcomes[i].first == i + 1 && inner && inner->getRepeatIndicator() == 0 &&
                    inner->getMmsi() == 244001001 && inner->getDac() == (identifiers[i] >> 6) &&
                    inner->getFi() == (identifiers[i] & 63) && inner->getApplicationDataArraySize() == 2 &&
                    inner->getApplicationData(0) == data[i][0] && inner->getApplicationData(1) == data[i][1]);
                const auto expectedArrival = burst.end + SimTime(distance / 299792458.0);
                ASM_CHECK(std::abs((to.deliveryTimes[i] - expectedArrival).dbl()) <= 1e-9);
            }
        }
        else if (scenario == "ratdma") {
            const std::array<int, 23> expected{2487, 2721, 2488, 2721,
                2486, 2486, 2487, 2487, 2487, 2488,
                2487, 2487, 2488, 2488, 2488, 2489, 2251, 2250,
                2255, 2250, 2254, 2252, 2251};
            const int pattern = par("accessPattern").intValue();
            ASM_CHECK(sent.size() == 1);
            if (pattern >= 16)
                ASM_CHECK(sent.front().frequency == Hz(161950000) && from.outcomes.size() == 1 &&
                    from.outcomes.front().second == ASM_SUCCESS && to.deliveries.size() == 1);
            if (sent.front().start != VdesSlotClock().atSlot(expected.at(pattern)))
                throw cRuntimeError("Pattern %d used slot %lld, expected %d", pattern,
                    (long long)VdesSlotClock().slotAt(sent.front().start), expected.at(pattern));
        }
        else if (scenario == "liveRatdma") {
            const int blocked = liveBlockedSlots();
            ASM_CHECK(sent.size() == 1 && reservedSlots == blocked && from.outcomes.size() == 1 &&
                from.outcomes.front().second == ASM_SUCCESS);
            const auto used = VdesSlotClock().slotAt(sent.front().start);
            const int pattern = par("accessPattern").intValue();
            if (pattern >= 23) {
                ASM_CHECK(lateReservationChecked && offChannelArrivals == 1 && used == 2723 + (pattern == 24) &&
                    sent.front().frequency == Hz(161950000));
            }
            else if (pattern >= 17) {
                constexpr int expected[]{2723, 2723, 2724, 2724, 2724, 2725};
                if (used != expected[pattern - 17])
                    throw cRuntimeError("Twelve-candidate threshold pattern %d used slot %lld, expected %d", pattern,
                        (long long)used, expected[pattern - 17]);
            }
            else if (pattern >= 15) {
                const auto mac = check_and_cast<FixtureAsmMac *>(getParentModule()->getSubmodule("station", 0)->getSubmodule("mac"));
                ASM_CHECK(mac->observedSpare(pattern == 15));
                if (!lateReservationChecked || (pattern == 15 ? used != 2734 : used < 2735 || used >= 2970))
                    throw cRuntimeError("Late replacement pattern %d used slot %lld", pattern, (long long)used);
            }
            else if (pattern == 14)
                ASM_CHECK(lateReservationChecked && used == 2727);
            else if (pattern == 1)
                ASM_CHECK(used >= 2735 && used < 2970);
            else if (pattern < 8) {
                const std::array<int, 8> expected{2727, 0, 2727, 2727, 2728, 2728, 2728, 2729};
                if (used != expected.at(pattern))
                    throw cRuntimeError("Pattern %d used slot %lld, expected %d", pattern, (long long)used, expected.at(pattern));
            }
            else {
                // The late reservation invalidates the first candidate; the seven
                // remaining slots cannot sustain the candidate set of eight.
                ASM_CHECK(lateReservationChecked && used >= 2735 && used < 2970);
            }
        }
        else if (scenario == "channel") {
            ASM_CHECK(sent.size() == 3 && sent[0].frequency == Hz(161950000) && sent[1].frequency == Hz(162000000));
            ASM_CHECK(sent[2].frequency == Hz(162000000) && sent[2].start - sent[1].end >= SimTime(235 * 60) / 2250);
        }
        else if (scenario == "quietWindow") {
            const int pattern = par("accessPattern").intValue();
            ASM_CHECK(sent.size() == (pairedLoad() ? 3 : 2) && loadSent == loadSlots);
            ASM_CHECK(sent[0].frequency == Hz(161950000) && sent[1].frequency == Hz(162000000));
            const auto occupied = [&](int channel, int64_t first) {
                const auto& slots = detectedLoad[channel];
                return std::distance(slots.lower_bound(first), slots.lower_bound(first + 2250));
            };
            const auto checkWait = [&](int channel, int64_t load) {
                const auto deadline = sent[channel].end + SimTime(load >= 225 ? 2 : 1);
                const auto start = sent[channel + 1].start;
                if (start < deadline || start >= deadline + SimTime(60) / 2250)
                    throw cRuntimeError("After ASM%d with %lld occupied slots, expected first slot after %s, got %s",
                            channel + 1, (long long)load, deadline.str().c_str(), start.str().c_str());
            };
            if (pairedLoad()) {
                // Both windows contain the same train of detected slots.
                // Only the channel of the preceding transmission sets the wait.
                ASM_CHECK(sent[2].frequency == Hz(161950000));
                for (int channel = 0; channel < 2; ++channel) {
                    const auto first = VdesSlotClock().slotAt(sent[channel].end) - 2249;
                    ASM_CHECK(occupied(0, first) == (pattern < 10 ? loadSlots : 0));
                    ASM_CHECK(occupied(1, first) == (pattern < 10 ? 0 : loadSlots));
                    checkWait(channel, occupied(channel, first));
                }
            }
            else {
                ASM_CHECK(earlyLoad);
                const auto boundary = VdesSlotClock().slotAt(sent.front().end) - 2249;
                const std::array count{occupied(0, boundary), occupied(1, boundary)};
                const int earlySlots = straddlesWindow() ? 3 : pattern == 2 ? 0 : 1;
                // The weak ASM1 burst at 39 s and the ASM2 marker at 39.1 s
                // each span two slots. Only the marker should be detected.
                ASM_CHECK(emittedLoad[0].size() == size_t(loadSlots + 2 + earlySlots));
                ASM_CHECK(!detectedLoad[0].count(1462) && !detectedLoad[0].count(1463));
                ASM_CHECK(detectedLoad[1].count(1466) && detectedLoad[1].count(1467));
                if (straddlesWindow()) {
                    ASM_CHECK(boundary == 1 && detectedLoad[0].count(0) && detectedLoad[0].count(1) && detectedLoad[0].count(2));
                    ASM_CHECK(count[0] == (pattern == 6 ? 224 : 225) && count[1] == 2);
                }
                else {
                    const bool included = pattern == 1 || pattern == 4;
                    ASM_CHECK(detectedLoad[0].count(2) == included);
                    ASM_CHECK(count[0] == (included ? 225 : 224) && count[1] == (pattern == 2 ? 3 : 2));
                }
                checkWait(0, count[0]);
            }
        }
        else if (scenario == "quiet") {
            if (loadSlots == 0) {
                if (sent.size() != 51 || from.outcomes.size() != 51)
                    throw cRuntimeError("Expected 51 ASM broadcasts and outcomes");
                for (const auto& event : sent)
                    if (event.frequency != Hz(161950000))
                        throw cRuntimeError("Expected all broadcasts on ASM 1");
                const auto deadline = sent[0].start + SimTime(60);
                if (sent[49].start >= deadline || sent[50].start < deadline)
                    throw cRuntimeError("The first minute must contain exactly 50 single-slot broadcasts");
            }
            else {
                // In 2250 slots, loads of 225 and 675 are exactly 10% and 30%.
                const std::map<int, int> expected{{224, 1}, {225, 2}, {675, 2}, {676, 3}};
                if (sent.size() != 2 || loadSent != loadSlots)
                    throw cRuntimeError("Expected two broadcasts and %d load slots, got %zu and %d", loadSlots, sent.size(), loadSent);
                const auto deadline = sent[0].end + SimTime(expected.at(loadSlots));
                if (sent[1].start < deadline || sent[1].start >= deadline + SimTime(60) / 2250)
                    throw cRuntimeError("At load %d the second start %s missed the first slot after %s",
                            loadSlots, sent[1].start.str().c_str(), deadline.str().c_str());
            }
        }
        else if (scenario == "entryLearned") {
            const int pattern = par("accessPattern").intValue();
            const auto firstFree = pattern >= 3 ? 2250 : pattern == 2 ? 2252 : 2251;
            ASM_CHECK(sent.size() == 1 && sent.front().start == VdesSlotClock().atSlot(firstFree) &&
                sent.front().frame->getApplicationId() == 0x3711 && from.outcomes.size() == 1 &&
                from.outcomes.front().second == ASM_SUCCESS);
            if (pattern >= 3) {
                ASM_CHECK(startupSources.size() == 2 && startupTails.size() == 2);
                ASM_CHECK(from.deliveries.size() == (pattern == 5 ? 1 : pattern == 6 ? 3 : pattern == 7 ? 4 : 2));
                if (pattern >= 6) {
                    const std::vector<uint32_t> expected{244002000, 244002002, 244002000, 244002002};
                    ASM_CHECK(laterSources == expected);
                    // The completed source/session pair is reusable in a new UTC frame.
                    for (size_t i = 2; i < from.deliveries.size(); ++i) {
                        const bool repeated = pattern == 7 && i == 2;
                        const int completedAt = pattern == 6 ? 2235 : repeated ? 2282 : 2285;
                        const auto data = dynamicPtrCast<const AsmScheduledBroadcastData>(from.deliveries[i]);
                        ASM_CHECK(VdesSlotClock().slotAt(from.deliveryTimes[i]) == completedAt &&
                            data && data->getSourceId() == (repeated ? 244002000 : 244002002) &&
                            data->getSessionId() == 1 && data->getApplicationId() == 0x3711 &&
                            data->getPayloadBitsArraySize() == 1520);
                        for (int bit = 0; bit < 1520; ++bit)
                            ASM_CHECK(data->getPayloadBits(bit) == (bit >= 240 && bit % 2 == 0));
                    }
                }
                for (int i = 0; i < 2; ++i) {
                    const int sender = pattern == 4 ? 1 - i : i;
                    if (pattern == 5 && i == 0) {
                        ASM_CHECK(startupTails[i] == 244002002);
                        continue;
                    }
                    ASM_CHECK(startupTails[i] == 244002000u + sender);
                    const int delivery = pattern == 5 ? 0 : i;
                    ASM_CHECK(VdesSlotClock().slotAt(from.deliveryTimes[delivery]) == (pattern >= 6 ? 2162 : 2202) + 3 * i);
                    const auto data = dynamicPtrCast<const AsmScheduledBroadcastData>(from.deliveries[delivery]);
                    ASM_CHECK(data && data->getSourceId() == 244002000u + sender &&
                        data->getSessionId() == 1 && data->getApplicationId() == 0x3711);
                    ASM_CHECK(data->getPayloadBitsArraySize() == 1520);
                    for (int bit = 0; bit < 240; ++bit)
                        ASM_CHECK(data->getPayloadBits(bit) == bool(sender));
                    for (int bit = 0; bit < 1280; ++bit)
                        ASM_CHECK(data->getPayloadBits(240 + bit) == bool((sender ? 0x55 : 0xaa) & (0x80 >> (bit % 8))));
                }
            }
        }
        else if (scenario == "entry") {
            ASM_CHECK(sent.size() == 1 && sent[0].frame->getApplicationId() == 11);
            ASM_CHECK(to.deliveries.size() == 2 && from.outcomes.size() == 2);
            ASM_CHECK(from.outcomes.front().first == 2 && from.outcomes.front().second == ASM_EXPIRED);
            ASM_CHECK(from.outcomes.back().first == 1 && from.outcomes.back().second == ASM_SUCCESS);
            const auto received = dynamicPtrCast<const AsmBroadcastMessage>(to.deliveries.back());
            ASM_CHECK(received && received->getSourceId() == 244001001 && received->getApplicationId() == 11 &&
                to.deliveryTimes.back() >= sent.front().end);
        }
        else if (scenario == "queue") {
            ASM_CHECK(sent.size() == 3 && from.outcomes.size() == 7 && sent[0].start >= SimTime(63));
            ASM_CHECK(sent[0].frame->getApplicationId() == 9 && sent[1].frame->getApplicationId() == 7 && sent[2].frame->getApplicationId() == 8);
            ASM_CHECK(from.outcomes.front().second == ASM_EXPIRED);
            for (size_t i = 1; i < 4; i++)
                ASM_CHECK(from.outcomes[i].second == ASM_INTERRUPTED);
            ASM_CHECK(from.outcomes[4].first == queuedIds[2] && from.outcomes[5].first == queuedIds[0] &&
                      from.outcomes[6].first == queuedIds[1]);
            for (size_t i = 4; i < from.outcomes.size(); i++)
                ASM_CHECK(from.outcomes[i].second == ASM_SUCCESS);
        }
        EV << "ASM access observations passed\n";
    }

  public:
    virtual ~AsmAccessProbe() { cancelAndDelete(action); }
};

Define_Module(AsmAccessProbe);

} // namespace inet::vdes::test

#endif

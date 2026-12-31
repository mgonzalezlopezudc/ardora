// SPDX-License-Identifier: LGPL-3.0-or-later

#ifndef __INET_VDETERSHORTTESTSUPPORT_H
#define __INET_VDETERSHORTTESTSUPPORT_H

#include <set>
#include <tuple>

#include "inet/applications/base/ApplicationBase.h"
#include "inet/common/ModuleAccess.h"
#include "inet/common/ProtocolTag_m.h"
#include "inet/common/SimpleModule.h"
#include "ardora/linklayer/ais/AisFrameCodec.h"
#include "ardora/linklayer/ais/AisMac.h"
#include "ardora/linklayer/vdes/VdesTransmissionCoordinator.h"
#include "ardora/linklayer/vdes/asm/AsmFrameCodec.h"
#include "ardora/linklayer/vdes/ter/VdeSocket.h"
#include "ardora/linklayer/vdes/ter/VdeTerDataFragment_m.h"
#include "ardora/linklayer/vdes/ter/VdeTerFrameCodec.h"
#include "ardora/linklayer/vdes/ter/VdeTerMac.h"
#include "inet/physicallayer/wireless/common/contract/packetlevel/IRadioMedium.h"
#include "inet/physicallayer/wireless/common/contract/packetlevel/SignalTag_m.h"

namespace inet::vdes::test {

using namespace units::values;
using namespace physicallayer;
using namespace ter;

inline void require(bool condition, const char *description)
{
    if (!condition)
        throw cRuntimeError("%s", description);
}

class VdeTerSocketProbe : public ApplicationBase, public VdeSocket::Callback
{
  private:
    VdeSocket socket;

  protected:
    virtual void initialize(int stage) override
    {
        ApplicationBase::initialize(stage);
        if (stage == INITSTAGE_LOCAL) {
            socket.setOutputGate(gate("socketOut"));
            socket.setCallback(this);
        }
    }

    virtual void handleMessageWhenUp(cMessage *message) override { socket.processMessage(message); }
    virtual void handleStartOperation(LifecycleOperation *) override { socket.bind(); }
    virtual void handleStopOperation(LifecycleOperation *) override { socket.destroy(); }
    virtual void handleCrashOperation(LifecycleOperation *) override { socket.destroy(); }
    virtual void socketBound(VdeServiceResult result) override
    {
        if (result != VDE_SUCCESS)
            throw cRuntimeError("Could not bind fixture VDE socket");
    }
    virtual void socketClosed() override {}
    virtual void sendCompleted(uint64_t id, VdeServiceResult result) override
    {
        if (!outcomes.emplace(id, std::make_pair(result, simTime())).second)
            throw cRuntimeError("Duplicate terminal VDE request outcome");
    }
    virtual void shortDataReceived(const VdeTerShortData& data) override
    {
        received.push_back(staticPtrCast<const VdeTerShortData>(data.dupShared()));
    }
    virtual void segmentReceived(const VdeTerSegmentData& data) override
    {
        segments.push_back(staticPtrCast<const VdeTerSegmentData>(data.dupShared()));
    }

  public:
    std::map<uint64_t, std::pair<VdeServiceResult, simtime_t>> outcomes;
    std::vector<Ptr<const VdeTerShortData>> received;
    std::vector<Ptr<const VdeTerSegmentData>> segments;

    void verifyShortData(std::multiset<std::tuple<uint32_t, uint32_t, size_t>> expected) const
    {
        // The socket may deliver concurrent requests in a different order.
        for (const auto& data : received) {
            const auto match = expected.find({data->getSourceId(), data->getDestinationId(), data->getPayloadArraySize()});
            if (match == expected.end())
                throw cRuntimeError("Unexpected short data from %u to %u (%zu bytes) at %s",
                    data->getSourceId(), data->getDestinationId(), data->getPayloadArraySize(), getFullPath().c_str());
            expected.erase(match);
            for (size_t i = 0; i < data->getPayloadArraySize(); ++i)
                require(data->getPayload(i) == 0x7d, "Short data payload changed");
        }
        if (!expected.empty()) {
            const auto& [source, destination, length] = *expected.begin();
            throw cRuntimeError("Missing short data from %u to %u (%zu bytes) at %s", source, destination, length, getFullPath().c_str());
        }
    }

    uint64_t submit(uint32_t destination, size_t length, bool acknowledged, simtime_t expiry = SIMTIME_ZERO)
    {
        Enter_Method_Silent();
        return socket.sendShortData(destination, std::vector<uint8_t>(length, 0x7d),
            acknowledged ? VDE_SHORT_ACKNOWLEDGED : VDE_SHORT_UNACKNOWLEDGED, expiry);
    }

    uint64_t submitShortPayload(uint32_t destination, const std::vector<uint8_t>& payload)
    {
        Enter_Method_Silent();
        return socket.sendShortData(destination, payload, VDE_SHORT_UNACKNOWLEDGED);
    }

    uint64_t requestUplink(uint32_t destination, simtime_t expiry = SIMTIME_ZERO)
    {
        Enter_Method_Silent();
        return socket.requestUplink(destination, expiry);
    }

    uint64_t submitSegment(uint32_t destination, const std::vector<uint8_t>& payload, simtime_t expiry = SIMTIME_ZERO)
    {
        Enter_Method_Silent();
        return socket.sendSegment(destination, payload, expiry);
    }

    uint64_t submitExpeditedDownlink(uint32_t destination, const std::vector<uint8_t>& payload)
    {
        Enter_Method_Silent();
        return socket.sendExpeditedDownlink(destination, payload);
    }
};

Define_Module(VdeTerSocketProbe);

class VdeTerShortProbe : public cSimpleModule, public cListener
{
  private:
    struct Burst
    {
        std::string node;
        std::string name;
        int64_t slot;
        simtime_t start;
        simtime_t end;
        Ptr<const VdeTerMessage> frame;
    };

    static constexpr uint32_t controller = 244000001;
    static constexpr uint32_t shipMmsi = 244001001;
    VdeTerSocketProbe *ship = nullptr;
    VdeTerSocketProbe *shore = nullptr;
    IRadioMedium *medium = nullptr;
    std::vector<Burst> bursts;
    cMessage *action = nullptr;
    int step = 0;
    std::string scenario;
    int variant = 0;
    int64_t lastShortAckSlot = -1;
    std::vector<std::pair<uint32_t, simtime_t>> receivedAcks;

    bool sawManufacturerReport = false;
    std::set<int64_t> lateBlockSlots;
    std::set<int64_t> liveFreeCandidates;
    static constexpr int tierSlot = 384;
    VdesSlotClock clock;

    // Seed 0, final ASC slot 714, link 17 airtime and 100 m of propagation.
    // Check this reference against the ship's actual radio output in each run.
    static simtime_t matchingAckTime()
    {
        return SimTime(714 * 2 / 75.) + SimTime(1984 / 76800.) + SimTime(100 / 299792458.);
    }

    void transmitControl(const Ptr<const VdeTerMessage>& message, const char *name)
    {
        auto packet = new Packet(name, encodeVdeTerFrame(17, message));
        packet->addTag<PacketProtocolTag>()->setProtocol(&vdeTerProtocol);
        const auto band = packet->addTag<SignalBandReq>();
        band->setCenterFrequency(getVdeTerDataFrequency(VdeTerLeg::LOWER));
        band->setBandwidth(Hz(100000));
        packet->addTag<SignalPowerReq>()->setPower(W(12.5));
        send(packet, "scriptedOut");
    }

    void submitControl(uint32_t source, int interval, int quota)
    {
        auto value = makeShared<VdeTerMacControl>();
        value->setSourceId(source);
        value->setRacInterval(interval);
        value->setShortDataLimit(quota);
        transmitControl(value, "Scripted VDE-TER MAC control");
    }

    void submitAis()
    {
        auto mac = check_and_cast<ais::AisMac *>(getParentModule()->getSubmodule("ship")->getSubmodule("aisMac"));
        auto message = makeShared<ais::AisClassAPositionReport>();
        message->setMmsi(shipMmsi);
        message->setLatitude(31200000);
        message->setLongitude(2700000);
        sendDirect(new Packet("Competing ship AIS", message), mac->gate("scriptedIn"));
    }

    void announceReusableAis(int channel, int transmittedSlot)
    {
        auto peer = getParentModule()->getSubmodule("scriptedAis", channel)->getSubmodule("aisMac");
        auto message = makeShared<ais::AisClassAPositionReport>();
        message->setMessageId(3);
        message->setMmsi(244001099);
        message->setLongitude(2700000);
        message->setLatitude(31200000);
        message->setCommunicationState((tierSlot - transmittedSlot) << 4);
        auto packet = new Packet("Scripted AIS reservation", message);
        packet->setKind(channel);
        sendDirect(packet, peer->gate("scriptedIn"));
    }

    void announceAsmOccupancy(int channel)
    {
        auto message = makeShared<asm_::AsmBroadcastMessage>();
        message->setSourceId(244001099 + channel);
        auto packet = new Packet("Scripted RAC tier ASM occupancy", asm_::encodeAsmFrame(message));
        packet->addTag<PacketProtocolTag>()->setProtocol(&asm_::asmProtocol);
        const auto band = packet->addTag<SignalBandReq>();
        band->setCenterFrequency(Hz(161950000 + channel * 50000));
        band->setBandwidth(Hz(16000));
        packet->addTag<SignalPowerReq>()->setPower(W(12.5));
        send(packet, "asmOut", channel);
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
        variant = par("variant");
        auto network = getParentModule();
        ship = check_and_cast<VdeTerSocketProbe *>(network->getSubmodule("ship")->getSubmodule("terApp"));
        shore = check_and_cast<VdeTerSocketProbe *>(network->getSubmodule("shore")->getSubmodule("terApp"));
        auto radioMedium = network->getSubmodule("radioMedium");
        medium = check_and_cast<IRadioMedium *>(radioMedium);
        radioMedium->subscribe(IRadioMedium::signalAddedSignal, this);
        if (scenario == "shortAckWindow")
            network->getSubmodule("ship")->getSubmodule("terRadio")->subscribe("packetSentToUpper", this);
        action = new cMessage("VDE-TER short fixture action");
        if (scenario == "selection")
            scheduleAt(clock.atSlot(222 + variant), action);
        else if (scenario == "override")
            scheduleAt(clock.atSlot(234), action);
        else if (scenario == "priority")
            scheduleAt(clock.atSlot(210), action);
        else if (scenario == "tiers")
            scheduleAt(clock.atSlot(300), action);
        else
            scheduleAt(SimTime(5), action);
    }

    virtual void handleMessage(cMessage *) override
    {
        const auto current = step++;
        if (scenario == "short") {
            ship->submit(controller, 217, true);
            ship->submit(controller, 5, true);
            ship->submit(controller, 218, false);
            ship->submit(controller, 218, true);
            ship->submit(controller, 219, false);
        }
        else if (scenario == "shortAckWindow") {
            using Service = IVdesOwnTransmissionState::Service;
            const auto coordinator = check_and_cast<VdesTransmissionCoordinator *>(
                getParentModule()->getSubmodule("ship")->getSubmodule("coordinator"));
            const auto tick = SimTime::fromRaw(1);
            if (current == 0) {
                const auto bulletin = clock.atSlot(VdeTerSlot::toAbsoluteSlot(3, 0, 0));
                require(coordinator->canAccess(Service::ASM, bulletin - tick, bulletin) &&
                    !coordinator->canAccess(Service::ASM, bulletin, bulletin + tick) &&
                    coordinator->canAccess(Service::AIS, bulletin, bulletin + tick),
                    "Incorrect equipment priority at the start of a terrestrial bulletin slot");
                if (variant == 2 || variant == 3)
                    return;
                auto mac = getParentModule()->getSubmodule("shore")->getSubmodule("terMac");
                auto receiver = check_and_cast<IRadio *>(mac->gate("radioIn", 0)->getPathStartGate()->getOwnerModule());
                receiver->setRadioMode(IRadio::RADIO_MODE_OFF);
                const auto expiry = variant >= 4 ? matchingAckTime() + SimTime::fromRaw(variant - 5) : SIMTIME_ZERO;
                ship->submit(controller, 6, true, expiry);
                return;
            }
            require(ship->outcomes.empty(), "Wrong-peer ACK completed the short-data request");
            require(!coordinator->canAccess(Service::ASM, simTime(), simTime() + tick) &&
                coordinator->canAccess(Service::AIS, simTime(), simTime() + tick),
                "Incorrect equipment priority during the pending short-data reply");
            auto ack = makeShared<VdeTerAcknowledgment>();
            ack->setSourceId(current == 1 ? controller + 5 : controller);
            ack->setDestinationId(shipMmsi);
            transmitControl(ack, "Scripted short-data ACK");
            if (current == 1)
                scheduleAt(clock.atSlot(variant == 1 ? 438 : lastShortAckSlot), action);
        }
        else if (scenario == "selection")
            ship->submit(controller, 6, false);
        else if (scenario == "tiers") {
            const bool fallback = variant > 5;
            const int expectedTier = fallback ? variant - 4 : variant;
            if (current == 0) {
                if (expectedTier >= 4)
                    announceReusableAis(0, 300);
                if (expectedTier == 5)
                    announceReusableAis(1, 300);
                scheduleAt(clock.atSlot(tierSlot) - SimTime(1, SIMTIME_MS), action);
            }
            else if (current == 1) {
                if (expectedTier == 2 || expectedTier == 3)
                    announceAsmOccupancy(0);
                if (expectedTier == 3)
                    announceAsmOccupancy(1);
                scheduleAt(clock.atSlot(tierSlot), action);
            }
            else {
                auto coordinator = check_and_cast<VdesTransmissionCoordinator *>(
                    getParentModule()->getSubmodule("ship")->getSubmodule("coordinator"));
                const auto tier = coordinator->getTerCandidateTier(clock.atSlot(tierSlot), clock.atSlot(tierSlot + 1));
                if (tier != expectedTier)
                    throw cRuntimeError("RAC tier was %d instead of %d after the scripted RF", tier, expectedTier);
                // From the decoded configured interval, independently enumerate
                // all lane-zero hexslots 3..8 of each available frame.
                for (int64_t slot = tierSlot; slot < tierSlot + (fallback ? 102 : 360); ++slot) {
                    const auto hexslot = slot % 90 / 6;
                    if (slot % 6 || hexslot < 3 || hexslot > 8)
                        continue;
                    // Only the first slot has a scripted competing reservation.
                    const bool free = slot != tierSlot || expectedTier == 1;
                    require((coordinator->getTerCandidateTier(clock.atSlot(slot), clock.atSlot(slot + 1)) == 1) == free,
                        "RAC map disagrees with scripted occupancy");
                    if (free)
                        liveFreeCandidates.insert(slot);
                }
                require((fallback ? liveFreeCandidates.size() == 7 : liveFreeCandidates.size() >= 8) &&
                    liveFreeCandidates.count(tierSlot) == (expectedTier == 1),
                    "The independently enumerated interval had the wrong rule-1 candidates");
                ship->submit(controller, 6, false);
            }
        }
        else if (scenario == "lateRetry") {
            const auto nextRac = [](int64_t slot) {
                while (slot % 6 != 0 || slot % 90 < 18 || slot % 90 > 48)
                    ++slot;
                return slot;
            };
            if (current == 0) {
                ship->submit(controller, 6, false);
                scheduleAt(clock.atSlot(nextRac(clock.slotAt(simTime()) + 1)), action);
            }
            else {
                const auto slot = clock.slotAt(simTime());
                lateBlockSlots.insert(slot);
                submitAis();
                const auto next = nextRac(slot + 1);
                if (next < (variant == 0 ? 1687 : variant == 1 ? 340 : 1278))
                    scheduleAt(clock.atSlot(next), action);
            }
        }
        else if (scenario == "retry") {
            if (current == 0) {
                ship->submit(controller, 6, false);
                if (variant == 1)
                    scheduleAt(clock.atSlot(234), action);
            }
            else
                submitControl(controller, 40, 8);
        }
        else if (scenario == "override") {
            if (current == 0) {
                submitControl(controller, 0, 1);
                scheduleAt(clock.atSlot(240), action);
            }
            else if (current == 1) {
                submitControl(controller + 5, 6, 0);
                scheduleAt(clock.atSlot(244), action);
            }
            else {
                for (int i = 0; i < (current == 2 ? 5 : 40); i++)
                    ship->submit(controller, 6, false);
                if (current == 2 && variant == 1)
                    scheduleAt(SimTime(490), action);
            }
        }
        else if (current == 0) {
            submitAis();
            ship->submit(controller, 6, false);
        }
    }

    virtual void receiveSignal(cComponent *, simsignal_t signal, cObject *value, cObject *) override
    {
        if (signal != IRadioMedium::signalAddedSignal) {
            const auto packet = check_and_cast<const Packet *>(value);
            if (const auto ack = dynamicPtrCast<const VdeTerAcknowledgment>(decodeVdeTerFrame(*packet))) {
                require(!packet->hasBitError() && ack->getDestinationId() == shipMmsi, "Invalid ACK at ship radio");
                receivedAcks.emplace_back(ack->getSourceId(), simTime());
            }
            return;
        }
        const auto tx = check_and_cast<const ITransmission *>(value);
        const auto module = dynamic_cast<const cModule *>(medium->getRadio(tx->getTransmitterRadioId()));
        const auto node = findContainingNode(module);
        const auto packet = tx->getPacket();
        if (scenario == "override" && variant == 1 && node && std::string(node->getName()) == "ship" &&
            std::string(packet->getName()) == "AIS VHF burst") {
            if (const auto report = dynamicPtrCast<const ais::AisStaticDataReportB>(ais::decodeAisFrame(*packet)))
                sawManufacturerReport |= report->getManufacturerId() == 0x123456789ab && std::string(report->getCallSign()).empty();
        }
        const auto slot = clock.slotAt(tx->getStartTime());
        const auto frame = decodeVdeTerFrame(*packet);
        bursts.push_back({node == nullptr ? "" : node->getName(), packet->getName(), slot,
            tx->getStartTime(), tx->getEndTime(), frame});
        if (scenario == "shortAckWindow" && lastShortAckSlot == -1 && frame && frame->getMessageType() == 92) {
            Enter_Method_Silent();
            const auto isAsc = [](int64_t candidate) {
                return getVdeTerOpportunity(VdeTerMap::CONTROLLED_SIMPLEX, candidate).function == VdeTerSlotFunction::ASC;
            };
            const auto end = slot + 1 + 60 * VdeTerSlot::TDMA_CHANNELS;
            auto first = slot + 1;
            while (first < end && !isAsc(first))
                first++;
            lastShortAckSlot = end - 1;
            while (lastShortAckSlot > first && !isAsc(lastShortAckSlot))
                lastShortAckSlot--;
            require(first < lastShortAckSlot, "Missing distinct ASC opportunities in the short-data response window");
            scheduleAt(clock.atSlot(first), action);
        }
    }

    virtual void finish() override
    {
        std::vector<Burst> shortData;
        std::vector<Burst> replies;
        for (const auto& burst : bursts) {
            if (!burst.frame)
                continue;
            const auto type = burst.frame->getMessageType();
            if (type == 92 || type == 93)
                shortData.push_back(burst);
            else if (type == 13)
                replies.push_back(burst);
        }
        for (const auto& data : shortData)
            require(getVdeTerOpportunity(VdeTerMap::CONTROLLED_SIMPLEX, data.slot).function == VdeTerSlotFunction::RAC,
                "VDE-TER short data used a non-RAC resource");
        for (const auto& ack : replies)
            require(getVdeTerOpportunity(VdeTerMap::CONTROLLED_SIMPLEX, ack.slot).function == VdeTerSlotFunction::ASC,
                "VDE-TER acknowledgment used a non-ASC resource");
        if (scenario == "short") {
            require(shortData.size() == 3 && replies.size() == 2,
                "Invalid short data RF counts");
            require(ship->outcomes.size() == 5 && ship->outcomes.at(1).first == VDE_SUCCESS &&
                ship->outcomes.at(2).first == VDE_SUCCESS && ship->outcomes.at(3).first == VDE_SUCCESS &&
                ship->outcomes.at(4).first == VDE_FRAME_TOO_LONG && ship->outcomes.at(5).first == VDE_FRAME_TOO_LONG,
                "Invalid VDE socket outcomes");
            const auto firstAck = replies[0].end;
            const auto secondAcknowledged = std::find_if(shortData.begin(), shortData.end(), [](const Burst& burst) {
                return burst.frame->getMessageType() == 92 &&
                    staticPtrCast<const VdeTerShortData>(burst.frame)->getPayloadArraySize() == 5;
            });
            require(secondAcknowledged != shortData.end() && secondAcknowledged->start >= firstAck,
                "A second acknowledged request started before the first reply");
            shore->verifyShortData({{shipMmsi, controller, 217}, {shipMmsi, controller, 5}, {shipMmsi, controller, 218}});
        }
        else if (scenario == "shortAckWindow") {
            if (variant >= 1 && variant <= 3) {
                std::vector<int64_t> slots;
                for (const auto& burst : bursts)
                    if (burst.node == "ship" && burst.name == "ASM broadcast")
                        slots.push_back(burst.slot);
                const auto expected = variant == 2 ? 438 : 745;
                if (slots.size() != 1 || slots.front() != expected)
                    throw cRuntimeError("Expected ASM at %d, observed %zu bursts from slot %lld", expected, slots.size(),
                        slots.empty() ? -1LL : (long long)slots.front());
                if (variant >= 2) {
                    require(shortData.empty() && replies.empty(), "Unexpected VDE traffic in the ASM control");
                    EV << "VDE-TER short access observations passed\n";
                    return;
                }
                require(replies.size() == 2 && replies.front().slot < 438 && replies.back().slot == 438,
                    "Addressed reply missed the competing ASM opportunity");
            }
            require(shortData.size() == 1 && replies.size() == 2 && shore->received.empty() &&
                replies[1].slot == (variant == 1 ? 438 : lastShortAckSlot), "Short-data ACK fixture omitted the two scripted responses");
            require(receivedAcks.size() == 2 && receivedAcks.front().first == controller + 5 &&
                receivedAcks.back().first == controller, "Missing wrong-peer or matching ACK at ship radio");
            const auto arrival = receivedAcks.back().second;
            if (variant != 1)
                require(arrival == matchingAckTime(), "Final ASC ACK arrival shifted");
            // A decoded ACK at the deadline precedes the MAC timeout event.
            const auto expected = variant == 4 ? std::make_pair(VDE_EXPIRED, arrival - SimTime::fromRaw(1)) :
                std::make_pair(VDE_SUCCESS, arrival);
            require(ship->outcomes.size() == 1 && ship->outcomes.at(1) == expected,
                "Incorrect short-data outcome or completion time at ACK deadline");
        }
        else if (scenario == "selection") {
            require(shortData.size() == 1 && replies.empty() && shore->received.size() == 1 &&
                ship->outcomes.size() == 1 && ship->outcomes.at(1).first == VDE_SUCCESS &&
                ship->outcomes.at(1).second == shortData.front().end, "RAC request did not complete exactly once");
            const auto slot = shortData.front().slot;
            // Controlled simplex reserves hexslots 3 through 8 on lane zero for RAC.
            // From 223 the four 108-slot searches have 7, 6, 6 and 8 starts.
            const auto offset = slot % 90;
            require(offset % 6 == 0 && offset >= 18 && offset <= 48 &&
                (variant == 0 ? slot >= 222 && slot < 330 : slot >= 547 && slot < 655),
                "RAC start was outside the first eligible search interval");
            const auto& data = shore->received.front();
            require(data->getSourceId() == shipMmsi && data->getDestinationId() == controller &&
                data->getPayloadArraySize() == 6 && shortData.front().frame->getMessageType() == 93,
                "Wrong RAC short-data identity or length");
            for (size_t i = 0; i < 6; ++i)
                require(data->getPayload(i) == 0x7d, "Wrong RAC short-data payload");
        }
        else if (scenario == "tiers") {
            require(shortData.size() == 1 && ship->outcomes.size() == 1 && ship->outcomes.at(1).first == VDE_SUCCESS &&
                shore->received.size() == 1, "The RAC tier fixture did not complete the short-data exchange");
            if (variant > 5)
                require(shortData.front().slot == tierSlot, "Missing lower-tier RAC transmission with seven free choices");
            else
                require(liveFreeCandidates.count(shortData.front().slot), "RAC chose a lower tier despite sufficient rule-1 candidates");
        }
        else if (scenario == "lateRetry") {
            const auto mac = getParentModule()->getSubmodule("ship")->getSubmodule("terMac");
            const auto draws = mac->getRNG(0)->getNumbersDrawn();
            if ((variant != 1 && draws != 4) || (variant == 1 && (draws < 1 || draws > 4)))
                throw cRuntimeError("Unexpected number of RAC random draws %lld", (long long)draws);
            std::set<int64_t> actual;
            for (const auto& burst : bursts)
                if (burst.node == "ship" && burst.name == "AIS VHF burst" && lateBlockSlots.count(burst.slot))
                    actual.insert(burst.slot);
            require(!lateBlockSlots.empty() && actual == lateBlockSlots && ship->outcomes.size() == 1,
                "Not every late competing slot had actual own AIS RF");
            if (variant == 0)
                require(ship->outcomes.at(1).second == clock.atSlot(1278) && shortData.empty() && shore->received.empty() && ship->outcomes.at(1).first == VDE_NO_ACCESS,
                    "Late AIS conflicts did not exhaust the RAC retry budget");
            else
                require(shortData.size() == 1 && shore->received.size() == 1 && shortData.front().slot > *lateBlockSlots.rbegin() &&
                    ship->outcomes.at(1).first == VDE_SUCCESS, "RAC did not resume after late conflicts ceased");
            // In the paired seed, remove interference only for the final attempt.
            if (variant == 2)
                require(shortData.front().slot == 1278, "Missing final RAC opportunity before exhaustion");
        }
        else if (scenario == "retry") {
            if (variant == 0)
                require(shortData.empty() && ship->outcomes.at(1).first == VDE_NO_ACCESS &&
                    ship->outcomes.at(1).second == clock.atSlot(188 + 4 * 36), "RAC retry exhaustion did not respect its intervals");
            else
                // Two 36-slot searches from 188 reach 260. The authorized
                // 40-hexslot override then admits 18 RAC positions from
                // 288 through 498, with 498 before the boundary at 500.
                require(shortData.size() == 1 && shortData.front().slot == 498 &&
                    ship->outcomes.at(1) == std::make_pair(VDE_SUCCESS, shortData.front().end),
                    "Short data did not use the last opportunity of the extended RAC interval");
            if (variant == 1)
                shore->verifyShortData({{shipMmsi, controller, 6}});
        }
        else if (scenario == "override") {
            const auto expected = variant == 1 ? 45u : 5u;
            require(shortData.size() == expected && ship->outcomes.size() == expected, "MAC override fixture did not complete all requests");
            for (unsigned id = 1; id <= expected; ++id)
                require(ship->outcomes.at(id).first == VDE_SUCCESS, "A short data request failed under the MAC override");
            std::set<int64_t> frames;
            for (size_t i = 0; i < 5; i++)
                frames.insert(shortData[i].slot / 90);
            require(frames.size() == 5, "Actual short data exceeded the override allowance");
            if (variant == 1) {
                frames.clear();
                for (size_t i = 5; i < expected; i++)
                    frames.insert(shortData[i].slot / 90);
                require(shortData[5].start >= SimTime(490) && frames.size() < expected - 5,
                    "The bulletin quota was not restored after the MAC override expired");
                require(sawManufacturerReport, "The integrated Class A ship did not transmit its manufacturer-only AIS report");
            }
        }
        else {
            require(shortData.size() == 1, "Expected eventual VDE-TER RF in the priority case");
            bool sawAis = false;
            bool sawAsm = false;
            for (const auto& burst : bursts) {
                if (burst.node != "ship")
                    continue;
                sawAis |= burst.name == "AIS VHF burst" && burst.slot == 210;
                sawAsm |= burst.name == "ASM broadcast" && burst.slot == 216;
                if (burst.name == "AIS VHF burst" || burst.name == "ASM broadcast")
                    require(burst.end <= shortData.front().start || shortData.front().end <= burst.start,
                        "Overlapping ship equipment transmissions");
            }
            require(sawAis && sawAsm, "Missing AIS or ASM equipment control RF");
        }
        EV << "VDE-TER short access observations passed\n";
    }

  public:
    virtual ~VdeTerShortProbe() { cancelAndDelete(action); }
};

Define_Module(VdeTerShortProbe);

} // namespace inet::vdes::test

#endif

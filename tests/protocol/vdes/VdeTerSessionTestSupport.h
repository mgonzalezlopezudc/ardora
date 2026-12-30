// SPDX-License-Identifier: LGPL-3.0-or-later

#ifndef __INET_VDETERSESSIONTESTSUPPORT_H
#define __INET_VDETERSESSIONTESTSUPPORT_H

#include "VdeTerShortTestSupport.h"
#include "inet/physicallayer/wireless/common/contract/packetlevel/INarrowbandSignalAnalogModel.h"
#include "inet/common/lifecycle/LifecycleController.h"
#include "ardora/linklayer/vdes/ter/VdeTerResourceMessage_m.h"

namespace inet::vdes::test {

class VdeTerSessionResponseChannel : public cIdealChannel
{
  private:
    uint32_t vessel = 0;
    int omit = 0;
    int remaining = 0;
    int firstType = 13;
    bool discardAnnouncement = false;
    bool denyRenewal = false;

  public:
    void configure(uint32_t vessel, int omit, int remaining, int firstType = 13)
    {
        this->vessel = vessel;
        this->omit = omit;
        this->remaining = remaining;
        this->firstType = firstType;
    }

    void denyNextRenewal(uint32_t destination)
    {
        configure(destination, 1, 1);
        denyRenewal = true;
    }

    // Match the complete decoded radio packet on its way into the ship MAC.
    std::vector<uint8_t> expectedReplay;
    int replayCount = 0;

    int pendingLosses() const { return remaining; }

    void discardBroadcastAnnouncement(uint32_t source)
    {
        vessel = source;
        discardAnnouncement = true;
        remaining = 1;
    }

    virtual Result processMessage(cMessage *message, const SendOptions&, simtime_t) override
    {
        Result result;
        if (!expectedReplay.empty() && check_and_cast<Packet *>(message)->peekDataAsBytes()->getBytes() == expectedReplay)
            ++replayCount;
        if (remaining == 0)
            return result;
        auto packet = check_and_cast<Packet *>(message);
        const auto messages = decodeVdeTerFrames(*packet);
        if (discardAnnouncement && messages.size() == 1 && messages.front()->getMessageType() == 90 &&
            messages.front()->getSourceId() == vessel) {
            remaining--;
            result.discard = true;
            return result;
        }
        if (messages.size() != 2 || messages[0]->getMessageType() != firstType ||
            messages[1]->getMessageType() != 4 ||
            check_and_cast<const VdeTerResourceAllocation *>(messages[1].get())->getDestinationId() != vessel)
            return result;
        remaining--;
        packet->eraseAtFront(packet->getDataLength());
        if (denyRenewal) {
            // Script the unavailable-resource response before RF, leaving all three masks intact.
            auto ack = staticPtrCast<VdeTerAcknowledgment>(messages.front()->dupShared());
            ack->setAdaptation(3);
            packet->insertAtFront(encodeVdeTerFrame(17, ack));
        }
        else
            packet->insertAtFront(encodeVdeTerFrame(17, messages[1 - omit]));
        return result;
    }
};

Define_Channel(VdeTerSessionResponseChannel);

class VdeTerSessionProbe : public cSimpleModule, public cListener, public LifecycleController
{
  private:
    static constexpr uint32_t controller = 244000001;
    static constexpr uint32_t firstVessel = 244001001;
    static constexpr int fragmentCapacity = 215;
    static constexpr int segmentHeader = 4;

    VdesSlotClock clock{VdeTerBulletin::EPOCH};
    VdeTerSocketProbe *shore = nullptr;
    std::array<VdeTerSocketProbe *, 2> ships{};
    cMessage *action = nullptr;
    cMessage *interference = nullptr;
    cMessage *aisConflict = nullptr;
    cMessage *stop = nullptr;
    cMessage *restart = nullptr;
    std::string scenario;
    int variant = 0;
    std::map<std::pair<uint32_t, int64_t>, int> grants;
    std::map<int64_t, int64_t> downlinkGrantSlots;
    std::map<std::pair<uint32_t, int64_t>, int> counts;
    std::map<uint32_t, std::vector<unsigned>> ordinals;
    std::map<std::pair<uint32_t, int64_t>, uint16_t> feedback;
    std::map<std::pair<uint32_t, int64_t>, uint16_t> previousFeedback;
    std::map<std::pair<uint32_t, int64_t>, int64_t> feedbackSlot;
    VdeTerSessionResponseChannel *responseLoss = nullptr;
    std::map<int64_t, uint16_t> oldestFeedback;
    std::map<int64_t, std::vector<unsigned>> ackRows;
    std::vector<unsigned> freshAckFragments;
    std::map<int64_t, unsigned> inducedLossMasks;
    std::map<unsigned, int> receiverRequests;
    int64_t lostFrame = -1;
    int interferenceCount = 0;
    size_t initialLength = 0;
    int actionIndex = 0;
    int announcements = 0;
    int broadcastRequests = 0;
    int relayRequests = 0;
    simtime_t lastDataEnd;
    simtime_t lastInitialUplinkEnd;
    std::vector<std::pair<VdeServiceResult, simtime_t>> relayOutcomes;
    std::set<int64_t> blockedSlots;
    struct ShortBurst
    {
        int type;
        uint32_t source;
        uint32_t destination;
        int64_t slot;
    };
    std::vector<ShortBurst> shortBursts;
    bool stopped = false;

    int64_t firstDataFrame = -1;
    int continuationFragments = 0;
    int continuationAcks = 0;
    int continuationGrants = 0;
    simtime_t lastAckEnd;
    int competingRequests = 0;
    int competingGrants = 0;
    int64_t competingFrame = -1;
    int competingFragments = 0;
    bool retryAfterDenial = false;
    simtime_t retryStart;
    int freshGrants = 0;
    int freshFragments = 0;

    bool continuationDownlink() const
    {
        return scenario == "continuation" && (variant == 2 || variant == 3);
    }

    static std::vector<uint8_t> payload(size_t size, unsigned seed)
    {
        std::vector<uint8_t> bytes(size);
        for (size_t i = 0; i < bytes.size(); i++)
            bytes[i] = (i * 193 + i / 251 + seed) % 256;
        return bytes;
    }

    void submit(size_t vessel, size_t size, unsigned seed)
    {
        ships[vessel]->submitSegment(controller, payload(size, seed));
    }

    Ptr<const Chunk> oldResponse;
    simtime_t replayTime = SimTime(-1);
    int freshRequests = 0;
    bool exhaustRetries() const { return scenario == "loss" && variant == 3; }

    simtime_t freshAckSubmissionTime() const
    {
        return SimTime(exhaustRetries() || variant >= 5 ? 100 : 75);
    }

    void jam(int64_t frame)
    {
        if (lostFrame < 0)
            lostFrame = frame;
        interferenceCount++;
        scheduleAt(simTime() + SimTime::fromRaw(1), interference);
    }

    void setReplyInterval(int interval)
    {
        auto value = makeShared<VdeTerMacControl>();
        value->setSourceId(controller);
        value->setRacInterval(interval);
        value->setShortDataLimit(8);
        auto packet = new Packet("VDE-TER reply interval", encodeVdeTerFrame(17, value));
        sendLowerBand(packet);
    }

    void sendLowerBand(Packet *packet)
    {
        packet->addTag<PacketProtocolTag>()->setProtocol(&vdeTerProtocol);
        const auto band = packet->addTag<SignalBandReq>();
        band->setCenterFrequency(getVdeTerDataFrequency(VdeTerLeg::LOWER));
        band->setBandwidth(Hz(100000));
        packet->addTag<SignalPowerReq>()->setPower(W(50));
        send(packet, "scriptedOut");
    }

    std::map<const VdeTerSocketProbe *, size_t> expectedDeliveries;

    void verifyDelivery(uint32_t source, size_t size, unsigned seed)
    {
        verifyDeliveryAt(shore, controller, source, size, seed);
    }

    void verifyDeliveryAt(const VdeTerSocketProbe *recipient, uint32_t destination, uint32_t source, size_t size, unsigned seed)
    {
        const auto expected = payload(size, seed);
        int matching = 0;
        for (const auto& segment : recipient->segments) {
            if (segment->getSourceId() != source || segment->getPayloadArraySize() != size)
                continue;
            require(segment->getDestinationId() == destination, "Wrong original destination");
            for (size_t i = 0; i < expected.size(); i++)
                require(segment->getPayload(i) == expected[i], "Segment changed during reassembly");
            matching++;
        }
        require(matching == 1, "Segment delivery must occur once");
        ++expectedDeliveries[recipient];
    }

    void verifyDeliveryTotals()
    {
        // Each expected segment has a distinct (recipient, source, length).
        // Account for all callbacks, including those at unintended recipients.
        for (auto *app : {shore, ships[0], ships[1]}) {
            if (app->segments.size() != expectedDeliveries[app])
                throw cRuntimeError("Unexpected segment count at %s: got %zu, expected %zu",
                    app->getFullPath().c_str(), app->segments.size(), expectedDeliveries[app]);
            if (scenario != "shortDirections")
                require(app->received.empty(), "Segment exchange delivered unexpected short data");
        }
    }

    // A4-4.17, controlled simplex lane 2. Compare the actual packet boundaries:
    // an ACK followed by a separate uplink grant is not a compound response.
    void observeContinuation(const ITransmission *tx, const std::vector<Ptr<const VdeTerMessage>>& messages)
    {
        const auto slot = clock.slotAt(tx->getStartTime());
        const auto frame = slot / 90;
        const auto offset = slot % 90;
        const bool down = continuationDownlink();
        const auto source = down ? controller : firstVessel;
        const auto destination = down ? firstVessel : controller;
        const bool more = initialLength > 3006;
        for (const auto& message : messages) {
            if (variant == 5 || variant == 6) {
                if (const auto request = dynamicPtrCast<const VdeTerResourceRequest>(message)) {
                    if (request->getSourceId() == firstVessel + 1 && continuationAcks == 0) {
                        require(continuationGrants == 1 && request->getDestinationId() == controller &&
                            offset % 6 == 0 && offset >= 18 && offset < 54,
                            "Competing request must reach RAC during the incumbent association");
                        competingRequests++;
                    }
                }
                if (const auto grant = dynamicPtrCast<const VdeTerResourceAllocation>(message)) {
                    if (grant->getDestinationId() == firstVessel + 1) {
                        require(grant->getSourceId() == controller && grant->getTransmitChannel() == 5 &&
                            grant->getReceiveChannel() == 6 && frame + grant->getFrameDelay() > firstDataFrame + 1,
                            "The competitor received an overlapping or different resource");
                        if (variant == 6)
                            require(frame == firstDataFrame - 1 && grant->getFrameDelay() == 4 && continuationAcks == 0 &&
                                offset % 6 == 0 && offset >= 54 && messages.size() == 1,
                                "Expected a future competing allocation within the requested renewal hold");
                        competingFrame = frame + grant->getFrameDelay();
                        competingGrants++;
                        continue;
                    }
                }
                if (message->getSourceId() == firstVessel + 1) {
                    if (const auto data = dynamicPtrCast<const VdeTerDataFragment>(message)) {
                        const int position = competingFragments++;
                        require(frame == competingFrame && offset == 2 + 6 * position &&
                            data->getDestinationId() == controller && data->getFragmentNumber() == position &&
                            data->getFramePosition() == position + 1 && data->getFragmentCount() == 4,
                            "Competing fragment did not match its granted lane, frame or ordinal");
                    }
                    continue;
                }
                if (const auto ack = dynamicPtrCast<const VdeTerAcknowledgment>(message)) {
                    if (ack->getDestinationId() == firstVessel + 1)
                        continue;
                }
            }
            if (const auto grant = dynamicPtrCast<const VdeTerResourceAllocation>(message)) {
                const bool initial = continuationGrants++ == 0;
                require(grant->getSourceId() == controller && grant->getDestinationId() == firstVessel &&
                    grant->getTransmitChannel() == 5 && grant->getReceiveChannel() == 6 && grant->getFrameDelay() == (initial && variant == 6 ? 4 : 1),
                    "Unexpected continuation grant endpoints, channel pair or delay");
                if (initial)
                    firstDataFrame = frame + grant->getFrameDelay();
                else
                    require(more && variant != 4 && variant != 6 && frame == firstDataFrame, "Unrequested or late renewal");
                if (initial || down)
                    require(offset % 6 == 0 && offset >= 54 && messages.size() == (initial && down ? 2 : 1),
                        "Expected an ASC assignment before the data frame");
                else
                    require(messages.size() == 2 && messages[0]->getMessageType() == 13 &&
                        messages[1]->getMessageType() == 4, "Uplink renewal was separate from the ACK");
            }
            if (const auto data = dynamicPtrCast<const VdeTerDataFragment>(message)) {
                const int ordinal = continuationFragments++;
                const auto position = ordinal % 14;
                const int expectedType = position == 0 ? 74 : position == 13 ? 76 : 75;
                require(data->getMessageType() == expectedType, "Unexpected continuation data message type");
                require(messages.size() == 1 && data->getSourceId() == source && data->getDestinationId() == destination &&
                    frame == firstDataFrame + ordinal / 14 && offset == 2 + 6 * position &&
                    data->getFragmentNumber() == ordinal && data->getFramePosition() == position + 1 &&
                    data->getFragmentCount() == (ordinal < 14 ? 14 : 1) &&
                    data->getPayloadArraySize() == (ordinal < 14 ? 215 : 1), "Unexpected continuation fragment");
                // Link ID precedes the 15-byte Table 49 or 51 header. Byte 15 is field 8.
                if (ordinal >= 13)
                    require(tx->getPacket()->peekDataAsBytes()->getBytes().at(15) == (ordinal == 13 && more),
                        "Wrong continue-resource-usage flag");
            }
            if (const auto ack = dynamicPtrCast<const VdeTerAcknowledgment>(message)) {
                const bool renew = more && !down && variant != 4 && variant != 6 && continuationAcks == 0;
                require(frame == firstDataFrame + continuationAcks && offset == 86 &&
                    ack->getSourceId() == destination && ack->getDestinationId() == source &&
                    !ack->getNackMask(0) && !ack->getNackMask(1) && !ack->getNackMask(2) &&
                    ack->getAdaptation() == (variant == 4 || variant == 6 ? 3 : 0) && messages.size() == (renew ? 2 : 1) &&
                    (!renew || messages[1]->getMessageType() == 4), "Wrong DSCH acknowledgment or renewal");
                ++continuationAcks;
                lastAckEnd = tx->getEndTime();
            }
        }
    }

    void verifyContinuation()
    {
        const bool denied = variant == 4 || variant == 6;
        const bool renewed = variant == 1 || variant == 3 || variant == 5;
        const auto& results = continuationDownlink() ? shore->outcomes : ships[0]->outcomes;
        require(continuationFragments == (renewed ? 15 : 14) && continuationGrants == (renewed ? 2 : 1) &&
            continuationAcks == continuationGrants, "Unexpected continuation exchange length");
        const auto& result = results.at(1);
        require(results.size() == (retryAfterDenial ? 2 : 1) && result.first == (denied ? VDE_NO_ACK : VDE_SUCCESS) &&
            result.second >= lastAckEnd && result.second < clock.atSlot(clock.slotAt(lastAckEnd) + 1),
            "Request did not complete on receipt of its final DSCH response");
        if (denied) {
            if (variant == 4)
                require(responseLoss->pendingLosses() == 0, "Scripted EDN did not run");
            else
                require(responseLoss == nullptr, "Resource exhaustion must produce a native shore reply");
        }
        else if (continuationDownlink()) {
            require(announcements == 1, "Missing initial downlink announcement");
            verifyDeliveryAt(ships[0], firstVessel, controller, initialLength, 17);
        }
        else
            verifyDelivery(firstVessel, initialLength, 17);
        if (variant == 5 || variant == 6) {
            require(competingRequests > 0 && competingGrants == 1 && competingFragments == 4 && ships[1]->outcomes.size() == 1 &&
                ships[1]->outcomes.at(1).first == VDE_SUCCESS,
                "Competing request did not contend during continuation and complete later");
            verifyDelivery(firstVessel + 1, 700, 41);
        }
        if (retryAfterDenial) {
            require(retryStart > result.second && freshGrants == 2 && freshFragments == 15 && results.at(2).first == VDE_SUCCESS,
                "Fresh request after resource denial did not complete on its own allocations");
            verifyDelivery(firstVessel, initialLength, 99);
        }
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
        if (scenario == "continuation" && variant == 7) {
            retryAfterDenial = true;
            variant = 6;
        }
        auto network = getParentModule();
        shore = check_and_cast<VdeTerSocketProbe *>(network->getSubmodule("shore")->getSubmodule("terApp"));
        for (size_t i = 0; i < ships.size(); i++)
            ships[i] = check_and_cast<VdeTerSocketProbe *>(network->getSubmodule("ship", i)->getSubmodule("terApp"));
        if (scenario == "continuation" && variant == 4) {
            auto source = network->getSubmodule("shore")->getSubmodule("terMac")->gate("radioOut");
            auto destination = source->getNextGate();
            source->disconnect();
            responseLoss = check_and_cast<VdeTerSessionResponseChannel *>(
                cChannelType::get("VdeTerSelectiveResponseLoss")->create("denyRenewal"));
            responseLoss->denyNextRenewal(firstVessel);
            source->connectTo(destination, responseLoss);
        }
        if (exhaustRetries() || (scenario == "ack" && variant >= 2) || (scenario == "downlink" && variant == 4)) {
            auto source = network->getSubmodule("ship", 0)->getSubmodule("terRadio")->gate("receiveOut", 2);
            auto destination = source->getNextGate();
            source->disconnect();
            auto channel = check_and_cast<VdeTerSessionResponseChannel *>(cChannelType::get("VdeTerSelectiveResponseLoss")->create("responseLoss"));
            responseLoss = channel;
            if (scenario == "downlink")
                channel->configure(firstVessel, 0, 1, 90);
            else if (!exhaustRetries())
                channel->configure(firstVessel, variant == 4 ? 1 : 0, variant == 3 ? 3 : variant >= 5 ? 2 : 1);
            source->connectTo(destination, channel);
        }
        if (scenario == "shipBroadcast" && variant == 1) {
            auto source = network->getSubmodule("ship", 1)->getSubmodule("terRadio")->gate("receiveOut", 2);
            auto destination = source->getNextGate();
            source->disconnect();
            auto channel = check_and_cast<VdeTerSessionResponseChannel *>(cChannelType::get("VdeTerSelectiveResponseLoss")->create("announcementLoss"));
            channel->discardBroadcastAnnouncement(firstVessel);
            source->connectTo(destination, channel);
        }
        network->getSubmodule("radioMedium")->subscribe(IRadioMedium::signalAddedSignal, this);
        action = new cMessage("Submit VDE-TER segment");
        interference = new cMessage("Interfere with VDE-TER burst");
        aisConflict = new cMessage("Submit AIS after the announced fragment count");
        stop = new cMessage("Stop vessel after first data burst");
        restart = new cMessage("Restart vessel before fresh access");
        initialLength = scenario == "fragmentation" ? std::array<size_t, 6>{211, 212, 500, 65535, 426, 427}.at(variant) :
            scenario == "ack" ? 500 : 1200;
        if (scenario == "continuation")
            initialLength = variant == 0 || variant == 2 ? 3006 : 3007;
        else if (scenario == "ack" && variant > 0)
            initialLength = variant == 3 ? 24000 : variant >= 5 ? 12000 : 5000;
        else if (scenario == "downlink")
            initialLength = variant == 0 ? 5000 : 800;
        else if (scenario == "shoreBroadcast" || scenario == "shipBroadcast")
            initialLength = scenario == "shoreBroadcast" ? (variant == 0 ? 3006 : 0) : (variant == 3 ? 3006 : 500);
        else if (scenario == "relay") {
            initialLength = 500;
            network->getSubmodule("shore")->getSubmodule("terMac")->subscribe("relayOutcome", this);
        }
        else if (scenario == "loss" && variant == 3)
            initialLength = 8000;
        if (scenario == "shortDirections" && variant == 1)
            scheduleAt(SimTime(6240, SIMTIME_MS), action);
        else
            scheduleAt(SimTime(5), action);
    }

    virtual void handleMessage(cMessage *message) override
    {
        if (message == aisConflict) {
            const auto blockRelay = scenario == "relay";
            auto report = makeShared<ais::AisClassAPositionReport>();
            report->setMmsi(blockRelay ? controller : firstVessel);
            report->setLatitude(31200000);
            report->setLongitude(2700000);
            auto node = blockRelay ? getParentModule()->getSubmodule("shore") : getParentModule()->getSubmodule("ship", 0);
            sendDirect(new Packet("Competing AIS", report), node->getSubmodule("aisMac")->gate("scriptedIn"));
            if (blockRelay || scenario == "shortDirections") {
                blockedSlots.erase(blockedSlots.begin());
                if (!blockedSlots.empty())
                    scheduleAt(clock.atSlot(*blockedSlots.begin()), aisConflict);
            }
            return;
        }
        if (message == stop || message == restart) {
            std::map<std::string, std::string> parameters;
            LifecycleOperation *operation;
            if (message == restart)
                operation = new ModuleStartOperation();
            else {
                operation = variant == 0 ? static_cast<LifecycleOperation *>(new ModuleStopOperation()) : new ModuleCrashOperation();
                stopped = true;
                scheduleAt(SimTime(61), restart);
            }
            operation->initialize(getParentModule()->getSubmodule("ship", 0), parameters);
            initiateOperation(operation);
            return;
        }
        if (exhaustRetries() && simTime() == replayTime) {
            require(ships[0]->outcomes.at(1).first == VDE_NO_ACK && shore->segments.empty() && oldResponse,
                "Replay requires a failed transfer and captured renewal");
            auto packet = new Packet("Delayed ACK and renewal", oldResponse);
            responseLoss->expectedReplay = packet->peekDataAsBytes()->getBytes();
            sendLowerBand(packet);
            scheduleAt(freshAckSubmissionTime(), action);
            return;
        }
        if (message == interference) {
            auto value = makeShared<VdeTerShortData>();
            value->setSourceId(244001900);
            auto packet = new Packet("Session interferer", encodeVdeTerFrame(17, value));
            sendLowerBand(packet);
            return;
        }
        if (scenario == "shortDirections") {
            const auto step = actionIndex++;
            if (variant == 0) {
                if (step == 0) {
                    shore->submit(firstVessel, 13, true);
                    scheduleAt(SimTime(35), action);
                }
                else if (step == 1) {
                    ships[0]->submit(firstVessel + 1, 17, true);
                    scheduleAt(SimTime(75), action);
                }
                else
                    shore->submit(0, 19, false);
            }
            else if (step == 0) {
                setReplyInterval(200);
                scheduleAt(SimTime(6350, SIMTIME_MS), action);
            }
            else if (step == 1) {
                shore->submit(firstVessel, 13, true);
                scheduleAt(SimTime(61440, SIMTIME_MS), action);
            }
            else if (step == 2) {
                setReplyInterval(10);
                scheduleAt(SimTime(75), action);
            }
            else
                shore->submit(firstVessel, 17, true);
            return;
        }
        if (scenario == "downlinkPriority") {
            if (actionIndex++ == 0) {
                shore->submitSegment(firstVessel, payload(1, 1));
                scheduleAt(SimTime(7), action);
                return;
            }
            // One announced transfer, then four queued requests for the same vessel.
            require(announcements == 1 && counts.empty(), "Expected an initial grant before the first data burst");
            for (unsigned id = 2; id <= 5; id++) {
                if (variant && (id == 3 || id == 5))
                    shore->submitExpeditedDownlink(firstVessel, payload(id, id));
                else
                    shore->submitSegment(firstVessel, payload(id, id));
            }
            shore->submitExpeditedDownlink(0, {6});
            ships[0]->submitExpeditedDownlink(controller, {7});
            return;
        }
        if (actionIndex++ == 0) {
            if (scenario == "relay") {
                ships[0]->submitSegment(firstVessel + 1, payload(initialLength, 17));
                if (variant != 0)
                    scheduleAt(SimTime(75), action);
                return;
            }
            if (scenario == "shoreBroadcast" || scenario == "shipBroadcast") {
                auto sender = scenario == "shoreBroadcast" ? shore : ships[0];
                sender->submitSegment(0, payload(initialLength, 17));
                sender->submitSegment(0, payload(3007, 31));
                return;
            }
            if (scenario == "downlink" || continuationDownlink()) {
                shore->submitSegment(firstVessel, payload(initialLength, 17));
                if (scenario == "downlink" && variant >= 3)
                    scheduleAt(SimTime(75), action);
                return;
            }
            submit(0, initialLength, 17);
            if (scenario == "continuation" && (variant == 5 || variant == 6)) {
                // Run 6 reserves the competing lane before first use extends the
                // incumbent hold. Run 5 requests the lane after first use.
                scheduleAt(variant == 6 ? SimTime(12800, SIMTIME_MS) : SimTime(8), action);
            }
            if (scenario == "fragmentation" && variant == 3)
                submit(0, 65536, 31);
            if (scenario == "concurrency")
                submit(1, initialLength + 1, 23);
            if (scenario == "ack" || scenario == "lifecycle")
                scheduleAt(scenario == "lifecycle" ? SimTime(126) : freshAckSubmissionTime(), action);
        }
        else if (scenario == "continuation" && (variant == 5 || variant == 6)) {
            if (actionIndex == 2) {
                submit(1, 700, 41);
                if (retryAfterDenial)
                    scheduleAt(SimTime(45), action);
            }
            else {
                retryStart = simTime();
                submit(0, initialLength, 99);
            }
        }
        else if (scenario == "downlink")
            shore->submitSegment(firstVessel, payload(700, 41));
        else if (scenario == "relay")
            ships[0]->submitSegment(firstVessel + 1, payload(700, 41));
        else
            submit(0, 700, 41);
    }

    virtual void receiveSignal(cComponent *, simsignal_t, cObject *value, cObject *) override
    {
        Enter_Method_Silent();
        const auto tx = check_and_cast<const ITransmission *>(value);
        const auto packet = tx->getPacket();
        const auto messages = decodeVdeTerFrames(*packet);
        if (messages.empty())
            return;
        const auto opportunity = getVdeTerOpportunity(VdeTerMap::CONTROLLED_SIMPLEX, clock.slotAt(tx->getStartTime()));
        const auto frame = opportunity.slot.frame;
        if (exhaustRetries() && simTime() == replayTime && packet->peekDataAsBytes()->getBytes() == responseLoss->expectedReplay) {
            require(opportunity.function == VdeTerSlotFunction::DSCH && messages.size() == 2,
                "Delayed renewal did not use DSCH");
            return;
        }
        const bool recovered = exhaustRetries() && simTime() >= freshAckSubmissionTime();
        if (scenario == "shortDirections") {
            for (const auto& message : messages) {
                if (const auto data = dynamicPtrCast<const VdeTerShortData>(message)) {
                    require(opportunity.function == (data->getSourceId() == controller ? VdeTerSlotFunction::ASC : VdeTerSlotFunction::RAC),
                        "A short-data burst used the wrong signaling function");
                    const auto slot = clock.slotAt(tx->getStartTime());
                    shortBursts.push_back({data->getMessageType(), data->getSourceId(), data->getDestinationId(), slot});
                    if (variant == 1 && data->getSourceId() == controller && simTime() < SimTime(60)) {
                        for (auto candidate = slot + 1; candidate < slot + 61; candidate++)
                            if (getVdeTerOpportunity(VdeTerMap::CONTROLLED_SIMPLEX, candidate).function == VdeTerSlotFunction::RAC)
                                blockedSlots.insert(candidate);
                        if (!blockedSlots.empty())
                            rescheduleAt(clock.atSlot(*blockedSlots.begin()), aisConflict);
                    }
                }
                if (const auto ack = dynamicPtrCast<const VdeTerAcknowledgment>(message)) {
                    require(opportunity.function == VdeTerSlotFunction::RAC, "A receiving ship sent a short ACK outside RAC");
                    shortBursts.push_back({13, ack->getSourceId(), ack->getDestinationId(), clock.slotAt(tx->getStartTime())});
                }
            }
            return;
        }
        const bool fresh = retryAfterDenial && retryStart != SIMTIME_ZERO;
        if (scenario == "continuation" && !fresh)
            observeContinuation(tx, messages);
        const auto downlink = scenario == "downlink" || scenario == "downlinkPriority" ||
            scenario == "shoreBroadcast" || continuationDownlink();
        for (const auto& message : messages) {
            if (exhaustRetries() && replayTime >= SIMTIME_ZERO) {
                if (message->getMessageType() == 90) {
                    require(recovered && message->getSourceId() == firstVessel, "Unexpected access after terminal failure");
                    ++freshRequests;
                }
                if (dynamicPtrCast<const VdeTerDataFragment>(message))
                    require(freshRequests == 1, "Data resumed without fresh access");
            }
            if (scenario == "relay") {
                if (const auto announcement = dynamicPtrCast<const VdeTerResourceRequest>(message)) {
                    if (opportunity.function == VdeTerSlotFunction::RAC) {
                        require(announcement->getSourceId() == firstVessel && announcement->getDestinationId() == controller &&
                            announcement->getOriginalSourceId() == firstVessel && announcement->getOriginalDestinationId() == firstVessel + 1,
                            "Wrong immediate or original identity on relay solicitation");
                        relayRequests++;
                    }
                    else {
                        require(opportunity.function == VdeTerSlotFunction::ASC && messages.size() == 2 &&
                            announcement->getSourceId() == controller && announcement->getDestinationId() == firstVessel + 1 &&
                            announcement->getOriginalSourceId() == firstVessel && announcement->getOriginalDestinationId() == firstVessel + 1,
                            "Wrong immediate or original identities on relay downlink");
                        announcements++;
                        if (variant == 2 && announcements == 1)
                            jam(frame);
                    }
                }
            }
            if (scenario == "shipBroadcast") {
                if (const auto announcement = dynamicPtrCast<const VdeTerResourceRequest>(message)) {
                    require(opportunity.function == VdeTerSlotFunction::RAC &&
                        announcement->getSourceId() == firstVessel && announcement->getOriginalSourceId() == firstVessel &&
                        announcement->getDestinationId() == controller && announcement->getOriginalDestinationId() == 0,
                        "A ship broadcast requires its original announcement on RAC");
                    broadcastRequests++;
                }
            }
            if (const auto grant = dynamicPtrCast<const VdeTerResourceAllocation>(message)) {
                grants[{grant->getDestinationId(), frame + grant->getFrameDelay()}] = grant->getTransmitChannel();
                if (fresh && grant->getDestinationId() == firstVessel)
                    ++freshGrants;
                if (downlink) {
                    require(opportunity.function == VdeTerSlotFunction::ASC, "Downlink grants require ASC");
                    downlinkGrantSlots[frame + grant->getFrameDelay()] = clock.slotAt(tx->getStartTime());
                    if (const auto announcement = dynamicPtrCast<const VdeTerResourceRequest>(messages.front())) {
                        announcements++;
                        const auto destination = scenario == "shoreBroadcast" ? 0 : firstVessel;
                        require(announcement->getSourceId() == controller && announcement->getOriginalSourceId() == controller &&
                            announcement->getDestinationId() == destination && announcement->getOriginalDestinationId() == destination &&
                            grant->getDestinationId() == destination,
                            "Initial announcement addresses disagree with the addressed downlink");
                    }
                }
            }
            if (const auto fragment = dynamicPtrCast<const VdeTerDataFragment>(message)) {
                lastDataEnd = tx->getEndTime();
                const auto relayed = scenario == "relay" && fragment->getSourceId() == controller;
                const auto key = std::make_pair(downlink || relayed ? fragment->getDestinationId() : fragment->getSourceId(), frame);
                require(opportunity.function == VdeTerSlotFunction::DC && grants.at(key) == opportunity.logicalChannel,
                    "Data was sent outside decoded frame and logical channel");
                if (scenario == "continuation" || scenario == "loss") {
                    const auto band = check_and_cast<const physicallayer::INarrowbandSignalAnalogModel *>(tx->getAnalogModel());
                    require(band->getCenterFrequency().get() == 157237500 && band->getBandwidth().get() == 100000,
                        "Wrong physical band for the controlled simplex grant");
                }
                const auto position = fragment->getFramePosition();
                const auto count = fragment->getFragmentCount();
                const auto entry = counts.try_emplace(key, count);
                require(count == entry.first->second &&
                    fragment->getMessageType() == (position == 1 ? 74 : position == count ? 76 : 75),
                    "Invalid frame-local fragment envelope");
                const auto length = fragment->getPayloadArraySize();
                const auto bytes = packet->peekDataAsBytes()->getBytes();
                // The Link ID precedes the 234-byte information block. Check
                // its size first so missing padding cannot pass an empty loop.
                if (scenario == "fragmentation") {
                    require(bytes.size() == 235 && bytes[0] == 17, "Wrong Link 17 fragment size or identifier");
                    // CRC-32/MPEG-2 over the information block including the
                    // transmitted checksum leaves a zero remainder.
                    uint32_t remainder = 0xffffffff;
                    for (size_t i = 1; i < bytes.size(); ++i) {
                        remainder ^= uint32_t(bytes[i]) << 24;
                        for (int bit = 0; bit < 8; ++bit)
                            remainder = (remainder << 1) ^ (remainder & 0x80000000 ? 0x04c11db7 : 0);
                    }
                    require(remainder == 0, "Invalid fragment CRC");
                }
                require(length <= fragmentCapacity && bytes[14] == (fragment->getMessageType() == 75 ?
                    position : fragment->getFragmentNumber()), "Wrong fragment wire fields");
                for (size_t i = 1 + 15 + length; i < bytes.size() - 4; i++)
                    require(bytes[i] == 81, "Wrong data padding");
                if (scenario == "fragmentation" && variant != 3) {
                    const size_t total = segmentHeader + initialLength;
                    const size_t expectedCount = (total + fragmentCapacity - 1) / fragmentCapacity;
                    const size_t expectedPosition = ordinals[key.first].size() + 1;
                    require(count == expectedCount && position == expectedPosition &&
                        length == std::min<size_t>(fragmentCapacity, total - (expectedPosition - 1) * fragmentCapacity),
                        "Incorrect capacity boundary, fragment position or terminal payload length");
                }
                if (fresh && fragment->getSourceId() == firstVessel)
                    require(fragment->getFragmentNumber() == freshFragments++, "Fresh continuation did not restart from ordinal zero");
                if (!recovered)
                    ordinals[key.first].push_back(fragment->getFragmentNumber());
                if (scenario == "relay" && !relayed && simTime() < SimTime(75))
                    lastInitialUplinkEnd = tx->getEndTime();
                if (scenario == "lifecycle" && !stopped && !stop->isScheduled())
                    scheduleAt(tx->getEndTime() + SimTime(1, SIMTIME_US), stop);
                if (scenario == "lifecycle" && stopped)
                    require(simTime() > SimTime(126), "A stopped session sent stale fragments");
                if (scenario == "fragmentation" && variant == 3 && fragment->getFragmentNumber() == 255 && !interferenceCount)
                    jam(frame);
                if (scenario == "downlink" && variant <= 1 && !interferenceCount &&
                    (variant == 0 ? position == 2 : position == count))
                    jam(frame);
                if (scenario == "shipBroadcast" && variant == 2 && !interferenceCount)
                    jam(frame);
                const bool lossRow = scenario == "loss" && (variant == 3 || variant == 6);
                if (lossRow || (scenario == "ack" && (variant == 2 || variant == 3 || variant >= 5))) {
                    auto& row = ackRows[frame];
                    require(position == row.size() + 1, "Nonconsecutive fragment position");
                    row.push_back(fragment->getFragmentNumber());
                }
                if (recovered || (scenario == "ack" && simTime() >= freshAckSubmissionTime())) {
                    // The fresh segment uses a different payload and length.
                    // A stale fragment with ordinal zero cannot qualify.
                    const auto ordinal = fragment->getFragmentNumber();
                    const auto expected = payload(700, 41);
                    require(ordinal == freshAckFragments.size() && ordinal < 4, "Stale or repeated burst in the fresh transfer");
                    const size_t headerLength = ordinal == 0 ? segmentHeader : 0;
                    const size_t payloadOffset = ordinal == 0 ? 0 : ordinal * fragmentCapacity - segmentHeader;
                    const auto expectedLength = std::min<size_t>(fragmentCapacity - headerLength, expected.size() - payloadOffset);
                    require(length == headerLength + expectedLength, "Wrong fresh fragment length");
                    for (size_t i = 0; i < expectedLength; ++i)
                        require(fragment->getPayload(headerLength + i) == expected[payloadOffset + i], "Stale payload in the fresh transfer");
                    freshAckFragments.push_back(ordinal);
                    if (recovered)
                        continue;
                }
                if (scenario == "ack" && variant == 6 && frame == lostFrame + 1 && position == 2 && interferenceCount == 1)
                    jam(frame);
                if (scenario == "ack" && (variant == 2 || variant >= 5) && !interferenceCount)
                    jam(frame);
                if (lossRow) {
                    if (fragment->getFragmentNumber() == 0 || (variant == 6 && fragment->getFragmentNumber() == 2 && frame == lostFrame))
                        inducedLossMasks[frame] |= 1u << (position - 1);
                }
                if (scenario == "loss" && ((variant == 4 && (lostFrame < 0 || frame == lostFrame)) ||
                    ((variant == 3 || variant == 6) && fragment->getFragmentNumber() == 0) ||
                    (variant == 6 && fragment->getFragmentNumber() == 2 && frame == lostFrame) ||
                    (variant < 3 && !interferenceCount && (variant == 0 ? position == 1 : variant == 1 ? position == count : position == 2))))
                    jam(frame);
                if (scenario == "loss" && variant == 5 && lostFrame < 0) {
                    lostFrame = frame;
                    scheduleAt(clock.atSlot(VdeTerSlot::toAbsoluteSlot(frame, opportunity.slot.tdmaChannel,
                        opportunity.slot.frameSlot + 1)), aisConflict);
                }
            }
            if (const auto ack = dynamicPtrCast<const VdeTerAcknowledgment>(message)) {
                require(opportunity.function == VdeTerSlotFunction::DSCH, "Data ACK was sent outside DSCH");
                const auto peer = (downlink || (scenario == "relay" && ack->getDestinationId() == controller)) ?
                    ack->getSourceId() : ack->getDestinationId();
                feedback[{peer, frame}] = ack->getNackMask(2);
                if (scenario == "ack" && variant >= 5 && peer == firstVessel)
                    oldestFeedback[frame] = ack->getNackMask(0);
                previousFeedback[{peer, frame}] = ack->getNackMask(1);
                feedbackSlot[{peer, frame}] = clock.slotAt(tx->getStartTime());
                if (exhaustRetries() && !recovered) {
                    if (!oldResponse) {
                        require(messages.size() == 2 && messages.back()->getMessageType() == 4 &&
                            ack->getNackMask(2) == 1, "Expected a renewal requesting fragment zero");
                        oldResponse = packet->peekDataAsBytes();
                    }
                    if (ack->getAdaptation() == 3) {
                        require(feedbackSlot.at({peer, lostFrame}) == VdeTerSlot::toAbsoluteSlot(lostFrame,
                            opportunity.slot.tdmaChannel, opportunity.slot.frameSlot), "Renewal DSCH changed before failure");
                        // Repeat the first renewal in the same DSCH position one frame after termination.
                        replayTime = clock.atSlot(VdeTerSlot::toAbsoluteSlot(frame + 1,
                            opportunity.slot.tdmaChannel, opportunity.slot.frameSlot));
                        scheduleAt(replayTime, action);
                    }
                }
                if (!recovered && scenario == "loss" && (variant == 3 || variant == 6)) {
                    for (int history = 0; history < 3; ++history)
                        require(ack->getNackMask(2 - history) == inducedLossMasks[frame - history],
                            "ACK/NACK mask does not represent the independently induced fragment losses");
                    if (ack->getAdaptation() != 3) {
                        const auto& row = ackRows.at(frame);
                        for (size_t position = 0; position < row.size(); ++position)
                            if (ack->getNackMask(2) & (1u << position))
                                require(++receiverRequests[row[position]] <= 3, "Receiver requested an ordinal more than three times");
                    }
                }
                if (scenario == "relay" && variant == 1 && feedback.size() == 1) {
                    for (auto block = frame + 1; block <= frame + 3; block++)
                        for (auto position = 9; position < VdeTerSlot::FRAME_SLOTS_PER_CHANNEL; position++)
                            blockedSlots.insert(VdeTerSlot::toAbsoluteSlot(block, 0, position));
                    scheduleAt(clock.atSlot(*blockedSlots.begin()), aisConflict);
                }
                if (scenario == "downlink" && (variant == 2 || variant == 3) && interferenceCount < variant - 1)
                    jam(frame);
                if (scenario == "ack") {
                    if (variant < 2 && !interferenceCount)
                        jam(frame);
                    if (lostFrame < 0)
                        lostFrame = frame;
                }
                if (scenario == "loss" && variant < 3 && frame == lostFrame)
                    require(messages.size() == 2 && dynamicPtrCast<const VdeTerResourceAllocation>(messages[1]),
                        "A selective retry requires a renewal in the same DSCH");
            }
        }
    }

    virtual void receiveSignal(cComponent *, simsignal_t, intval_t result, cObject *) override
    {
        relayOutcomes.emplace_back(static_cast<VdeServiceResult>(result), simTime());
    }

    virtual void finish() override
    {
        const auto& results = ships[0]->outcomes;
        if (scenario == "shortDirections") {
            const auto& outcomes = shore->outcomes;
            require(shore->received.empty() && outcomes.at(2).first == VDE_SUCCESS,
                "Shore did not complete its second request or accepted traffic for another vessel");
            if (variant == 0) {
                require(shortBursts.size() == 5 && outcomes.at(1).first == VDE_SUCCESS && results.at(1).first == VDE_SUCCESS,
                    "Controlled short data delivery or ACK count disagreed");
                ships[0]->verifyShortData({{controller, firstVessel, 13}, {controller, 0, 19}});
                ships[1]->verifyShortData({{firstVessel, firstVessel + 1, 17}, {controller, 0, 19}});
                require(shortBursts[0].type == 92 && shortBursts[0].destination == firstVessel &&
                    shortBursts[1].type == 13 && shortBursts[1].source == firstVessel && shortBursts[1].destination == controller &&
                    shortBursts[2].type == 92 && shortBursts[2].destination == firstVessel + 1 &&
                    shortBursts[3].type == 13 && shortBursts[3].source == firstVessel + 1 && shortBursts[3].destination == firstVessel &&
                    shortBursts[4].type == 93 && shortBursts[4].destination == 0,
                    "Short-data directions or ACK identities were wrong");
            }
            else {
                require(outcomes.at(1).first == VDE_NO_ACK && ships[1]->received.empty(), "Shore accepted a reply outside its own window");
                // The ACK is late, but the ship receives the original and all three retries.
                ships[0]->verifyShortData({{controller, firstVessel, 13}, {controller, firstVessel, 13},
                    {controller, firstVessel, 13}, {controller, firstVessel, 13}, {controller, firstVessel, 17}});
                for (unsigned attempt = 0; attempt < 4; ++attempt)
                    require(ships[0]->received[attempt]->getPayloadArraySize() == 13 &&
                        ships[0]->received[attempt]->getRetransmissionNumber() == attempt, "Wrong short data retry sequence");
                require(std::any_of(shortBursts.begin(), shortBursts.end(), [&](const ShortBurst& burst) {
                    return burst.type == 13 && burst.slot >= shortBursts.front().slot + 61 &&
                        clock.atSlot(burst.slot) < SimTime(60);
                }), "No actual late RAC acknowledgment was observed");
                const auto& reply = shortBursts.back();
                require(reply.type == 13 && shortBursts[shortBursts.size() - 2].type == 92 &&
                    reply.slot < shortBursts[shortBursts.size() - 2].slot + 61, "Fresh reply did not arrive within both SI windows");
            }
        }
        else if (scenario == "relay") {
            require(results.at(1).first == VDE_SUCCESS && shore->segments.empty() && ships[0]->segments.empty(),
                "The first hop failed or reached the wrong application");
            if (variant == 0) {
                require(announcements == 1 && relayRequests == 1 && feedback.size() == 2 && relayOutcomes.size() == 1 &&
                    relayOutcomes.front().first == VDE_SUCCESS, "The relay did not complete both independent exchanges");
                verifyDeliveryAt(ships[1], firstVessel + 1, firstVessel, initialLength, 17);
            }
            else {
                require(announcements == variant && relayRequests == 2 && relayOutcomes.size() == 2 && results.at(2).first == VDE_SUCCESS &&
                    relayOutcomes.front().first == (variant == 1 ? VDE_EXPIRED : VDE_NO_ACK) &&
                    relayOutcomes.back().first == VDE_SUCCESS && ships[1]->segments.size() == 1,
                    "The first buffered relay did not expire or the fresh relay could not complete");
                if (variant == 1)
                    require(relayOutcomes.front().second >= lastInitialUplinkEnd + SimTime(7200, SIMTIME_MS) &&
                        relayOutcomes.front().second < lastInitialUplinkEnd + SimTime(7201, SIMTIME_MS),
                        "A buffered relay expired outside the first reassembly timer");
                verifyDeliveryAt(ships[1], firstVessel + 1, firstVessel, 700, 41);
            }
        }
        else if (scenario == "shoreBroadcast" || scenario == "shipBroadcast") {
            const auto fromShore = scenario == "shoreBroadcast";
            const auto& outcomes = fromShore ? shore->outcomes : results;
            if (!fromShore && variant == 3) {
                require(outcomes.at(1).first == VDE_NO_ACCESS && outcomes.at(2).first == VDE_FRAME_TOO_LONG &&
                    grants.size() == 1 && counts.empty() && feedback.empty() && shore->segments.empty() && ships[1]->segments.empty(),
                    "Broadcast transmitted partial data after a known equipment exclusion");
                verifyDeliveryTotals();
                EV << "VDE-TER session observations passed\n";
                return;
            }
            require(outcomes.at(1).first == VDE_SUCCESS && outcomes.at(1).second >= lastDataEnd &&
                outcomes.at(2).first == VDE_FRAME_TOO_LONG && grants.size() == 1 && counts.size() == 1 &&
                feedback.empty() && counts.begin()->second == static_cast<int>((initialLength + segmentHeader + fragmentCapacity - 1) / fragmentCapacity),
                "Broadcast size, single-frame allocation, RF completion or absence of ACK disagreed with the profile");
            if (fromShore) {
                require(announcements == 1, "Shore did not announce the broadcast in the resource burst");
                verifyDeliveryAt(ships[0], 0, controller, initialLength, 17);
                verifyDeliveryAt(ships[1], 0, controller, initialLength, 17);
            }
            else {
                require(broadcastRequests == 1 && ships[0]->segments.empty(), "Ship broadcast request or loopback disagreed with the profile");
                if (variant == 0)
                    verifyDeliveryAt(ships[1], 0, firstVessel, initialLength, 17);
                else
                    require(ships[1]->segments.empty(), "Observer delivered with missing signaling or incomplete data");
                if (variant < 2)
                    verifyDeliveryAt(shore, 0, firstVessel, initialLength, 17);
                else
                    require(shore->segments.empty(), "Shore delivered incomplete broadcast");
            }
        }
        else if (scenario == "downlinkPriority") {
            const auto& outcomes = shore->outcomes;
            const auto rejected = std::make_pair(VDE_INVALID_DATA, SimTime(7));
            require(outcomes.size() == 6 && outcomes.at(6) == rejected && results.size() == 1 && results.at(1) == rejected,
                "Expedited broadcast and ship-originated expedited transfer must fail on submission");
            const auto order = variant ? std::array<unsigned, 5>{1, 3, 5, 2, 4} : std::array<unsigned, 5>{1, 2, 3, 4, 5};
            require(announcements == 5 && counts.size() == 5 && feedback.size() == 5 && ships[0]->segments.size() == 5,
                "Expected one grant, data frame, ACK and delivery for each valid request");
            auto previous = SimTime(7);
            for (size_t i = 0; i < order.size(); i++) {
                const auto id = order[i];
                const auto& [result, completed] = outcomes.at(id);
                require(result == VDE_SUCCESS && completed > previous, "Wrong downlink completion order");
                const auto& segment = ships[0]->segments[i];
                require(segment->getTransactionSequence() == i && segment->getPayloadArraySize() == id,
                    "Queue preference changed the active transfer or violated FIFO within a class");
                verifyDeliveryAt(ships[0], firstVessel, controller, id, id);
                previous = completed;
            }
        }
        else if (scenario == "downlink") {
            const auto& outcomes = shore->outcomes;
            require(!counts.empty(), "No downlink fragments observed");
            const auto frame = counts.begin()->first.second;
            const auto key = std::make_pair(firstVessel, frame);
            require(ships[1]->segments.empty(), "The other receiving vessel delivered an addressed segment");
            if (variant <= 2) {
                require(announcements == 1 && outcomes.at(1).first == VDE_SUCCESS, "Allocated downlink did not complete");
                verifyDeliveryAt(ships[0], firstVessel, controller, initialLength, 17);
                if (variant == 0)
                    require(feedback.at(key) == 2 && counts.count({firstVessel, frame + 1}) &&
                        downlinkGrantSlots.at(frame + 1) < feedbackSlot.at(key),
                        "Advance ASC renewal did not precede the selective DSCH ACK and next data frame");
                else {
                    const auto next = std::make_pair(firstVessel, frame + 2);
                    require(!counts.count({firstVessel, frame + 1}) && counts.count(next) &&
                        downlinkGrantSlots.at(next.second) > feedbackSlot.at(key) &&
                        feedback.at(key) == (variant == 1 ? 1u << (counts.at(key) - 1) : 0u) && feedback.at(next) == 0,
                        "Final-row retry did not wait for a later grant and acknowledgment");
                }
            }
            else {
                const simtime_t margin = getParentModule()->getSubmodule("shore")->getSubmodule("terMac")->par("maximumArrivalMargin");
                require(outcomes.at(1).first == VDE_NO_ACK &&
                    outcomes.at(1).second == clock.atSlot(VdeTerSlot::toAbsoluteSlot(frame + 3, 0, 0)) + margin &&
                    outcomes.at(2).first == VDE_SUCCESS && announcements == 2, "Unconfirmed downlink did not expire and release");
                verifyDeliveryAt(ships[0], firstVessel, controller, 700, 41);
                if (variant == 3)
                    verifyDeliveryAt(ships[0], firstVessel, controller, initialLength, 17);
                else
                    require(ships[0]->segments.size() == 1 && feedback.count(key) == 0, "A partial initial grant opened a receive association");
            }
        }
        else if (scenario == "continuation")
            verifyContinuation();
        else if (scenario == "fragmentation") {
            require(results.at(1).first == VDE_SUCCESS, "Allocated transfer did not complete");
            verifyDelivery(firstVessel, initialLength, 17);
            if (variant != 3) {
                const auto& wire = ordinals.at(firstVessel);
                require(wire.size() == (segmentHeader + initialLength + fragmentCapacity - 1) / fragmentCapacity,
                    "Unexpected additional or missing fragments at capacity boundary");
                for (size_t i = 0; i < wire.size(); ++i)
                    require(wire[i] == i, "Incorrect fragment ordinal at capacity boundary");
            }
            if (variant == 3) {
                require(results.at(2).first == VDE_FRAME_TOO_LONG, "Oversize segment was not rejected");
                const auto& wire = ordinals.at(firstVessel);
                const auto gap = std::find(wire.begin(), wire.end(), 255);
                require(gap != wire.end() && std::distance(gap, wire.end()) > 3 && gap[1] == 0 && gap[2] == 1 &&
                    std::find(gap + 1, wire.end(), 255) != wire.end(), "Missing ordinal 255 did not span the wire wrap");
            }
        }
        else if (scenario == "loss") {
            const auto key = std::make_pair(firstVessel, lostFrame);
            const auto& sent = ordinals.at(firstVessel);
            if (variant != 3 && variant != 6) {
                // 1,200 payload bytes plus four framing bytes need six fragments.
                std::vector<unsigned> expected{0, 1, 2, 3, 4, 5};
                if (variant == 5)
                    expected.erase(expected.begin() + 1); // AIS preempts this transmission.
                if (variant != 4)
                    expected.push_back(variant == 0 ? 0 : variant == 1 ? 5 : 1);
                require(sent == expected, "Wrong selective fragment sequence");
            }
            else {
                const std::vector<unsigned> missing = variant == 3 ? std::vector<unsigned>{0} : std::vector<unsigned>{0, 2};
                for (auto ordinal : sent)
                    if (std::find(missing.begin(), missing.end(), ordinal) == missing.end())
                        require((variant == 3 || ordinal < 6) && std::count(sent.begin(), sent.end(), ordinal) == 1,
                            "Unexpected or repeated fragment without a receiver request");
                for (auto ordinal : missing) {
                    const auto requested = receiverRequests.at(ordinal);
                    const auto transmitted = std::count(sent.begin(), sent.end(), ordinal);
                    if (transmitted != requested + 1 || (variant == 3 && requested != 3) ||
                        (variant == 6 && ordinal == 2 && requested != 1))
                        throw cRuntimeError("Ordinal %u transmitted %d times and requested %d times", ordinal, int(transmitted), requested);
                }
            }
            if (exhaustRetries()) {
                require(responseLoss->replayCount == 1 && freshRequests == 1 && results.size() == 2 &&
                    results.at(1).first == VDE_NO_ACK && results.at(1).second < replayTime &&
                    results.at(2).first == VDE_SUCCESS && results.at(2).second > freshAckSubmissionTime() &&
                    freshAckFragments.size() == 4, "Delayed renewal interfered with recovery after retry exhaustion");
                verifyDelivery(firstVessel, 700, 41);
            }
            else if (variant < 3 || variant == 5) {
                const auto bit = variant == 0 ? 1u : variant == 1 ? (1u << (counts.at(key) - 1)) : 2u;
                require(feedback.at(key) == bit && results.at(1).first == VDE_SUCCESS, "Selective retry did not recover");
                verifyDelivery(firstVessel, initialLength, 17);
            }
            else {
                require(results.at(1).first == VDE_NO_ACK && shore->segments.empty(), "Incomplete transfer was not discarded");
                if (variant == 4)
                    require(feedback.count(key) == 0 && counts.size() == 1, "An entirely lost row authorized another row");
            }
        }
        else if (scenario == "ack") {
            const simtime_t margin = getParentModule()->getSubmodule("ship", 0)->getSubmodule("terMac")->par("maximumArrivalMargin");
            const auto exact = clock.atSlot(VdeTerSlot::toAbsoluteSlot(lostFrame + 3, 0, 0)) + margin;
            require(results.at(2).first == VDE_SUCCESS, "A fresh request did not recover after the first transfer");
            require(freshAckFragments.size() == 4, "Missing fresh RF fragments after ACK loss");
            if (variant == 2 || variant >= 5) {
                const auto missingSecond = variant == 6 ? ackRows.at(lostFrame + 1).at(1) : 0;
                std::vector<unsigned> repeats;
                unsigned nextOrdinal = 0;
                const auto freshFrame = VdeTerSlot::fromAbsoluteSlot(clock.slotAt(freshAckSubmissionTime())).frame;
                for (const auto& [frame, row] : ackRows) {
                    if (frame >= freshFrame)
                        break;
                    for (auto ordinal : row) {
                        if (ordinal == nextOrdinal)
                            ++nextOrdinal;
                        else {
                            const auto feedbackFrame = lostFrame + (variant == 2 ? 1 : 2);
                            require(frame > feedbackFrame && (ordinal == 0 || (variant == 6 && ordinal == missingSecond)),
                                "Unexpected or premature fragment retry after ACK loss");
                            repeats.push_back(ordinal);
                        }
                    }
                }
                std::sort(repeats.begin(), repeats.end());
                require(nextOrdinal == (segmentHeader + initialLength + fragmentCapacity - 1) / fragmentCapacity &&
                    repeats == (variant == 6 ? std::vector<unsigned>{0, missingSecond} : std::vector<unsigned>{0}),
                    "Missing original data or selective retries after ACK loss");
            }
            if (variant == 2) {
                require(results.at(1).first == VDE_SUCCESS && previousFeedback.at({firstVessel, lostFrame + 1}) == 1,
                    "The next actual ACK did not recover position zero from the older row");
                verifyDelivery(firstVessel, initialLength, 17);
            }
            else if (variant >= 5) {
                // M.2092-2 A4-4.9.3. Strip only the ACK from two compound responses.
                const auto third = std::make_pair(firstVessel, lostFrame + 2);
                const unsigned secondMask = variant == 6 ? 2 : 0;
                require(responseLoss->pendingLosses() == 0 && interferenceCount == (variant == 6 ? 2 : 1) &&
                    feedback.at({firstVessel, lostFrame + 1}) == secondMask &&
                    feedback.at({firstVessel, lostFrame}) == 1 && previousFeedback.at({firstVessel, lostFrame + 1}) == 1,
                    "Unexpected consecutive losses or missing ACK suppression");
                require(oldestFeedback.at(lostFrame + 2) == 1 && previousFeedback.at(third) == secondMask && feedback.at(third) == 0,
                    "Losses did not advance through the three feedback masks");
                if (variant == 6) {
                    const auto missing = ackRows.at(lostFrame + 1).at(1);
                    unsigned copies = 0;
                    for (const auto& [frame, row] : ackRows)
                        for (auto number : row)
                            if (number == missing)
                                require(++copies == 1 || frame == lostFrame + 3, "Second loss retried outside the next grant");
                    require(copies == 2, "Expected exactly one retry of the second loss");
                }
                require(results.at(1).first == VDE_SUCCESS && shore->segments.size() == 2,
                    "Expected recovered and fresh segments only");
                verifyDelivery(firstVessel, initialLength, 17);
            }
            else if (variant == 4) {
                const auto deadline = clock.atSlot(feedbackSlot.at({firstVessel, lostFrame}) + 1) + margin;
                require(results.at(1).first == VDE_NO_ACK && results.at(1).second == deadline && counts.size() == 2 &&
                    shore->segments.size() == 1, "An ACK without its required grant did not terminate after DSCH");
            }
            else {
                require(results.at(1).first == VDE_NO_ACK && results.at(1).second == exact &&
                    counts.size() == (variant == 3 ? 4 : 2), "Missing ACK deadline or grant authorization was violated");
                if (variant == 3) {
                    require(responseLoss->pendingLosses() == 0 && ackRows.size() == 4, "Expected three missed ACKs and fresh data");
                    unsigned next = 0;
                    for (auto frame = lostFrame; frame < lostFrame + 3; ++frame) {
                        const auto& row = ackRows.at(frame);
                        require(row.size() == counts.at({firstVessel, frame}) && feedback.at({firstVessel, frame}) == 0,
                            "Missing data or feedback before the ACK deadline");
                        for (auto ordinal : row)
                            require(ordinal == next++, "Skipped or retried data while awaiting feedback");
                    }
                    require(ackRows.rbegin()->first >= lostFrame + 3 && ackRows.rbegin()->second.front() == 0,
                        "Fresh request did not restart numbering after timeout");
                }
                if (variant == 0)
                    verifyDelivery(firstVessel, initialLength, 17);
                else
                    require(shore->segments.size() == 1, "A truncated transfer reached the receiving application");
            }
            verifyDelivery(firstVessel, 700, 41);
        }
        else if (scenario == "concurrency") {
            require(results.at(1).first == VDE_SUCCESS && ships[1]->outcomes.at(1).first == VDE_SUCCESS,
                "Concurrent transfers did not complete");
            bool overlapped = false;
            for (const auto& entry : counts)
                if (entry.first.first == firstVessel && counts.count({firstVessel + 1, entry.first.second})) {
                    require(grants.at(entry.first) != grants.at({firstVessel + 1, entry.first.second}),
                        "Concurrent vessels share an exclusive lane");
                    overlapped = true;
                }
            require(overlapped, "Fixture did not exercise overlapping associations");
            verifyDelivery(firstVessel, initialLength, 17);
            verifyDelivery(firstVessel + 1, initialLength + 1, 23);
        }
        else if (scenario == "lifecycle") {
            require(stopped && results.count(1) == 0 && results.at(2).first == VDE_SUCCESS &&
                shore->segments.size() == 1, "Interrupted transfer survived shutdown or blocked fresh access");
            verifyDelivery(firstVessel, 700, 41);
        }
        verifyDeliveryTotals();
        EV << "VDE-TER session observations passed\n";
    }

  public:
    virtual ~VdeTerSessionProbe()
    {
        cancelAndDelete(action);
        cancelAndDelete(interference);
        cancelAndDelete(aisConflict);
        cancelAndDelete(stop);
        cancelAndDelete(restart);
    }
};

Define_Module(VdeTerSessionProbe);

} // namespace inet::vdes::test

#endif

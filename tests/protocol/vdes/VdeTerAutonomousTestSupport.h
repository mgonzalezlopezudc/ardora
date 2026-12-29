// SPDX-License-Identifier: LGPL-3.0-or-later

#ifndef __INET_VDETERAUTONOMOUSTESTSUPPORT_H
#define __INET_VDETERAUTONOMOUSTESTSUPPORT_H

#include <set>

#include "VdeTerShortTestSupport.h"
#include "ardora/linklayer/vdes/ter/VdeTerMessageSerializer.h"
#include "ardora/linklayer/vdes/ter/VdeTerResourceMessage_m.h"
#include "inet/physicallayer/wireless/common/analogmodel/scalar/ScalarTransmissionAnalogModel.h"

namespace inet::vdes::test {

class VdeTerModeControlChannel : public cIdealChannel
{
  private:
    bool changed = false;

  public:
    bool changedRenewal() const { return changed; }

    virtual Result processMessage(cMessage *message, const SendOptions&, simtime_t) override
    {
        Result result;
        if (changed)
            return result;
        auto packet = check_and_cast<Packet *>(message);
        const auto messages = decodeVdeTerFrames(*packet);
        if (messages.size() != 2 || messages.front()->getMessageType() != 13 || messages.back()->getMessageType() != 4)
            return result;
        const auto grant = dynamicPtrCast<const VdeTerResourceAllocation>(messages.back());
        if (!grant || grant->getLinkId() != 19)
            return result;
        auto replacement = staticPtrCast<VdeTerResourceAllocation>(grant->dupShared());
        replacement->setLinkId(17);
        const auto block = encodeVdeTerFrames(17, {messages.front(), replacement});
        packet->eraseAtFront(packet->getDataLength());
        packet->insertAtFront(block);
        changed = true;
        return result;
    }
};

Define_Channel(VdeTerModeControlChannel);

// Control the receiver's measured mean carrier SNIR after successful PHY
// decoding to exercise CQI calculation below the PHY reception threshold.
class VdeTerCqiObservationChannel : public cIdealChannel
{
  public:
    std::array<double, 3> ratios{};
    int observations = 0;

    virtual Result processMessage(cMessage *message, const SendOptions&, simtime_t) override
    {
        auto packet = check_and_cast<Packet *>(message);
        const auto frames = decodeVdeTerFrames(*packet);
        if (!frames.empty() && dynamicPtrCast<const VdeTerDataFragment>(frames.front())) {
            auto tag = packet->addTagIfAbsent<SnirInd>();
            const auto ratio = ratios.at(observations);
            tag->setAverageSnir(ratio);
            tag->setMinimumSnir(ratio);
            ++observations;
        }
        return Result();
    }
};

Define_Channel(VdeTerCqiObservationChannel);

struct ReuseDrawTime {
    simtime_t time;
    unsigned long draws = 0;
    int forcedRank = -1;
    simtime_t firstTime;
    uint32_t firstRank = 0;
    uint32_t firstRange = 0;
    uint32_t range = 0;
    uint32_t rank = 0;
};

class VdeTerAutonomousProbe : public cSimpleModule, public cListener
{
  private:
    static constexpr uint32_t controller = 244000001;
    static constexpr uint32_t first = 244001001;
    static constexpr uint32_t second = 244001002;
    static constexpr uint32_t third = 244001003;
    static constexpr uint32_t absent = 244001999;

    struct Grant
    {
        int lane;
        int64_t frame;
        int channel;
        bool upper;
    };

    VdesSlotClock clock{VdeTerBulletin::EPOCH};
    std::array<VdeTerSocketProbe *, 3> apps{};
    std::array<VdeTerMac *, 3> macs{};
    cMessage *action = nullptr;
    cMessage *script = nullptr;
    cMessage *check = nullptr;
    bool observedSearch = false;
    cMessage *bandProbe = nullptr;
    cMessage *reducePower = nullptr;
    cMessage *aisPriority = nullptr;
    int64_t aisPrioritySlot = -1;
    bool priorityAisObserved = false;
    std::string scenario;
    int step = 0;
    int variant = 0;
    int announcements = 0;
    int requests = 0;
    int dataAcks = 0;
    int shortAcks = 0;
    std::vector<simtime_t> announcementEnds;
    std::vector<simtime_t> replyEnds;
    int dataFragments = 0;
    int lowerFragments = 0;
    int wrongBandAcks = 0;
    int bandProbeStep = 0;
    bool oldBandAttempted = false;
    std::set<std::string> switchDecoded;
    bool sawReusedDc = false;
    // Distinct payload lengths identify the six broadcasts on air and at each receiver.
    std::map<size_t, uint64_t> reuseRequests;
    bool receivedShoreBooking = false;
    bool lastSlotChecked = false;
    bool lastSlotBlocked = false;
    unsigned long lastDrawCount = 0;
    std::map<size_t, simtime_t> reuseEnds;
    bool sawAisRf = false;
    bool sawAsmRf = false;
    bool sawDuplexBoard = false;
    bool sawBandOverlap = false;
    bool scriptedWrongBand = false;
    int duplexDownlinkFragments = 0;
    int duplexUplinkAcks = 0;
    int duplexDownlinkAcks = 0;
    simtime_t validShortAckEnd = SIMTIME_ZERO;
    simtime_t wrongShortAckEnd = SIMTIME_ZERO;
    simtime_t upperBurstEnd;
    int64_t lostFrame = -1;
    simtime_t renewalEnd;
    bool sawRenewalInterference = false;
    VdeTerModeControlChannel *modeControlChannel = nullptr;
    std::map<int64_t, uint8_t> adaptiveGrants;
    std::map<int64_t, uint8_t> adaptiveData;
    std::map<int64_t, uint8_t> adaptiveReplies;
    std::map<int64_t, uint8_t> adaptiveQuality;
    std::map<int64_t, uint8_t> recommendations;
    std::map<int64_t, int> adaptiveNacks;
    VdeTerCqiObservationChannel *cqiChannel = nullptr;
    std::map<unsigned, size_t> adaptiveOffsets;
    size_t adaptivePayloadOffset = 0;
    int resegmentedModes = 0;
    int precedingMode = 0;
    size_t mode17Bytes = 0;
    size_t mode19Bytes = 0;
    std::optional<Grant> firstGrant;
    std::map<std::pair<uint32_t, int64_t>, Grant> grants;
    std::map<uint32_t, std::vector<int64_t>> shortFrames;

    static std::vector<uint8_t> payload(size_t size)
    {
        std::vector<uint8_t> bytes(size);
        for (size_t i = 0; i < bytes.size(); i++)
            bytes[i] = (i * 197 + i / 251) % 256;
        return bytes;
    }

    void submit(size_t app, uint32_t destination, size_t length)
    {
        apps[app]->submitSegment(destination, payload(length));
    }

    void verify(const std::vector<Ptr<const VdeTerSegmentData>>& segments, uint32_t source, uint32_t destination, size_t length) const
    {
        require(segments.size() == 1, "Segment was not delivered exactly once");
        const auto& segment = segments.front();
        const auto expected = payload(length);
        require(segment->getSourceId() == source && segment->getDestinationId() == destination &&
            segment->getPayloadArraySize() == length, "Autonomous segment identities or length changed");
        for (size_t i = 0; i < expected.size(); i++)
            require(segment->getPayload(i) == expected[i], "Autonomous segment changed bytes");
    }

    bool singleReuseRequest() const
    {
        return getParentModule()->par("singleReuseRequest").boolValue();
    }

    void verifyReuseSelection(int64_t slot) const
    {
        const auto trace = dynamic_cast<const ReuseDrawTime *>(macs[2]->getRNG(0));
        const auto activation = VdeTerSlot::toAbsoluteSlot(firstGrant->frame, 0, 0);
        const auto expectedRank = getParentModule()->par("reuseRank").intValue();
        require(trace && trace->firstTime == clock.atSlot(activation) && trace->firstRange == 69 &&
            trace->firstRank == (expectedRank < 0 ? 37u : unsigned(expectedRank)),
            "Reuse did not draw from the expected set at frame activation");

        // M.2092-2 Figure 28. Only current-frame data slots may augment
        // the ordinary RAC slots in the 235-slot interval. The ordering
        // and omission of offsets 1, 7 and 13 are seed-zero observations.
        std::vector<int> offsets;
        for (int offset = 0; offset < 235; ++offset) {
            const int lane = offset % 6;
            const int hexslot = offset % 90 / 6;
            if (lane == 0) {
                if (hexslot >= 3 && hexslot % 2 == 1)
                    offsets.push_back(offset);
            }
            else if (offset < 84 && lane != firstGrant->lane && !(lane == 1 && hexslot < 3))
                offsets.push_back(offset);
        }
        const auto expectedLane = getParentModule()->par("reuseGrantLane").intValue();
        require(firstGrant->upper && firstGrant->lane == expectedLane && offsets.size() == trace->firstRange,
            "Unexpected upper-leg assignment or candidate count");
        const int offset = offsets.at(trace->firstRank);
        if (offset == 234)
            require(lastSlotChecked && trace->draws == (lastSlotBlocked ? 2 : 1),
                "Last-candidate draw count disagrees with the AIS reservation");
        if (trace->draws == 1) {
            if (slot != activation + offset)
                throw cRuntimeError("Reuse rank %u selected offset %lld instead of %d",
                    trace->firstRank, (long long)(slot - activation), offset);
            if (offset == 234)
                EV_INFO << "Last RAC candidate transmitted without retry\n";
        }
        else {
            require(offset == 234 && trace->draws == 2 && trace->time == clock.atSlot(activation + 235) &&
                trace->range == 35 && trace->rank == 12 && slot == activation + 251,
                "Unexpected last-candidate retry or radio slot");
            EV_INFO << "Last RAC candidate retried at offset 235\n";
        }
    }

    void verifyReuseData(const VdeTerShortData& data) const
    {
        require(data.getMessageType() == 93 && data.getSourceId() == third && data.getDestinationId() == 0 &&
            reuseRequests.count(data.getPayloadArraySize()), "Unexpected short-data broadcast during reuse");
        for (size_t i = 0; i < data.getPayloadArraySize(); ++i)
            require(data.getPayload(i) == 0x7d, "Reuse broadcast changed payload bytes");
    }

    void verifyReuseRecipient(const VdeTerSocketProbe *recipient, bool expected) const
    {
        require(recipient->received.size() == (expected ? reuseRequests.size() : 0), "Wrong number of reuse broadcasts at receiver");
        std::set<size_t> seen;
        for (const auto& data : recipient->received) {
            verifyReuseData(*data);
            require(seen.insert(data->getPayloadArraySize()).second, "Duplicate reuse broadcast at receiver");
        }
    }

    void verifyReuse() const
    {
        const auto& results = apps[2]->outcomes;
        const size_t count = singleReuseRequest() ? 1 : 6;
        require(reuseRequests.size() == count && reuseEnds.size() == count && results.size() == count,
            "Missing short-data transmissions during reuse");
        if (!singleReuseRequest())
            require(sawReusedDc == macs[2]->par("reuseFreeDataForRac").boolValue(), "Unexpected free DC reuse");
        for (const auto& [length, id] : reuseRequests) {
            const auto& result = results.at(id);
            if (result.first != VDE_SUCCESS || result.second != reuseEnds.at(length))
                throw cRuntimeError("Reuse request %llu did not succeed at its RF end", (unsigned long long)id);
        }
        verifyReuseRecipient(apps[0], variant == 0);
        verifyReuseRecipient(apps[1], variant == 0);
        if (getParentModule()->par("boundaryReuse").boolValue() && variant == 0)
            require(observedSearch, "Missing RAC search at activation");
        verifyReuseRecipient(apps[2], false);
        if (variant == 1)
            verifyReuseRecipient(check_and_cast<const VdeTerSocketProbe *>(
                getParentModule()->getSubmodule("shore")->getSubmodule("terApp")), true);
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
        for (size_t i = 0; i < apps.size(); i++) {
            auto node = network->getSubmodule("ship", i);
            apps[i] = check_and_cast<VdeTerSocketProbe *>(node->getSubmodule("terApp"));
            macs[i] = check_and_cast<VdeTerMac *>(node->getSubmodule("terMac"));
        }
        network->getSubmodule("radioMedium")->subscribe(IRadioMedium::signalAddedSignal, this);
        if (scenario == "reuse" && network->par("boundaryReuse").boolValue() && variant == 0)
            macs[2]->subscribe("racCandidateSearchStarted", this);
        if (scenario == "reuse" && singleReuseRequest() && network->par("reuseRank").intValue() == 68)
            network->getSubmodule("ship", 2)->subscribe("reportReceived", this);
        action = new cMessage("Autonomous service request");
        script = new cMessage("Scripted autonomous-band condition");
        check = new cMessage("Check decoded grant observations");
        bandProbe = new cMessage("Check radio switch with in-flight arrivals");
        reducePower = new cMessage("Reduce mode 19 link quality before its first frame");
        aisPriority = new cMessage("AIS report at assigned duplex DC");
        if (scenario == "cqi") {
            auto source = network->getSubmodule("shore")->getSubmodule("terRadio")->gate("receiveOut", 2);
            auto destination = source->getNextGate();
            source->disconnect();
            cqiChannel = check_and_cast<VdeTerCqiObservationChannel *>(cChannelType::get("VdeTerCqiObservation")->create("cqiObservation"));
            const std::array<double, 8> symbolSinr{-10.25, -10.0, -9.75, -9.5, 53.5, 53.75, 54, 10.25};
            // A2-1.2.8 and Table 8: carrier SNIR = symbol SINR * Rs / BW.
            // In the mixed case the per-fragment CQIs are 40, 60 and 140.
            // Their mean differs from every individual value and from
            // quantizing the arithmetic mean of the three linear ratios.
            const std::array<double, 3> mixed{0, 5, 25};
            for (size_t i = 0; i < mixed.size(); ++i) {
                const auto db = variant == 8 ? mixed[i] : symbolSinr.at(variant);
                cqiChannel->ratios[i] = std::pow(10.0, db / 10) * 76800.0 / 100000.0;
            }
            source->connectTo(destination, cqiChannel);
        }
        if (scenario == "adaptive" && variant == 2) {
            auto source = network->getSubmodule("ship", 0)->getSubmodule("terRadio")->gate("receiveOut", 2);
            auto destination = source->getNextGate();
            source->disconnect();
            modeControlChannel = check_and_cast<VdeTerModeControlChannel *>(cChannelType::get("VdeTerModeControlLoss")->create("inconsistentRenewal"));
            source->connectTo(destination, modeControlChannel);
        }
        if (scenario == "transition" && variant == 1) {
            macs[0]->gate("decodedOut")->connectTo(gate("decodedIn"));
            macs[0]->gate("radioIn", 0)->getPathStartGate()->getOwnerModule()->subscribe("receptionStateChanged", this);
            scheduleAt(SimTime(60) - SimTime(10, SIMTIME_MS), bandProbe);
        }
        else if (scenario == "modeError") {
            macs[0]->gate("decodedOut")->connectTo(gate("decodedIn"));
            scheduleAt(SimTime(6), bandProbe);
        }
        else
            scheduleAt(scenario == "transition" ? SimTime(35) : SimTime(5), action);
    }

    virtual void handleMessage(cMessage *message) override
    {
        if (message->arrivedOn("decodedIn")) {
            switchDecoded.insert(message->getName());
            delete message;
            return;
        }
        if (message == aisPriority) {
            auto report = makeShared<ais::AisClassAPositionReport>();
            report->setMmsi(first);
            report->setLatitude(31200000);
            report->setLongitude(2700000);
            auto node = getParentModule()->getSubmodule("ship", 0);
            sendDirect(new Packet("Competing AIS on assigned DC", report), node->getSubmodule("aisMac")->gate("scriptedIn"));
            return;
        }
        if (message == reducePower) {
            macs[0]->par("transmitPower").setDoubleValue(1.19e-7);
            return;
        }
        if (message == bandProbe) {
            const auto next = bandProbeStep++;
            if (scenario == "modeError") {
                auto ack = makeShared<VdeTerAcknowledgment>();
                ack->setSourceId(controller);
                ack->setDestinationId(first);
                const std::array<const char *, 3> names{"Low-SNIR mode 19", "High-SNIR mode 19", "Low-SNIR mode 17"};
                const auto mode = next == 2 ? 17 : 19;
                auto packet = new Packet(names[next], encodeVdeTerFrame(mode, ack));
                packet->addTag<PacketProtocolTag>()->setProtocol(&vdeTerProtocol);
                const auto band = packet->addTag<SignalBandReq>();
                band->setCenterFrequency(getVdeTerDataFrequency(VdeTerLeg::LOWER));
                band->setBandwidth(Hz(100000));
                // The second scripted radio is at shore, 200 m from the receiving ship.
                packet->addTag<SignalPowerReq>()->setPower(W(next == 1 ? 1.75e-7 : 8.76e-8));
                send(packet, "scriptedOut", 1);
                if (next < 2)
                    scheduleAt(simTime() + SimTime(1), bandProbe);
                return;
            }
            Ptr<const VdeTerMessage> content;
            if (next == 2) {
                auto start = makeShared<VdeTerTbbStart>();
                start->setSourceId(controller);
                start->setFragmentCount(4);
                start->setPayloadArraySize(1);
                start->setChunkLength(B(VdeTerMessageSerializer::TBB_START_HEADER_BYTES + 1));
                content = start;
            }
            else {
                auto data = makeShared<VdeTerShortData>();
                data->setSourceId(absent);
                content = data;
            }
            const std::array<const char *, 3> names{"Old-band in-progress burst", "New-band in-flight burst", "BBSC after switching"};
            const auto mode = next == 2 ? 11 : 17;
            auto packet = new Packet(names[next], encodeVdeTerFrame(mode, content));
            packet->addTag<PacketProtocolTag>()->setProtocol(&vdeTerProtocol);
            const auto band = packet->addTag<SignalBandReq>();
            band->setCenterFrequency(next == 2 ? getVdeTerBbscFrequency(VdeTerLeg::UPPER) :
                getVdeTerDataFrequency(next == 0 ? VdeTerLeg::LOWER : VdeTerLeg::UPPER));
            band->setBandwidth(next == 2 ? Hz(25000) : Hz(100000));
            packet->addTag<SignalPowerReq>()->setPower(W(50));
            send(packet, "scriptedOut", next == 1 ? 1 : 0);
            if (next < 2)
                scheduleAt(next == 0 ? SimTime(60) - SimTime(500, SIMTIME_NS) : SimTime(60160, SIMTIME_MS), bandProbe);
            return;
        }
        if (message == script) {
            Ptr<const VdeTerMessage> content;
            if (scenario == "short") {
                auto ack = makeShared<VdeTerAcknowledgment>();
                ack->setSourceId(absent);
                ack->setDestinationId(first);
                content = ack;
            }
            else if (scenario == "duplex") {
                if (variant == 1) {
                    auto ack = makeShared<VdeTerAcknowledgment>();
                    ack->setSourceId(first);
                    ack->setDestinationId(controller);
                    content = ack;
                }
                else {
                    auto data = makeShared<VdeTerShortData>();
                    data->setSourceId(controller);
                    data->setDestinationId(second);
                    content = data;
                }
            }
            else {
                auto interferer = makeShared<VdeTerShortData>();
                interferer->setSourceId(absent);
                content = interferer;
            }
            auto packet = new Packet("Scripted autonomous fixture RF", encodeVdeTerFrame(17, content));
            packet->addTag<PacketProtocolTag>()->setProtocol(&vdeTerProtocol);
            const auto band = packet->addTag<SignalBandReq>();
            const auto lower = scenario == "short" || scenario == "adaptive" || (scenario == "duplex" && variant == 2);
            band->setCenterFrequency(getVdeTerDataFrequency(lower ? VdeTerLeg::LOWER : VdeTerLeg::UPPER));
            band->setBandwidth(Hz(100000));
            packet->addTag<SignalPowerReq>()->setPower(W(50));
            send(packet, "scriptedOut", scenario == "adaptive" && variant == 1 ? 1 : 0);
            return;
        }
        if (message == check) {
            const auto& grant = *firstGrant;
            if (singleReuseRequest() && getParentModule()->par("reuseRank").intValue() == 68) {
                auto station = check_and_cast<ais::AisMac *>(getParentModule()->getSubmodule("ship", 2)->getSubmodule("aisMac"));
                const auto slot = VdeTerSlot::toAbsoluteSlot(grant.frame, 0, 0) + 234;
                const auto start = clock.atSlot(slot);
                const auto state = station->getEquipmentSlotState(0, start, clock.atSlot(slot + 1));
                if (!reuseRequests.empty()) {
                    const double shoreX = getParentModule()->getSubmodule("shore")->getSubmodule("mobility")->par("initialX").doubleValueInUnit("m");
                    lastSlotBlocked = std::abs(shoreX - 400) <= 120 * 1852;
                    require(receivedShoreBooking, "Missing AIS 1 reservation of the last candidate");
                    require(station->hasNearbyEquipmentBase(244000001) == lastSlotBlocked &&
                        state == (lastSlotBlocked ? ais::AisMac::EquipmentSlotState::UNAVAILABLE : ais::AisMac::EquipmentSlotState::AVAILABLE),
                        "Shore proximity or AIS 1 reservation changed before the final candidate");
                    lastSlotChecked = true;
                    return;
                }
                require(state == ais::AisMac::EquipmentSlotState::FREE, "Last candidate already blocked before selection");
                scheduleAt(start - SimTime::fromRaw(1), check);
            }
            require(!macs[2]->observesUplinkAssignment(grant.channel, grant.frame - 1) &&
                macs[2]->observesUplinkAssignment(grant.channel, grant.frame) &&
                macs[2]->observesUplinkAssignment(grant.channel, grant.frame + 2) &&
                !macs[2]->observesUplinkAssignment(grant.channel, grant.frame + 3),
                "A third vessel did not observe the grant's pending and held intervals");
            if (getParentModule()->par("boundaryReuse").boolValue() && variant == 0) {
                auto trace = dynamic_cast<ReuseDrawTime *>(macs[2]->getRNG(0));
                require(trace && trace->draws == 0, "A reuse draw preceded the request");
                require(simTime() + SimTime::fromRaw(1) == clock.atSlot(VdeTerSlot::toAbsoluteSlot(grant.frame, 0, 0)),
                    "Reuse request missed the final tick before activation");
                trace->forcedRank = getParentModule()->par("reuseRank").intValue();
            }
            for (size_t length = 7; length <= (singleReuseRequest() ? 7 : 12); ++length)
                reuseRequests.emplace(length, apps[2]->submit(0, length, false));
            if (getParentModule()->par("boundaryReuse").boolValue() && variant == 0)
                require(dynamic_cast<ReuseDrawTime *>(macs[2]->getRNG(0))->draws == 0,
                    "Submission itself drew a candidate before activation");
            return;
        }
        if (scenario == "cqi")
            submit(0, controller, 500);
        else if (scenario == "adaptive") {
            if (step++ == 0) {
                if (variant == 4) {
                    auto shoreApp = check_and_cast<VdeTerSocketProbe *>(getParentModule()->getSubmodule("shore")->getSubmodule("terApp"));
                    shoreApp->submitSegment(second, payload(16000));
                }
                else {
                    submit(0, controller, variant == 5 ? 50000 : 16000);
                    if (variant == 1 || variant == 2)
                        scheduleAt(SimTime(75), action);
                }
            }
            else
                submit(0, controller, 500);
        }
        else if (scenario == "duplex") {
            auto shoreApp = check_and_cast<VdeTerSocketProbe *>(getParentModule()->getSubmodule("shore")->getSubmodule("terApp"));
            if (variant == 3) {
                // More acknowledged requests than the six ASC slots of a
                // frame. This profile continues to queue them on ASC.
                for (int length = 11; length <= 17; ++length)
                    shoreApp->submit(first, length, true);
                return;
            }
            if (step == 0) {
                const auto board = macs[0]->getActiveBoard();
                sawDuplexBoard = board != nullptr && board->value.duplex && board->value.encode().size() == 145 &&
                    board->value.encode().at(7) == 2;
                submit(0, controller, 5000);
                scheduleAt(SimTime(36), action);
            }
            else if (step == 1) {
                shoreApp->submitSegment(second, payload(4900));
                scheduleAt(SimTime(62), action);
            }
            else if (step == 2) {
                shoreApp->submit(first, 17, true);
                scheduleAt(SimTime(85), action);
            }
            else
                apps[0]->submit(second, 19, true);
            step++;
        }
        else if (scenario == "broadcast") {
            submit(0, 0, 500);
            submit(0, 0, 3007);
        }
        else if (scenario == "freeLanes") {
            submit(0, second, 100 + step);
            ++step;
            if (!variant && step < 30)
                scheduleAt(simTime() + SimTime(15), action);
        }
        else if (scenario == "addressed" || scenario == "reuse")
            submit(0, scenario == "reuse" && variant == 1 ? controller : second, 5000);
        else if (scenario == "short") {
            if (variant == 0) {
                apps[0]->submit(second, 17, true);
                apps[0]->submit(second, 19, true);
            }
            else
                apps[0]->submit(absent, 17, true);
        }
        else if (step++ == 0) {
            submit(0, controller, 40000);
            scheduleAt(SimTime(67), action);
        }
        else
            submit(0, second, 500);
    }

    virtual void receiveSignal(cComponent *, simsignal_t signal, cObject *value, cObject *) override
    {
        Enter_Method_Silent();
        if (signal == registerSignal("reportReceived")) {
            const auto packet = check_and_cast<const Packet *>(value);
            const auto report = dynamicPtrCast<const ais::AisDataLinkManagement>(packet->peekAtFront<ais::AisMessage>());
            if (report && report->getMmsi() == 244000001 && packet->getTag<SignalBandInd>()->getCenterFrequency() == Hz(161975000)) {
                // Message 20. The declaration at slot 379 books slot
                // 504 by its second offset, after the first RAC draw.
                const auto sent = std::llround(packet->getTag<SignalTimeInd>()->getStartTime().dbl() * 37.5);
                for (size_t i = 0; i < report->getReservationsArraySize(); ++i) {
                    const auto& booking = report->getReservations(i);
                    if (sent == 379 && booking.offset == 125 && booking.slotCount == 1 && booking.timeoutMinutes == 1)
                        receivedShoreBooking = true;
                }
            }
            return;
        }
        const auto tx = check_and_cast<const ITransmission *>(value);
        const auto packet = tx->getPacket();
        if (strcmp(packet->getName(), "AIS VHF burst") == 0) {
            sawAisRf = true;
            if (scenario == "duplex" && variant == 2 && clock.slotAt(tx->getStartTime()) == aisPrioritySlot) {
                const auto report = dynamicPtrCast<const ais::AisClassAPositionReport>(ais::decodeAisFrame(*packet));
                priorityAisObserved |= report && report->getMmsi() == first;
            }
        }
        if (strstr(packet->getName(), "ASM broadcast") != nullptr)
            sawAsmRf = true;
        if ((scenario == "transition" && variant == 1) || scenario == "modeError")
            return;
        const auto messages = decodeVdeTerFrames(*packet);
        if (messages.empty() || (messages.front()->getMessageType() >= 20 && messages.front()->getMessageType() <= 22))
            return;
        const auto analog = check_and_cast<const ScalarTransmissionAnalogModel *>(tx->getAnalogModel());
        const auto upper = analog->getCenterFrequency() == getVdeTerDataFrequency(VdeTerLeg::UPPER);
        const auto slot = clock.slotAt(tx->getStartTime());
        const auto duplex = scenario == "duplex";
        const auto opportunity = getVdeTerOpportunity(upper ? VdeTerMap::DEFAULT_UPPER :
            duplex ? VdeTerMap::DEFAULT_LOWER : VdeTerMap::CONTROLLED_SIMPLEX, slot);
        const auto frame = opportunity.slot.frame;
        if (scenario == "adaptive" || scenario == "cqi") {
            require(!upper, "An adaptive data burst left the selected simplex band");
            const auto mode = packet->peekAtFront<BytesChunk>(B(1))->getByte(0);
            const auto current = adaptiveData.size();
            for (const auto& message : messages) {
                if (scenario == "adaptive" && variant == 1 && message->getMessageType() == 93 && message->getSourceId() == absent)
                    sawRenewalInterference |= frame == lostFrame && tx->getStartTime() < renewalEnd &&
                        analog->getCenterFrequency() == getVdeTerDataFrequency(VdeTerLeg::LOWER);
                if (const auto grant = dynamicPtrCast<const VdeTerResourceAllocation>(message))
                    adaptiveGrants[frame + grant->getFrameDelay()] = grant->getLinkId();
                if (const auto fragment = dynamicPtrCast<const VdeTerDataFragment>(message)) {
                    require(opportunity.function == VdeTerSlotFunction::DC && adaptiveGrants.at(frame) == mode,
                        "A switched fragment missed its grant or active frame");
                    adaptiveData[frame] = mode;
                    if (scenario == "adaptive" && variant != 1 && variant != 2) {
                        const auto expected = payload(variant == 5 ? 50000 : 16000);
                        const auto ordinal = fragment->getFragmentNumber();
                        const auto entry = adaptiveOffsets.emplace(ordinal, adaptivePayloadOffset);
                        const auto offset = entry.first->second;
                        if (entry.second) {
                            if (precedingMode && precedingMode != mode)
                                ++resegmentedModes;
                            precedingMode = mode;
                            adaptivePayloadOffset += fragment->getPayloadArraySize();
                        }
                        else
                            require(precedingMode == mode, "Adaptation restarted at a previously confirmed fragment ordinal");
                        for (size_t i = 0; i < fragment->getPayloadArraySize(); ++i)
                            if (offset + i >= 4)
                                require(fragment->getPayload(i) == expected.at(offset + i - 4), "Refragmented bytes did not begin at the first unconfirmed offset");
                    }
                    if (mode == 17)
                        mode17Bytes = std::max(mode17Bytes, fragment->getPayloadArraySize());
                    else
                        mode19Bytes = std::max(mode19Bytes, fragment->getPayloadArraySize());
                    if (scenario == "adaptive" && variant == 3 && current == 0 && lostFrame == -1) {
                        lostFrame = frame;
                        scheduleAt(simTime() + SimTime::fromRaw(1), script);
                    }
                }
                if (const auto ack = dynamicPtrCast<const VdeTerAcknowledgment>(message)) {
                    require(opportunity.function == VdeTerSlotFunction::DSCH && adaptiveData.at(frame) == mode,
                        "An adaptive acknowledgment used the wrong response mode");
                    adaptiveReplies[frame] = mode;
                    adaptiveQuality[frame] = ack->getChannelQuality();
                    recommendations[frame] = ack->getAdaptation();
                    adaptiveNacks[frame] = ack->getNackMask(0) | ack->getNackMask(1) | ack->getNackMask(2);
                    // Table 38 permits a Link ID change only with no missing fragments.
                    if (ack->getAdaptation() == 1 || ack->getAdaptation() == 2)
                        require(adaptiveNacks.at(frame) == 0, "Mode change requested with unresolved fragments");
                    if (scenario == "adaptive" && variant == 1 && lostFrame == -1 && ack->getAdaptation() == 1) {
                        lostFrame = frame;
                        renewalEnd = tx->getEndTime();
                        scheduleAt(simTime() + SimTime::fromRaw(1), script);
                    }
                    if (scenario == "adaptive" && variant == 5 && ack->getAdaptation() == 1)
                        scheduleAt(clock.atSlot(VdeTerSlot::toAbsoluteSlot(frame + 1, 0, 0)), reducePower);
                }
            }
            return;
        }
        if (!upper && scenario == "short") {
            require(messages.front()->getMessageType() == 13 && messages.front()->getSourceId() == absent,
                "An autonomous endpoint used the lower band");
            wrongBandAcks++;
            return;
        }
        if (!upper && !duplex && !(scenario == "reuse" && variant == 1))
            require(scenario == "transition" && simTime() < SimTime(60), "Controlled RF survived the band transition");
        const auto signaling = opportunity.function == VdeTerSlotFunction::RAC || opportunity.function == VdeTerSlotFunction::DC;
        if (duplex && strcmp(packet->getName(), "Scripted autonomous fixture RF") == 0) {
            if (upper) {
                require(messages.size() == 1 && messages.front()->getMessageType() == 13 &&
                    messages.front()->getSourceId() == first &&
                    staticPtrCast<const VdeTerAcknowledgment>(messages.front())->getDestinationId() == controller,
                    "Wrong-leg control did not carry the matching ACK");
                wrongShortAckEnd = tx->getEndTime();
                wrongBandAcks++;
            }
            else
                sawBandOverlap = tx->getStartTime() < upperBurstEnd;
            return;
        }
        for (const auto& message : messages) {
            if (const auto request = dynamicPtrCast<const VdeTerResourceRequest>(message)) {
                if (duplex && request->getSourceId() == controller)
                    require(upper && opportunity.function == VdeTerSlotFunction::ASC &&
                        messages.size() == 2 && messages[1]->getMessageType() == 4, "Shore announcement must use the upper ASC");
                else
                    require(signaling && (!duplex || !upper), "Resource request did not use its RAC opportunity");
                if (request->getDestinationId() == 0) {
                    require(upper && messages.size() == 2, "Autonomous broadcast needs both control messages in its RAC burst");
                    announcements++;
                }
                else
                    requests++;
            }
            if (const auto grant = dynamicPtrCast<const VdeTerResourceAllocation>(message)) {
                const auto activation = frame + grant->getFrameDelay();
                const auto channel = grant->getTransmitChannel();
                const auto txUpper = duplex ? channel >= 15 : upper;
                const auto lane = (channel - (txUpper ? 15 : duplex ? 2 : 3)) / 2 + 1;
                const Grant observed{lane, activation, channel, txUpper};
                grants[{grant->getDestinationId(), activation}] = observed;
                if (duplex) {
                    if (variant == 2 && !txUpper && grant->getDestinationId() == first && aisPrioritySlot < 0) {
                        aisPrioritySlot = VdeTerSlot::toAbsoluteSlot(activation, lane, 0);
                        scheduleAt(clock.atSlot(aisPrioritySlot), aisPriority);
                    }
                    require(upper && (opportunity.function == VdeTerSlotFunction::ASC ||
                        (opportunity.function == VdeTerSlotFunction::DSCH && !txUpper)) &&
                        grant->getReceiveChannel() == (txUpper ? 3 : 16) + 2 * (lane - 1),
                        "Duplex grant advertised the wrong physical and logical channel pair");
                    if (variant == 2 && txUpper && !scriptedWrongBand) {
                        upperBurstEnd = tx->getEndTime();
                        scheduleAt(simTime() + SimTime::fromRaw(1), script);
                        scriptedWrongBand = true;
                    }
                }
                if (scenario == "reuse" && !firstGrant) {
                    firstGrant = observed;
                    const auto submitTime = getParentModule()->par("boundaryReuse").boolValue() ?
                        clock.atSlot(VdeTerSlot::toAbsoluteSlot(activation, 0, 0)) - SimTime::fromRaw(1) :
                        tx->getEndTime() + SimTime(1, SIMTIME_MS);
                    require(submitTime > tx->getEndTime(), "No pending interval for the observed grant");
                    scheduleAt(submitTime, check);
                }
                if (scenario == "addressed" && variant == 1)
                    scheduleAt(simTime() + SimTime::fromRaw(1), script);
            }
            if (const auto fragment = dynamicPtrCast<const VdeTerDataFragment>(message)) {
                const auto key = std::make_pair(duplex && fragment->getSourceId() == controller ? fragment->getDestinationId() :
                    fragment->getDestinationId() == 0 ? 0u : fragment->getSourceId(), frame);
                const auto& assigned = grants.at(key);
                require(opportunity.function == VdeTerSlotFunction::DC &&
                    assigned.channel == opportunity.logicalChannel && assigned.upper == upper,
                    "Data was transmitted outside the decoded autonomous assignment");
                if (duplex && variant == 2 && fragment->getSourceId() == first)
                    require(slot != aisPrioritySlot, "A local VDE fragment occupied the due AIS report slot");
                dataFragments++;
                if (!upper)
                    lowerFragments++;
                else if (duplex)
                    duplexDownlinkFragments++;
            }
            if (const auto ack = dynamicPtrCast<const VdeTerAcknowledgment>(message)) {
                if (opportunity.function == VdeTerSlotFunction::DSCH) {
                    dataAcks++;
                    if (duplex) {
                        require(upper == (ack->getSourceId() == controller), "DSCH acknowledgment used the data leg");
                        const auto peer = upper ? ack->getDestinationId() : ack->getSourceId();
                        const auto& grant = grants.at({peer, frame});
                        require(grant.upper != upper && opportunity.slot.tdmaChannel == grant.lane &&
                            opportunity.logicalChannel == (upper ? 16 : 3) + 2 * (grant.lane - 1),
                            "Duplex ACK did not use the granted DSCH lane and logical channel");
                        if (upper)
                            duplexUplinkAcks++;
                        else
                            duplexDownlinkAcks++;
                    }
                }
                else {
                    require(signaling && (duplex ? upper == (ack->getSourceId() == second) : upper),
                        "Short ACK used the wrong band or opportunity");
                    shortAcks++;
                    if (duplex) {
                        if (ack->getSourceId() == first && ack->getDestinationId() == controller)
                            validShortAckEnd = tx->getEndTime();
                        if (variant == 3) {
                            require(ack->getSourceId() == first && ack->getDestinationId() == controller &&
                                announcementEnds.size() == replyEnds.size() + 1 && tx->getStartTime() >= announcementEnds.back(),
                                "Queued reply did not follow its announcement");
                            replyEnds.push_back(tx->getEndTime());
                        }
                    }
                }
            }
            if (const auto data = dynamicPtrCast<const VdeTerShortData>(message)) {
                if (scenario == "reuse") {
                    verifyReuseData(*data);
                    if (reuseEnds.empty() && variant == 0 && getParentModule()->par("boundaryReuse").boolValue())
                        verifyReuseSelection(slot);
                    const auto leg = variant == 0 ? VdeTerLeg::UPPER : VdeTerLeg::LOWER;
                    require(analog->getCenterFrequency() == getVdeTerDataFrequency(leg), "Wrong reuse band");
                    const auto lane = slot % 6;
                    const auto hexslot = slot % 90 / 6;
                    if (lane == 0)
                        require(hexslot >= 3 && (variant == 0 ? hexslot % 2 == 1 : hexslot <= 8),
                            "Reuse broadcast used a bulletin or ASC slot");
                    else
                        require(hexslot < 14 && opportunity.logicalChannel == (variant == 0 ? 13 : 1) + 2 * lane,
                            "Reuse broadcast outside the expected DC lane");
                    const auto inserted = reuseEnds.emplace(data->getPayloadArraySize(), tx->getEndTime()).second;
                    require(inserted, "Duplicate transmission during reuse");
                }
                if (data->getSourceId() == absent)
                    continue;
                if (duplex) {
                    require(upper && (data->getSourceId() == controller ?
                        opportunity.function == VdeTerSlotFunction::ASC : signaling), "Short data used the wrong duplex signaling opportunity");
                    if (variant == 3)
                        announcementEnds.push_back(tx->getEndTime());
                    if (variant == 1 && data->getSourceId() == controller && !scriptedWrongBand) {
                        script->setSchedulingPriority(0);
                        scheduleAt(tx->getEndTime() + SimTime(1, SIMTIME_MS), script);
                        scriptedWrongBand = true;
                    }
                }
                else
                    require((upper || (scenario == "reuse" && variant == 1)) && signaling,
                        "Short data used the wrong band or opportunity");
                shortFrames[data->getSourceId()].push_back(frame);
                if (scenario == "reuse" && opportunity.function == VdeTerSlotFunction::DC) {
                    const auto trace = dynamic_cast<const ReuseDrawTime *>(macs[2]->getRNG(0));
                    require(trace && trace->draws > lastDrawCount &&
                        trace->time >= clock.atSlot(VdeTerSlot::toAbsoluteSlot(frame, 0, 0)) &&
                        trace->time <= tx->getStartTime(), "DC selected before the frame began or without a new draw");
                    lastDrawCount = trace->draws;
                    sawReusedDc = true;
                    for (const auto& entry : grants) {
                        const auto& grant = entry.second;
                        require(grant.upper != upper || grant.channel != opportunity.logicalChannel ||
                            frame < grant.frame || frame >= grant.frame + 3, "Reused DC overlapped an observed grant");
                    }
                    require(!macs[2]->observesUplinkAssignment(opportunity.logicalChannel, frame),
                        "A decoded assignment did not block RAC reuse");
                }
                if (scenario == "short" && variant == 1 && shortFrames[first].size() == 1) {
                    auto next = slot + 1;
                    while (getVdeTerOpportunity(VdeTerMap::DEFAULT_UPPER, next).function != VdeTerSlotFunction::RAC)
                        next++;
                    scheduleAt(clock.atSlot(next), script);
                }
            }
        }
    }

    virtual void receiveSignal(cComponent *, simsignal_t signal, intval_t state, cObject *) override
    {
        if (signal == registerSignal("racCandidateSearchStarted")) {
            if (!observedSearch) {
                require(firstGrant.has_value(), "RAC search preceded the grant");
                const auto activation = VdeTerSlot::toAbsoluteSlot(firstGrant->frame, 0, 0);
                require(simTime() == clock.atSlot(activation) && state == activation,
                    "RAC search started before activation or at the wrong slot");
                observedSearch = true;
            }
            return;
        }
        if (state == static_cast<intval_t>(IRadio::RECEPTION_STATE_RECEIVING) &&
            simTime() >= SimTime(60) - SimTime(10, SIMTIME_MS) && simTime() < SimTime(60))
            oldBandAttempted = true;
    }

    virtual void finish() override
    {
        const auto& outcomes = apps[0]->outcomes;
        if (scenario == "modeError") {
            require(!switchDecoded.count("Low-SNIR mode 19") && switchDecoded.count("High-SNIR mode 19") &&
                switchDecoded.count("Low-SNIR mode 17"), "The mode-19 functional threshold disagreed with the reference power cases");
        }
        else if (scenario == "cqi") {
            const std::array<int, 9> expected{0, 0, 1, 2, 254, 255, 255, 81, 80};
            require(cqiChannel != nullptr && cqiChannel->observations == 3 && adaptiveQuality.size() == 1,
                "The fixture did not supply three measured SINR indications and observe their ACK");
            if (adaptiveQuality.begin()->second != expected.at(variant))
                throw cRuntimeError("CQI case %d measured %d expected %d", variant, int(adaptiveQuality.begin()->second), expected.at(variant));
            const auto shoreApp = check_and_cast<const VdeTerSocketProbe *>(getParentModule()->getSubmodule("shore")->getSubmodule("terApp"));
            verify(shoreApp->segments, first, controller, 500);
        }
        else if (scenario == "adaptive") {
            const auto shoreApp = check_and_cast<const VdeTerSocketProbe *>(getParentModule()->getSubmodule("shore")->getSubmodule("terApp"));
            require(!adaptiveData.empty(), "No adaptive data transmission observed");
            const auto firstFrame = adaptiveData.begin()->first;
            if (variant == 1 || variant == 2) {
                require(adaptiveGrants.at(firstFrame + 1) == 19, "Missing mode-19 renewal on the air");
                if (variant == 1)
                    require(lostFrame == firstFrame && sawRenewalInterference, "Scripted RF did not overlap the renewal");
                else
                    require(modeControlChannel && modeControlChannel->changedRenewal(), "The ship did not receive a rewritten renewal");
                require(outcomes.at(1).first == VDE_NO_ACK && outcomes.at(2).first == VDE_SUCCESS &&
                    !adaptiveData.count(firstFrame + 1), "An incomplete or inconsistent mode control activated RF");
                verify(shoreApp->segments, first, controller, 500);
            }
            else {
                require(adaptivePayloadOffset == (variant == 5 ? 50004 : 16004) && resegmentedModes == (variant == 5 ? 2 : 1),
                    "Adaptation skipped or duplicated an application byte across the mode boundary");
                require(mode17Bytes == 215 && mode19Bytes == 683 && !recommendations.empty(),
                    "The fixed and adapted information capacities did not reach actual DC");
                auto firstNew = std::find_if(adaptiveData.begin(), adaptiveData.end(), [](const auto& entry) {
                    return entry.second == 19;
                });
                require(firstNew != adaptiveData.end() && adaptiveReplies.at(firstNew->first) == 19,
                    "The mode did not change on both data and DSCH");
                if (variant == 4) {
                    require(shoreApp->outcomes.at(1).first == VDE_SUCCESS && recommendations.at(firstFrame) == 1 &&
                        adaptiveGrants.at(firstFrame + 1) == 17 && !adaptiveData.count(firstFrame + 1) &&
                        firstNew->first == firstFrame + 2, "Downlink adaptation did not defer RF to the replacement assignment");
                    verify(apps[1]->segments, controller, second, 16000);
                }
                else {
                    require(outcomes.at(1).first == VDE_SUCCESS, "Adaptive uplink did not complete");
                    if (variant == 3)
                        require(lostFrame == firstFrame && recommendations.at(firstFrame) == 0 && recommendations.at(firstFrame + 1) == 0 &&
                            firstNew->first > firstFrame + 1, "The allocator switched before clearing the older missing-fragment history");
                    else
                        require(adaptiveQuality.at(firstFrame) == 85 && recommendations.at(firstFrame) == 1 &&
                            firstNew->first == firstFrame + 1, "10 dB scalar SNIR did not produce the reference CQI and timely mode change");
                    if (variant == 5) {
                        const auto downshift = std::find_if(recommendations.begin(), recommendations.end(), [](const auto& entry) {
                            return entry.second == 2;
                        });
                        require(adaptiveQuality.at(firstNew->first) == 82 && downshift != recommendations.end() &&
                            adaptiveNacks.at(downshift->first) == 0 && adaptiveData.at(downshift->first + 1) == 17 &&
                            adaptiveReplies.at(downshift->first + 1) == 17, "The mode-19 link did not downshift after clearing its gaps");
                    }
                    verify(shoreApp->segments, first, controller, variant == 5 ? 50000 : 16000);
                }
            }
        }
        else if (scenario == "duplex") {
            const auto shoreApp = check_and_cast<const VdeTerSocketProbe *>(getParentModule()->getSubmodule("shore")->getSubmodule("terApp"));
            if (variant == 3) {
                require(shoreApp->outcomes.size() == 7 && apps[0]->received.size() == 7 &&
                    apps[1]->received.empty() && apps[2]->received.empty() && shortAcks == 7 &&
                    shortFrames.at(controller).size() == 7 && shortFrames.at(controller).front() < shortFrames.at(controller).back(),
                    "Queued announcement traffic did not complete across frames");
                std::set<size_t> seen;
                for (const auto& data : apps[0]->received) {
                    const auto size = data->getPayloadArraySize();
                    require(data->getMessageType() == 92 && data->getSourceId() == controller && data->getDestinationId() == first &&
                        size >= 11 && size <= 17 && seen.insert(size).second, "Unexpected queued announcement");
                    for (size_t i = 0; i < size; ++i)
                        require(data->getPayload(i) == 0x7d, "Corrupt queued data");
                }
                for (size_t i = 0; i < 7; ++i) {
                    const auto& outcome = shoreApp->outcomes.at(i + 1);
                    require(outcome.first == VDE_SUCCESS && outcome.second >= replyEnds.at(i),
                        "Queued ASC delivery failed or completed before its reply");
                }
                EV << "VDE-TER autonomous observations passed\n";
                return;
            }
            require(sawDuplexBoard && lowerFragments > 14 && duplexDownlinkFragments > 14 &&
                duplexUplinkAcks >= 2 && duplexDownlinkAcks >= 2 && shortAcks == 2,
                "The decoded duplex arrangement did not carry both link directions");
            require(outcomes.at(1).first == VDE_SUCCESS && outcomes.at(2).first == VDE_SUCCESS &&
                shoreApp->outcomes.at(1).first == VDE_SUCCESS && shoreApp->outcomes.at(2).first == VDE_SUCCESS,
                "A duplex sender failed to receive the mapped acknowledgment");
            verify(shoreApp->segments, first, controller, 5000);
            verify(apps[1]->segments, controller, second, 4900);
            apps[0]->verifyShortData({{controller, first, 17}});
            apps[1]->verifyShortData({{first, second, 19}});
            require(apps[2]->received.empty() && shoreApp->received.empty(), "Duplex short data was delivered outside its intended peer");
            if (variant == 1)
                require(wrongBandAcks == 1 && wrongShortAckEnd < validShortAckEnd &&
                    shoreApp->outcomes.at(2).second >= validShortAckEnd,
                    "The wrong-leg ACK did not precede the valid ACK or completed the shore request early");
            if (variant == 2)
                require(sawAisRf && sawAsmRf && sawBandOverlap && priorityAisObserved && aisPrioritySlot >= 0,
                    "The coexistence fixture did not produce all services, the due AIS report and simultaneous leg use");
        }
        else if (scenario == "broadcast") {
            require(announcements == 1 && dataFragments == 3 && dataAcks == 0 &&
                outcomes.at(1).first == VDE_SUCCESS && outcomes.at(2).first == VDE_FRAME_TOO_LONG,
                "Autonomous broadcast RF, completion or oversize behavior disagreed");
            verify(apps[1]->segments, first, 0, 500);
            verify(apps[2]->segments, first, 0, 500);
        }
        else if (scenario == "freeLanes") {
            std::set<int> selected;
            for (const auto& [key, grant] : grants) {
                require(grant.channel == 15 + 2 * (grant.lane - 1) && grant.lane >= 1 && grant.lane <= 5 && grant.upper,
                    "Autonomous allocation was outside the legal free lanes");
                selected.insert(grant.lane);
            }
            const int trials = variant ? 1 : 30;
            const bool expectedSelection = variant == 6 ? selected.size() == 1 :
                selected == (variant ? std::set<int>{variant} : std::set<int>{1, 2, 3, 4, 5});
            if (!expectedSelection || grants.size() != trials || dataFragments != trials || dataAcks != trials ||
                outcomes.size() != trials || apps[1]->segments.size() != trials || !apps[2]->segments.empty())
                throw cRuntimeError("Observed %zu free lanes, %zu grants, %d fragments, %d ACKs, %zu outcomes, %zu deliveries",
                    selected.size(), grants.size(), dataFragments, dataAcks, outcomes.size(), apps[1]->segments.size());
            for (size_t trial = 0; trial < trials; ++trial) {
                const auto& segment = apps[1]->segments.at(trial);
                const auto expected = payload(100 + trial);
                require(outcomes.at(trial + 1).first == VDE_SUCCESS && segment->getSourceId() == first &&
                    segment->getDestinationId() == second && segment->getPayloadArraySize() == expected.size(),
                    "Autonomous randomized-lane exchange failed");
                for (size_t i = 0; i < expected.size(); ++i)
                    require(segment->getPayload(i) == expected[i], "Randomized lane changed payload bytes");
            }
            if (variant == 6)
                EV_INFO << "Ordinary terrestrial lane " << *selected.begin() << "\n";
        }
        else if (scenario == "addressed" || scenario == "reuse") {
            if (scenario == "addressed" && variant == 1)
                require(requests == 4 && !grants.empty() && dataFragments == 0 &&
                    outcomes.at(1).first == VDE_NO_ALLOCATION && apps[1]->segments.empty(), "A lost peer grant supplied data permission");
            else {
                require(requests >= 1 && requests <= 4 && dataFragments > 14 && dataAcks >= 2 && outcomes.at(1).first == VDE_SUCCESS,
                    "Addressed terrestrial peer session did not complete");
                if (scenario == "reuse" && variant == 1) {
                    const auto shoreApp = check_and_cast<const VdeTerSocketProbe *>(getParentModule()->getSubmodule("shore")->getSubmodule("terApp"));
                    verify(shoreApp->segments, first, controller, 5000);
                }
                else
                    verify(apps[1]->segments, first, second, 5000);
                if (scenario == "reuse")
                    verifyReuse();
            }
        }
        else if (scenario == "short") {
            if (variant == 0) {
                const auto& frames = shortFrames.at(first);
                apps[1]->verifyShortData({{first, second, 17}, {first, second, 19}});
                require(apps[0]->received.empty() && apps[2]->received.empty(), "Autonomous short data reached the wrong peer");
                require(outcomes.at(1).first == VDE_SUCCESS && outcomes.at(2).first == VDE_SUCCESS &&
                    shortAcks == 2 && frames.size() == 2 && frames[0] < frames[1],
                    "Autonomous short-data quota or RAC reply disagreed");
            }
            else
                require(wrongBandAcks == 1 && shortAcks == 0 && outcomes.at(1).first == VDE_NO_ACK,
                    "A lower-band response completed an autonomous upper-band request");
        }
        else if (variant == 1) {
            require(oldBandAttempted && !switchDecoded.count("Old-band in-progress burst") &&
                switchDecoded.count("New-band in-flight burst") && switchDecoded.count("BBSC after switching"),
                "The radio switch did not abort, acquire, and preserve the expected receive chains");
        }
        else {
            require(lowerFragments > 0 && outcomes.at(1).first == VDE_INTERRUPTED &&
                outcomes.at(1).second == SimTime(60) && outcomes.at(2).first == VDE_SUCCESS,
                "Board expiry did not interrupt the assigned session and permit fresh autonomous access");
            verify(apps[1]->segments, first, second, 500);
        }
        EV << "VDE-TER autonomous observations passed\n";
    }

  public:
    virtual ~VdeTerAutonomousProbe()
    {
        cancelAndDelete(action);
        cancelAndDelete(script);
        cancelAndDelete(check);
        cancelAndDelete(bandProbe);
        cancelAndDelete(reducePower);
        cancelAndDelete(aisPriority);
    }
};

Define_Module(VdeTerAutonomousProbe);

} // namespace inet::vdes::test

#endif

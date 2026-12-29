// SPDX-License-Identifier: LGPL-3.0-or-later

#ifndef __INET_VDETERALLOCATIONTESTSUPPORT_H
#define __INET_VDETERALLOCATIONTESTSUPPORT_H

#include <functional>

#include "VdeTerShortTestSupport.h"
#include "ardora/linklayer/vdes/ter/VdeTerResourceMessage_m.h"

namespace inet::vdes::test {

class VdeTerInvalidGrantChannel : public cIdealChannel
{
  private:
    bool changed = false;

  public:
    virtual Result processMessage(cMessage *message, const SendOptions&, simtime_t) override
    {
        auto packet = check_and_cast<Packet *>(message);
        if (!changed && packet->isName("VDE-TER Message 4")) {
            auto bytes = packet->peekDataAsBytes()->getBytes();
            if (bytes.at(1) != 4 || bytes.at(15) == 0)
                throw cRuntimeError("Expected a valid initial grant before modifying its delay");
            // Table 37 field 8. Keep the CRC valid so the receiver must reject
            // the illegal same-frame assignment rather than its integrity.
            bytes[15] = 0;
            uint32_t crc = 0xffffffff;
            for (size_t i = 1; i < bytes.size() - 4; ++i) {
                crc ^= uint32_t(bytes[i]) << 24;
                for (int bit = 0; bit < 8; ++bit)
                    crc = (crc << 1) ^ (crc & 0x80000000 ? 0x04c11db7 : 0);
            }
            for (int i = 0; i < 4; ++i)
                bytes[bytes.size() - 4 + i] = crc >> (24 - 8 * i);
            packet->eraseAtFront(packet->getDataLength());
            packet->insertAtFront(makeShared<BytesChunk>(bytes));
            changed = true;
        }
        return Result();
    }
};

Define_Channel(VdeTerInvalidGrantChannel);

class VdeTerAllocationProbe : public cSimpleModule, public cListener
{
  private:
    struct Grant
    {
        uint32_t vessel;
        int64_t frame;
        int64_t activation;
        uint8_t tx;
        uint8_t rx;
    };

    static constexpr uint32_t shoreId = 244000001;
    static constexpr uint32_t firstVessel = 244001001;
    VdesSlotClock relative;
    VdesSlotClock utc{VdeTerBulletin::EPOCH};
    std::array<VdeTerSocketProbe *, 2> apps{};
    std::array<VdeTerMac *, 2> macs{};
    cMessage *step = nullptr;
    std::multimap<simtime_t, std::function<void()>> actions;
    std::vector<Grant> grants;
    std::array<int, 2> requests{};
    std::string scenario;
    int variant = 0;
    int gateChecks = 0;
    bool competingGrant = false;
    int boundaryChecks = 0;
    int malformedGrants = 0;
    std::vector<unsigned> receivedGrantDelays;
    std::array<int, 2> dataBursts{};
    std::array<int, 2> dataReplies{};

    void add(simtime_t time, std::function<void()> callback)
    {
        actions.emplace(time, std::move(callback));
        if (!step->isScheduled() || step->getArrivalTime() > time)
            rescheduleAt(time, step);
    }

    void sendScripted(const Ptr<const VdeTerMessage>& message, const char *name, double watts)
    {
        auto packet = new Packet(name, encodeVdeTerFrame(17, message));
        packet->addTag<PacketProtocolTag>()->setProtocol(&vdeTerProtocol);
        const auto band = packet->addTag<SignalBandReq>();
        band->setCenterFrequency(getVdeTerDataFrequency(VdeTerLeg::LOWER));
        band->setBandwidth(Hz(100000));
        packet->addTag<SignalPowerReq>()->setPower(W(watts));
        send(packet, "scriptedOut");
    }

    void checkAssignment(const Grant& grant)
    {
        const auto index = grant.vessel - firstVessel;
        const auto dc = [grant](int64_t frame) {
            return VdeTerSlot::toAbsoluteSlot(frame, (grant.tx - 3) / 2 + 1, 0);
        };
        require(!macs[index]->permitsAssignedData(dc(grant.frame)), "Grant became usable in its own frame");
        require(!macs[index]->permitsAssignedData(dc(grant.activation - 1)), "Pending grant supplied early permission");
        require(macs[index]->permitsAssignedData(dc(grant.activation)), "Decoded grant did not enable the first assigned frame");
        require(!macs[index]->permitsAssignedData(dc(grant.activation + 2)), "The observation hold incorrectly authorized data");
        require(!macs[index]->permitsAssignedData(dc(grant.activation + 3)), "Grant survived its hold");
        const auto observer = macs[1 - index];
        const bool immediatelyReused = scenario == "release" && variant == 2;
        const bool predecessorActive = immediatelyReused && index == 1;
        const bool successorActive = immediatelyReused && index == 0;
        // The channel-level query includes both owners. On immediate reuse
        // the predecessor is still active in the preceding frame.
        require(observer->observesUplinkAssignment(grant.tx, grant.activation - 1) == predecessorActive &&
            observer->observesUplinkAssignment(grant.tx, grant.activation) &&
            observer->observesUplinkAssignment(grant.tx, grant.activation + 2) &&
            !observer->observesUplinkAssignment(grant.tx, grant.activation + 3), "Observer aged a pending grant early");
        gateChecks++;
        if (scenario == "release" && variant != 0) {
            // Three consecutive unrenewed frames delimit the observer hold.
            const auto deadline = utc.atSlot(VdeTerSlot::toAbsoluteSlot(grant.activation + 3, 0, 0));
            add(deadline - SimTime::fromRaw(1), [this, observer, grant] {
                require(observer->observesUplinkAssignment(grant.tx, grant.activation + 2), "Resource released before the final held frame");
                ++boundaryChecks;
            });
            add(deadline, [this, observer, grant, successorActive] {
                require(observer->observesUplinkAssignment(grant.tx, grant.activation + 3) == successorActive,
                    "Unexpected occupancy at the release frame");
                ++boundaryChecks;
            });
            add(deadline + SimTime::fromRaw(1), [this, observer, grant, successorActive] {
                require(observer->observesUplinkAssignment(grant.tx, grant.activation + 3) == successorActive,
                    "Unexpected occupancy after the release frame");
                ++boundaryChecks;
            });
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
        auto network = getParentModule();
        for (size_t i = 0; i < apps.size(); i++) {
            const auto node = network->getSubmodule("ship", i);
            apps[i] = check_and_cast<VdeTerSocketProbe *>(node->getSubmodule("terApp"));
            macs[i] = check_and_cast<VdeTerMac *>(node->getSubmodule("terMac"));
        }
        auto radioMedium = network->getSubmodule("radioMedium");
        check_and_cast<IRadioMedium *>(radioMedium);
        radioMedium->subscribe(IRadioMedium::signalAddedSignal, this);
        step = new cMessage("VDE-TER allocation fixture action");
        if (scenario == "sameFrame") {
            network->getSubmodule("ship", 0)->getSubmodule("terRadio")->subscribe("packetSentToUpper", this);
            auto source = network->getSubmodule("shore")->getSubmodule("terMac")->gate("radioOut");
            auto destination = source->getNextGate();
            source->disconnect();
            source->connectTo(destination, cChannelType::get("VdeTerInvalidGrant")->create("invalidGrant"));
            add(SimTime(5), [this] { apps[0]->submitSegment(shoreId, std::vector<uint8_t>(100, 0x5a)); });
        }
        else if (scenario == "request")
            add(SimTime(55), [this]() {
                if (variant == 3)
                    apps[0]->submitSegment(shoreId, std::vector<uint8_t>(100, 0x5a));
                else
                    apps[0]->requestUplink(shoreId);
            });
        else if (scenario == "loss") {
            add(relative.atSlot(234), [this]() {
                auto grant = makeShared<VdeTerResourceAllocation>();
                grant->setSourceId(shoreId);
                grant->setDestinationId(firstVessel);
                grant->setTransmitChannel(3);
                grant->setReceiveChannel(4);
                sendScripted(grant, "Out-of-window VDE-TER grant", 12.5);
            });
            add(SimTime(6.5), [this]() {
                const auto frame = VdeTerSlot::fromAbsoluteSlot(utc.slotAt(simTime())).frame;
                require(!macs[0]->permitsAssignedData(VdeTerSlot::toAbsoluteSlot(frame + 1, 1, 0)),
                    "Unsolicited resource grant supplied local permission");
                apps[0]->requestUplink(shoreId);
            });
            add(SimTime(70), [this]() { apps[0]->requestUplink(shoreId); });
        }
        else if (scenario == "release") {
            add(SimTime(5), [this]() {
                if (variant != 0)
                    apps[0]->submitSegment(shoreId, std::vector<uint8_t>(100, 0x5a));
                else
                    apps[0]->requestUplink(shoreId);
            });
            if (variant != 2)
                add(SimTime(40), [this]() {
                    if (variant == 1)
                        apps[1]->submitSegment(shoreId, std::vector<uint8_t>(100, 0xa5));
                    else
                        apps[1]->requestUplink(shoreId);
                });
        }
        else {
            add(SimTime(5), [this]() { apps[variant]->requestUplink(shoreId); });
            add(SimTime(5.1), [this]() { apps[1 - variant]->requestUplink(shoreId); });
        }
    }

    virtual void handleMessage(cMessage *) override
    {
        auto action = actions.extract(actions.begin());
        action.mapped()();
        if (!actions.empty() && (!step->isScheduled() || step->getArrivalTime() > actions.begin()->first))
            rescheduleAt(actions.begin()->first, step);
    }

    virtual void receiveSignal(cComponent *, simsignal_t signal, cObject *value, cObject *) override
    {
        Enter_Method_Silent();
        if (signal == registerSignal("packetSentToUpper")) {
            const auto packet = check_and_cast<const Packet *>(value);
            const auto bytes = packet->peekDataAsBytes();
            if (bytes->getChunkLength() == B(235) && bytes->getByte(0) == 17 && bytes->getByte(1) == 4) {
                require(!packet->hasBitError(), "Allocation reached the ship with a bit error");
                receivedGrantDelays.push_back(bytes->getByte(15));
            }
            return;
        }
        const auto tx = check_and_cast<const ITransmission *>(value);
        const auto packet = tx->getPacket();
        const auto decoded = decodeVdeTerFrame(*packet);
        const auto slot = utc.slotAt(tx->getStartTime());
        const auto opportunity = getVdeTerOpportunity(VdeTerMap::CONTROLLED_SIMPLEX, slot);
        const auto relativeSlot = relative.slotAt(tx->getStartTime());
        const int lane = relativeSlot % 6;
        const int hexslot = (relativeSlot % 90) / 6;
        if (scenario == "sameFrame" && packet->isName("VDE-TER Message 4") && packet->peekDataAsBytes()->getByte(15) == 0) {
            require(!decoded && lane == 0 && hexslot >= 9 && hexslot <= 14, "Same-frame malformed assignment did not reach RF or was decoded");
            ++malformedGrants;
            return;
        }
        if ((scenario == "release" && variant != 0) || scenario == "sameFrame" || (scenario == "request" && variant == 3)) {
            if (const auto fragment = dynamicPtrCast<const VdeTerDataFragment>(decoded)) {
                const auto source = fragment->getSourceId();
                const auto observed = std::find_if(grants.begin(), grants.end(), [&](const Grant& grant) {
                    return grant.vessel == source && grant.activation == opportunity.slot.frame;
                });
                require(observed != grants.end() && lane == (observed->tx - 3) / 2 + 1 && hexslot < 14,
                    "Data did not use the frame and TDMA channel assigned to its ship");
                ++dataBursts.at(source - firstVessel);
            }
            if (const auto ack = dynamicPtrCast<const VdeTerAcknowledgment>(decoded)) {
                const auto destination = ack->getDestinationId();
                const auto observed = std::find_if(grants.begin(), grants.end(), [&](const Grant& grant) {
                    return grant.vessel == destination && grant.activation == opportunity.slot.frame;
                });
                require(observed != grants.end() && lane == (observed->rx - 4) / 2 + 1 && hexslot == 14 &&
                    ack->getSourceId() == shoreId && ack->getNackMask(2) == 0,
                    "ACK did not use the assigned DSCH on the same TDMA channel");
                ++dataReplies.at(destination - firstVessel);
            }
        }
        if (const auto request = dynamicPtrCast<const VdeTerResourceRequest>(decoded)) {
            const auto id = request->getSourceId();
            require(id >= firstVessel && id < firstVessel + 2 && request->getOriginalSourceId() == id &&
                request->getDestinationId() == shoreId && request->getOriginalDestinationId() == shoreId &&
                opportunity.function == VdeTerSlotFunction::RAC && lane == 0 && hexslot >= 3 && hexslot <= 8,
                "Incorrect Message 90 identity or independently derived RAC resource");
            requests.at(id - firstVessel)++;
            const auto bytes = packet->peekDataAsBytes()->getBytes();
            require(bytes[1] == 90 && bytes[2] == 0 && bytes[3] == 24 && bytes[20] == 0 &&
                bytes[21] == 0 && bytes[22] == 0 && bytes[23] == 0 && bytes[24] == 2,
                "Message 90 length, priority or capabilities disagrees with Table 39");
        }
        else if (const auto grant = dynamicPtrCast<const VdeTerResourceAllocation>(decoded)) {
            if (strcmp(packet->getName(), "VDE-TER Message 4") != 0)
                return;
            require(opportunity.function == VdeTerSlotFunction::ASC && lane == 0 && hexslot >= 9 && hexslot <= 14 &&
                grant->getReceiveChannel() == grant->getTransmitChannel() + 1,
                "Incorrect grant resource pair");
            const auto bytes = packet->peekDataAsBytes()->getBytes();
            require(bytes[1] == 4 && bytes[2] == 0 && bytes[3] == 17 && bytes[16] == 0,
                "Message 4 length or reserved session disagrees with Table 37");
            const auto frame = opportunity.slot.frame;
            const Grant observed{grant->getDestinationId(), frame, frame + grant->getFrameDelay(),
                grant->getTransmitChannel(), grant->getReceiveChannel()};
            grants.push_back(observed);
            if (scenario == "release" && variant == 2 && grants.size() == 1) {
                // Compete while the original assignment is still pending.
                // Delay is four frames, so the first nonoverlapping grant
                // can be issued three frames after the first grant.
                add(utc.atSlot(VdeTerSlot::toAbsoluteSlot(frame + 1, 0, 0)), [this] {
                    apps[1]->submitSegment(shoreId, std::vector<uint8_t>(100, 0xa5));
                });
            }
            if (scenario == "request" && variant == 3) {
                // A second ASC grant for the same ship and activation frame
                // is visible to an observer but does not authorize two lanes.
                const int other = observed.tx == 3 ? 5 : 3;
                require(hexslot < 14, "No later ASC opportunity in the frame");
                add(utc.atSlot(slot + 6), [this, other] {
                    auto extra = makeShared<VdeTerResourceAllocation>();
                    extra->setSourceId(shoreId);
                    extra->setDestinationId(firstVessel);
                    extra->setTransmitChannel(other);
                    extra->setReceiveChannel(other + 1);
                    extra->setFrameDelay(4);
                    sendScripted(extra, "Additional ASC grant", 12.5);
                });
                add(utc.atSlot(slot + 8), [this, other, observed] {
                    const auto dc = [observed](int channel) {
                        return VdeTerSlot::toAbsoluteSlot(observed.activation, (channel - 3) / 2 + 1, 0);
                    };
                    require(macs[0]->observesUplinkAssignment(other, observed.activation) &&
                        macs[1]->observesUplinkAssignment(other, observed.activation),
                        "Second grant did not reach the observer");
                    require(macs[0]->permitsAssignedData(dc(observed.tx)) && !macs[0]->permitsAssignedData(dc(other)),
                        "Unsolicited assignment displaced or augmented the accepted grant");
                    competingGrant = true;
                });
            }
            if (scenario == "loss" && simTime() < SimTime(70)) {
                add(simTime() + SimTime::fromRaw(1), [this]() {
                    auto interferer = makeShared<VdeTerShortData>();
                    interferer->setSourceId(244001900);
                    sendScripted(interferer, "Grant interferer", 50);
                });
            }
            else if (scenario != "exhaustion")
                add(tx->getEndTime() + SimTime(1, SIMTIME_MS), [this, observed]() { checkAssignment(observed); });
        }
    }

    virtual void finish() override
    {
        if (scenario == "sameFrame") {
            const auto shoreApp = check_and_cast<const VdeTerSocketProbe *>(getParentModule()->getSubmodule("shore")->getSubmodule("terApp"));
            require(malformedGrants == 1 && requests[0] >= 2 && grants.size() == 1 && dataBursts[0] == 1 && dataReplies[0] == 1 &&
                apps[0]->outcomes.at(1).first == VDE_SUCCESS && shoreApp->segments.size() == 1,
                "Malformed same-frame grant did not force fresh access before valid delivery");
            require(receivedGrantDelays == std::vector<unsigned>{0, unsigned(grants.front().activation - grants.front().frame)},
                "The ship radio did not deliver both the same-frame and valid grants to its MAC");
            const auto& segment = shoreApp->segments.front();
            require(segment->getPayloadArraySize() == 100 && segment->getSourceId() == firstVessel && segment->getDestinationId() == shoreId,
                "Same-frame grant recovery delivered incorrect segment");
            for (size_t i = 0; i < 100; ++i)
                require(segment->getPayload(i) == 0x5a, "Recovered data changed bytes");
        }
        else if (scenario == "request") {
            require(grants.size() == 1 && requests[0] == 1 && gateChecks == 1 &&
                apps[0]->outcomes.at(1).first == VDE_SUCCESS, "Resource request did not produce one decoded grant");
            require(grants.front().activation - grants.front().frame == (variant == 0 ? 1 : variant == 1 ? 2 : 4),
                "Allocation frame delay changed in flight");
            if (variant == 3) {
                const auto shore = check_and_cast<const VdeTerSocketProbe *>(getParentModule()->getSubmodule("shore")->getSubmodule("terApp"));
                require(shore->segments.size() == 1 && shore->segments.front()->getSourceId() == firstVessel &&
                    shore->segments.front()->getDestinationId() == shoreId && shore->segments.front()->getPayloadArraySize() == 100,
                    "Missing original segment under competition");
                for (size_t i = 0; i < 100; ++i)
                    require(shore->segments.front()->getPayload(i) == 0x5a, "Competing grant changed payload");
                require(competingGrant && dataBursts[0] == 1 && dataReplies[0] == 1,
                    "Expected the original data and acknowledgment exchange under competition");
            }
        }
        else if (scenario == "loss") {
            require(requests[0] == 5 && grants.size() == 5 && gateChecks == 1 &&
                apps[0]->outcomes.at(1).first == VDE_NO_ALLOCATION && apps[0]->outcomes.at(2).first == VDE_SUCCESS,
                "Allocation retry, exhaustion or fresh recovery failed");
        }
        else if (scenario == "release") {
            require(grants.size() == 2 && gateChecks == 2 && grants[0].tx == grants[1].tx &&
                grants[0].vessel != grants[1].vessel && grants[0].activation + 3 <= grants[1].activation,
                "Expired physical resource was not safely reused");
            if (variant != 0) {
                if (variant == 2)
                    require(grants[1].activation == grants[0].activation + 3,
                        "Waiting vessel did not obtain the first nonoverlapping activation");
                const auto shoreApp = check_and_cast<const VdeTerSocketProbe *>(getParentModule()->getSubmodule("shore")->getSubmodule("terApp"));
                require(boundaryChecks == 6 && dataBursts == std::array<int, 2>{1, 1} && dataReplies == std::array<int, 2>{1, 1} &&
                    shoreApp->segments.size() == 2, "Incomplete boundary or RF reuse observations");
                for (int i = 0; i < 2; ++i) {
                    const auto& segment = shoreApp->segments.at(i);
                    require(apps[i]->outcomes.at(1).first == VDE_SUCCESS && segment->getSourceId() == firstVessel + i &&
                        segment->getDestinationId() == shoreId && segment->getPayloadArraySize() == 100,
                        "Released resource failed to transport the intended segment");
                    for (size_t byte = 0; byte < 100; ++byte)
                        require(segment->getPayload(byte) == (i ? 0xa5 : 0x5a), "Released resource changed payload bytes");
                }
            }
        }
        else {
            require(grants.size() == 2 && requests[0] > 0 && requests[1] > 0 && grants[0].vessel != grants[1].vessel,
                "Two requests did not share the sole lane over time");
            require(grants[0].tx == grants[1].tx && grants[0].activation + 3 <= grants[1].activation,
                "Control station advertised overlapping exclusive grants");
        }
        EV << "VDE-TER allocation observations passed\n";
    }

  public:
    virtual ~VdeTerAllocationProbe() { cancelAndDelete(step); }
};

Define_Module(VdeTerAllocationProbe);

} // namespace inet::vdes::test

#endif

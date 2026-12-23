// SPDX-License-Identifier: LGPL-3.0-or-later

#ifndef __INET_VDETERPHYTESTSUPPORT_H
#define __INET_VDETERPHYTESTSUPPORT_H

#include "inet/common/ProtocolTag_m.h"
#include "ardora/linklayer/vdes/ter/VdeTerFrameCodec.h"
#include "ardora/linklayer/vdes/ter/VdeTerSlotMap.h"
#include "inet/physicallayer/wireless/common/analogmodel/scalar/ScalarTransmissionAnalogModel.h"
#include "inet/physicallayer/wireless/common/contract/packetlevel/IRadioMedium.h"
#include "inet/physicallayer/wireless/common/contract/packetlevel/SignalTag_m.h"

namespace inet::vdes::test {

using namespace units::values;
using namespace physicallayer;
using namespace ter;

class VdeTerPhyProbe : public cSimpleModule, public cListener
{
  private:
    struct Transmission
    {
        std::string name;
        simtime_t start;
        simtime_t end;
        Hz frequency;
        Hz bandwidth;
        std::vector<uint8_t> bytes;
    };

    std::vector<Transmission> sent;
    std::map<std::string, Ptr<const VdeTerMessage>> received;
    cMessage *step = nullptr;
    bool timing = false;
    int stepIndex = 0;

    Ptr<VdeTerTbbStart> startFragment() const
    {
        auto message = makeShared<VdeTerTbbStart>();
        message->setSourceId(244001001);
        message->setControllerId(4);
        message->setVersion(258);
        message->setFragmentCount(4);
        message->setPayloadArraySize(4);
        for (size_t i = 0; i < 4; i++)
            message->setPayload(i, i + 1);
        message->setChunkLength(B(16));
        return message;
    }

    Ptr<VdeTerShortData> shortData() const
    {
        auto message = makeShared<VdeTerShortData>();
        message->setSourceId(244001001);
        message->setDestinationId(244001002);
        message->setPayloadArraySize(3);
        message->setPayload(0, 0xaa);
        message->setPayload(1, 0x55);
        message->setPayload(2, 0x7c);
        message->setChunkLength(B(15));
        return message;
    }

    void submit(const char *name, int sender, VdeTerLeg leg, bool data = false)
    {
        const Ptr<const VdeTerMessage> message = data ? Ptr<const VdeTerMessage>(shortData()) :
            Ptr<const VdeTerMessage>(startFragment());
        auto packet = new Packet(name, message);
        auto band = packet->addTag<SignalBandReq>();
        band->setCenterFrequency(data ? getVdeTerDataFrequency(leg) : getVdeTerBbscFrequency(leg));
        band->setBandwidth(Hz(data ? 100000 : 25000));
        packet->addTag<SignalPowerReq>()->setPower(W(12.5));
        send(packet, "sendOut", sender);
    }

    // A real 25 kHz transmitter rejects Link ID 17 before reception.
    // Present identical encoded bytes at the MAC radio input so a
    // transmitter-side check cannot satisfy the receive-side test.
    void indicateData(const char *name, int frequency, int bandwidth)
    {
        auto packet = new Packet(name, encodeVdeTerFrame(17, shortData()));
        packet->addTag<PacketProtocolTag>()->setProtocol(&vdeTerProtocol);
        auto band = packet->addTag<SignalBandInd>();
        band->setCenterFrequency(Hz(frequency));
        band->setBandwidth(Hz(bandwidth));
        send(packet, "indicatedOut");
    }

    void submitWrongBand()
    {
        auto packet = new Packet("Wrong BBSC band", encodeVdeTerFrame(11, startFragment()));
        packet->addTag<PacketProtocolTag>()->setProtocol(&vdeTerProtocol);
        auto band = packet->addTag<SignalBandReq>();
        band->setCenterFrequency(Hz(157250000));
        band->setBandwidth(Hz(25000));
        packet->addTag<SignalPowerReq>()->setPower(W(12.5));
        send(packet, "rawOut");
    }

    static std::vector<uint8_t> vectorWithPadding(int linkId, int informationBytes,
        const std::string& messageHex, const std::string& crcHex)
    {
        std::vector<uint8_t> bytes{static_cast<uint8_t>(linkId)};
        for (size_t i = 0; i < messageHex.size(); i += 2)
            bytes.push_back(std::stoul(messageHex.substr(i, 2), nullptr, 16));
        bytes.resize(1 + informationBytes - 4, 81);
        for (size_t i = 0; i < crcHex.size(); i += 2)
            bytes.push_back(std::stoul(crcHex.substr(i, 2), nullptr, 16));
        return bytes;
    }

  protected:
    using cListener::finish;
    using cListener::receiveSignal;

    virtual void initialize() override
    {
        timing = par("timing");
        getParentModule()->getSubmodule("radioMedium")->subscribe(IRadioMedium::signalAddedSignal, this);
        step = new cMessage("scripted VDE-TER");
        scheduleAt(SimTime(80, SIMTIME_MS), step);
    }

    virtual void handleMessage(cMessage *message) override
    {
        if (message != step) {
            std::unique_ptr<Packet> packet(check_and_cast<Packet *>(message));
            const auto body = packet->peekAtFront<VdeTerMessage>();
            if (!received.emplace(packet->getName(), body).second)
                throw cRuntimeError("Duplicate VDE-TER frame delivery");
            return;
        }
        switch (stepIndex++) {
            case 0:
                submit("Lower BBSC", 0, VdeTerLeg::LOWER);
                if (!timing)
                    submit("Disjoint upper BBSC", 1, VdeTerLeg::UPPER);
                scheduleAt(SimTime(160, SIMTIME_MS), step);
                break;
            case 1:
                submit(timing ? "Upper BBSC" : "Wanted data", 0,
                    timing ? VdeTerLeg::UPPER : VdeTerLeg::LOWER, !timing);
                scheduleAt(timing ? SimTime(240, SIMTIME_MS) : simTime() + SimTime::fromRaw(1), step);
                break;
            case 2:
                submit(timing ? "Short data" : "Interfering data", timing ? 0 : 1, VdeTerLeg::LOWER, true);
                if (!timing)
                    scheduleAt(SimTime(240, SIMTIME_MS), step);
                break;
            case 3:
                submitWrongBand();
                scheduleAt(SimTime(310, SIMTIME_MS), step);
                break;
            case 4:
                submit("Clean data", 0, VdeTerLeg::LOWER, true);
                scheduleAt(SimTime(350, SIMTIME_MS), step);
                break;
            case 5:
                indicateData("Data on lower BBSC", 157200000, 25000);
                scheduleAt(SimTime(365, SIMTIME_MS), step);
                break;
            case 6:
                indicateData("Data on upper BBSC", 161800000, 25000);
                scheduleAt(SimTime(380, SIMTIME_MS), step);
                break;
            case 7:
                indicateData("Data indication control", 157237500, 100000);
                break;
        }
    }

    virtual void receiveSignal(cComponent *, simsignal_t, cObject *value, cObject *) override
    {
        const auto tx = check_and_cast<const ITransmission *>(value);
        const auto analog = check_and_cast<const ScalarTransmissionAnalogModel *>(tx->getAnalogModel());
        sent.push_back({tx->getPacket()->getName(), tx->getStartTime(), tx->getEndTime(),
            analog->getCenterFrequency(), analog->getBandwidth(), tx->getPacket()->peekDataAsBytes()->getBytes()});
    }

    virtual void finish() override
    {
        if (!timing) {
            if (sent.size() != 6 || received.size() != 4 || !received.count("Data indication control") || !received.count("Lower BBSC") ||
                !received.count("Disjoint upper BBSC") || !received.count("Clean data"))
                throw cRuntimeError("Expected two bulletins, clean RF data and only the valid data indication");
        }
        else {
            if (sent.size() != 3 || received.size() != 3)
                throw cRuntimeError("Expected three VDE-TER transmissions and three deliveries");
            const auto bulletin = vectorWithPadding(11, 54, "1400100e8b28e9040201020401020304", "9f054d65");
            const auto data = vectorWithPadding(17, 234, "5d000f0e8b28e9000e8b28eaaa557c", "7419c799");
            if (sent[0].bytes != bulletin || sent[1].bytes != bulletin || sent[2].bytes != data)
                throw cRuntimeError("VDE-TER Link ID 11 or 17 wire bytes differ from the reference");
            const std::array<Hz, 3> frequencies{Hz(157200000), Hz(161800000), Hz(157237500)};
            for (size_t i = 0; i < sent.size(); i++) {
                if (sent[i].frequency != frequencies[i] || sent[i].bandwidth != Hz(i == 2 ? 100000 : 25000))
                    throw cRuntimeError("Wrong centre frequency or bandwidth for burst %zu", i);
                if (sent[i].end - sent[i].start != (i == 2 ? SimTime(1984) / 76800 : SimTime(496) / 19200))
                    throw cRuntimeError("Wrong duration for burst %zu", i);
            }
            for (const char *name : {"Lower BBSC", "Upper BBSC"}) {
                const auto start = dynamicPtrCast<const VdeTerTbbStart>(received.at(name));
                if (!start || start->getVersion() != 258 || start->getFragmentCount() != 4 ||
                    start->getPayloadArraySize() != 4 || start->getPayload(3) != 4)
                    throw cRuntimeError("Unexpected bulletin on %s", name);
            }
            const auto shortMessage = dynamicPtrCast<const VdeTerShortData>(received.at("Short data"));
            if (!shortMessage || shortMessage->getDestinationId() != 244001002 ||
                shortMessage->getPayloadArraySize() != 3 || shortMessage->getPayload(2) != 0x7c)
                throw cRuntimeError("Unexpected VDE-TER short data delivery");
            auto oversized = startFragment();
            oversized->setPayloadArraySize(39);
            oversized->setChunkLength(B(51));
            bool rejected = false;
            try {
                encodeVdeTerFrame(11, oversized);
            }
            catch (const cRuntimeError& error) {
                if (std::string(error.what()).find("VDE-TER messages exceed the information block") == std::string::npos)
                    throw;
                rejected = true;
            }
            if (!rejected)
                throw cRuntimeError("Accepted oversized Link ID 11 bulletin");
        }
        EV << "VDE-TER PHY observations passed\n";
    }

  public:
    virtual ~VdeTerPhyProbe() { cancelAndDelete(step); }
};

Define_Module(VdeTerPhyProbe);

} // namespace inet::vdes::test

#endif

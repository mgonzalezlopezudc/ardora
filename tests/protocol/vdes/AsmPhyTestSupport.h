// SPDX-License-Identifier: LGPL-3.0-or-later

#ifndef __INET_ASMPHYTESTSUPPORT_H
#define __INET_ASMPHYTESTSUPPORT_H

#include "AsmCheck.h"
#include "inet/common/ProtocolTag_m.h"
#include "ardora/linklayer/vdes/asm/AsmFrameCodec.h"
#include "ardora/linklayer/vdes/VdesSlotClock.h"
#include "inet/physicallayer/wireless/common/analogmodel/scalar/ScalarTransmissionAnalogModel.h"
#include "inet/physicallayer/wireless/common/contract/packetlevel/IRadioMedium.h"
#include "inet/physicallayer/wireless/common/contract/packetlevel/SignalTag_m.h"

namespace inet::vdes::test {

using namespace units::values;
using namespace physicallayer;
using namespace asm_;

class AsmPhyProbe : public cSimpleModule, public cListener
{
  private:
    struct Reception
    {
        int port;
        std::string name;
        bool decoded;
        bool bitError;
    };

    struct Transmission
    {
        simtime_t start;
        simtime_t end;
        Hz frequency;
        Hz bandwidth;
    };

    std::vector<Reception> receptions;
    std::vector<Transmission> transmissions;
    cMessage *step = nullptr;
    int stepIndex = 0;
    bool timing = false;
    int timingChannel = 0;

    static constexpr int testedModes[] = {1, 2, 3, 5, 6, 7};
    static constexpr int modeCount = std::size(testedModes);
    static constexpr int capacity[] = {256, 768, 1280, 160, 544, 928};
    static constexpr int symbols[] = {248, 504, 760, 248, 504, 760};
    static constexpr int informationBytes[] = {48, 112, 176, 36, 84, 132};

    void submit(const char *name, int sender, int channel, int modeIndex = -1)
    {
        Ptr<const Chunk> chunk;
        if (modeIndex < 0) {
            auto message = makeShared<AsmBroadcastMessage>();
            message->setSourceId(244001001 + sender);
            message->setApplicationId(0x0123);
            chunk = encodeAsmFrame(message);
            modeIndex = 0;
        }
        else {
            auto message = makeShared<AsmMitdmaMessage>();
            message->setSourceId(244001001 + sender);
            message->setBlockCounter(1);
            message->setApplicationBitsArraySize(capacity[modeIndex]);
            for (int bit = 0; bit < capacity[modeIndex]; ++bit)
                message->setApplicationBits(bit, (bit + modeIndex) % 7 < 3);
            chunk = encodeAsmMitdmaFrame(testedModes[modeIndex], message);
        }
        if (chunk->getChunkLength() != B(1 + informationBytes[modeIndex]))
            throw cRuntimeError("Wrong ASM information length for Link ID %d", testedModes[modeIndex]);
        auto packet = new Packet(name, chunk);
        packet->addTag<PacketProtocolTag>()->setProtocol(&asmProtocol);
        auto band = packet->addTag<SignalBandReq>();
        band->setCenterFrequency(Hz(channel == 0 ? 161950000 : 162000000));
        band->setBandwidth(Hz(16000));
        packet->addTag<SignalPowerReq>()->setPower(W(12.5));
        send(packet, "sendOut", sender);
    }

    int count(int port, const char *name, bool decoded, bool bitError = false) const
    {
        return std::count_if(receptions.begin(), receptions.end(), [&](const auto& reception) {
            return reception.port == port && reception.name == name &&
                   reception.decoded == decoded && reception.bitError == bitError;
        });
    }

  protected:
    using cListener::finish;

    virtual void initialize() override
    {
        timingChannel = hasPar("timingChannel") ? par("timingChannel").intValue() : 0;
        timing = par("timing");
        getParentModule()->getSubmodule("radioMedium")->subscribe(IRadioMedium::signalAddedSignal, this);
        step = new cMessage("scripted burst");
        scheduleAt(SimTime(80, SIMTIME_MS), step);
    }

    virtual void handleMessage(cMessage *message) override
    {
        if (message != step) {
            auto packet = check_and_cast<Packet *>(message);
            if (timing && packet->getArrivalGate()->getIndex() == timingChannel && transmissions.size() <= std::size(testedModes)) {
                ASM_CHECK(!transmissions.empty());
                const auto mode = transmissions.size() - 1;
                const auto frame = decodeAsmMitdmaFrame(*packet);
                ASM_CHECK(frame && frame->getApplicationBitsArraySize() == size_t(capacity[mode]));
                for (int bit = 0; bit < capacity[mode]; ++bit)
                    ASM_CHECK(frame->getApplicationBits(bit) == ((bit + mode) % 7 < 3));
            }
            receptions.push_back({packet->getArrivalGate()->getIndex(), packet->getName(),
                decodeAsmFrame(*packet) != nullptr || decodeAsmMitdmaFrame(*packet) != nullptr, packet->hasBitError()});
            delete packet;
        }
        else if (timing) {
            const auto modeIndex = stepIndex++;
            if (modeIndex < modeCount) {
                submit(("timing " + std::to_string(testedModes[modeIndex])).c_str(), 0, timingChannel, modeIndex);
                scheduleAt(stepIndex < modeCount ? simTime() + SimTime(100, SIMTIME_MS) : VdesSlotClock().atSlot(2249), step);
            }
            else {
                submit(modeIndex == modeCount ? "last slot" : "first slot", 0, timingChannel);
                if (modeIndex == modeCount)
                    scheduleAt(VdesSlotClock().atSlot(2250), step);
            }
        }
        else {
            switch (stepIndex++) {
                case 0:
                    submit("lower", 0, 0);
                    submit("upper", 1, 1);
                    scheduleAt(SimTime(160, SIMTIME_MS), step);
                    break;
                case 1:
                    submit("wanted", 0, 0);
                    // The wanted burst gets the first receive decision. One clean tick
                    // keeps its mean SNIR below threshold under equal-power overlap.
                    scheduleAt(simTime() + SimTime::fromRaw(1), step);
                    break;
                case 2:
                    submit("interferer", 1, 0);
                    scheduleAt(SimTime(240, SIMTIME_MS), step);
                    break;
                case 3:
                    submit("recovery", 0, 0);
                    break;
                default:
                    throw cRuntimeError("Unexpected ASM fixture event");
            }
        }
    }

    virtual void receiveSignal(cComponent *, simsignal_t, cObject *object, cObject *) override
    {
        const auto tx = check_and_cast<const ITransmission *>(object);
        const auto analog = check_and_cast<const ScalarTransmissionAnalogModel *>(tx->getAnalogModel());
        if (timing) {
            const auto index = transmissions.size() < modeCount ? transmissions.size() : 0;
            const auto packet = tx->getPacket();
            if (packet->getDataLength() != B(1 + informationBytes[index]) ||
                packet->peekAtFront<BytesChunk>(B(1))->getByte(0) != testedModes[index])
                throw cRuntimeError("Wrong Link ID or information block on ASM radio");
        }
        transmissions.push_back({tx->getStartTime(), tx->getEndTime(), analog->getCenterFrequency(), analog->getBandwidth()});
    }

    virtual void finish() override
    {
        if (timing) {
            if (transmissions.size() != modeCount + 2)
                throw cRuntimeError("Expected six mode checks and two rollover bursts");
            for (size_t i = 0; i < transmissions.size(); ++i) {
                const auto& burst = transmissions[i];
                const auto mode = i < modeCount ? i : 0;
                // Compute the boundary from the UTC minute, independently of
                // the slot clock used to schedule the two adjacent bursts.
                const auto slotLength = SimTime::fromRaw((60 * SimTime::getScale() + 1125) / 2250);
                const auto expected = i < modeCount ? SimTime(80 + 100 * i, SIMTIME_MS) :
                    i == modeCount ? SimTime(60) - slotLength : SimTime(60);
                const std::string name = i < modeCount ? "timing " + std::to_string(testedModes[i]) :
                    i == modeCount ? "last slot" : "first slot";
                if (burst.start != expected || burst.end - burst.start != SimTime(symbols[mode]) / 9600 ||
                    burst.frequency != Hz(timingChannel ? 162000000 : 161950000) || burst.bandwidth != Hz(16000) ||
                    count(timingChannel, name.c_str(), true) != 1 || count(1 - timingChannel, name.c_str(), true) != 0)
                    throw cRuntimeError("Wrong ASM transmission or reception for %s", name.c_str());
            }
            auto oversized = makeShared<AsmBroadcastMessage>();
            oversized->setPayloadBitsArraySize(281);
            oversized->setChunkLength(b(56 + 16 + 281));
            bool rejected = false;
            try {
                encodeAsmFrame(oversized);
            }
            catch (const cRuntimeError&) {
                rejected = true;
            }
            if (!rejected)
                throw cRuntimeError("Accepted oversized ASM broadcast");
        }
        else {
            ASM_CHECK(transmissions.size() == 5);
            ASM_CHECK(count(0, "lower", true) == 1 && count(1, "upper", true) == 1);
            ASM_CHECK(count(0, "upper", true) == 0 && count(1, "lower", true) == 0);
            ASM_CHECK(count(2, "lower", true) == 0 && count(2, "lower", false, true) == 0);
            ASM_CHECK(count(0, "wanted", false, true) == 1 && count(0, "wanted", true) == 0);
            ASM_CHECK(count(0, "recovery", true) == 1);
        }
        EV << "ASM PHY observations passed\n";
    }

  public:
    virtual ~AsmPhyProbe() { cancelAndDelete(step); }
};

Define_Module(AsmPhyProbe);

} // namespace inet::vdes::test

#endif

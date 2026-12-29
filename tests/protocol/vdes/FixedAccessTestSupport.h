// SPDX-License-Identifier: LGPL-3.0-or-later

#ifndef __INET_FIXEDACCESSTESTSUPPORT_H
#define __INET_FIXEDACCESSTESTSUPPORT_H

#include "AsmSocketTestSupport.h"
#include "inet/physicallayer/wireless/common/analogmodel/scalar/ScalarTransmissionAnalogModel.h"
#include "inet/common/ModuleAccess.h"
#include "ardora/linklayer/ais/AisMac.h"
#include "ardora/linklayer/vdes/asm/AsmFrameCodec.h"
#include "ardora/linklayer/vdes/asm/AsmMac.h"
#include "inet/physicallayer/wireless/common/contract/packetlevel/IRadioMedium.h"

namespace inet::vdes::test {

using namespace asm_;
using namespace physicallayer;

class FixedAccessProbe : public cSimpleModule, public cListener
{
  private:
    cMessage *inspect = nullptr;
    IRadioMedium *medium = nullptr;
    std::string scenario;
    int variant = 0;
    int inspection = 0;
    int advertisements = 0;
    std::vector<int64_t> broadcasts;
    std::vector<int64_t> peerBroadcasts;
    VdesSlotClock clock;

    void verifyWireVector()
    {
        const auto frame = makeShared<AsmFatdmaMessage>();
        frame->setSourceId(244001001);
        AsmFatdmaBlock block;
        block.channel = 1;
        block.offset = 100;
        block.span = 2;
        block.timeout = 1;
        frame->setBlocks(0, block);
        // Independently packed Table 33 fields with a four-byte CRC-32/MPEG-2 trailer.
        const std::vector<uint8_t> expected{
            0x05, 0x70, 0x00, 0x74, 0x59, 0x47, 0x4a, 0x0c, 0x84, 0x21,
            0x80, 0x00, 0x00, 0x60, 0x00, 0x00, 0x18, 0x00, 0x00, 0x06,
            0x00, 0x00, 0x01, 0x80, 0x00, 0x00, 0x60, 0x00, 0x00, 0x18,
            0x00, 0x00, 0x00, 0xdb, 0x07, 0x75, 0x25
        };
        ASM_CHECK(encodeAsmFatdmaFrame(frame)->getBytes() == expected);
        const Packet received("independent FATDMA vector", makeShared<BytesChunk>(expected));
        const auto decoded = decodeAsmFatdmaFrame(received);
        ASM_CHECK(decoded && decoded->getBlocks(0).offset == 100 && decoded->getBlocks(0).span == 2);
        // Table 33 leaves both 14 and 15 unused. Repair the CRC so the
        // decoder must inspect the increment field to reject the frame.
        for (auto code : {14, 15}) {
            auto invalid = expected;
            invalid[9] |= code << 1;
            uint32_t crc = 0xffffffff;
            for (size_t i = 1; i < invalid.size() - 4; i++) {
                crc ^= uint32_t(invalid[i]) << 24;
                for (int bit = 0; bit < 8; bit++)
                    crc = (crc << 1) ^ (crc & 0x80000000 ? 0x04c11db7 : 0);
            }
            for (int i = 0; i < 4; i++)
                invalid[invalid.size() - 4 + i] = crc >> (24 - 8 * i);
            const Packet malformed("invalid fixed increment", makeShared<BytesChunk>(invalid));
            ASM_CHECK(!decodeAsmFatdmaFrame(malformed));
        }
    }

    ais::AisMac *getAisMac(const char *node) const
    {
        return check_and_cast<ais::AisMac *>(getParentModule()->getSubmodule(node)->getSubmodule("aisMac"));
    }

  protected:
    using cListener::finish;
    using cListener::receiveSignal;

    virtual int numInitStages() const override { return NUM_INIT_STAGES; }

    virtual void initialize(int stage) override
    {
        if (stage != INITSTAGE_LAST)
            return;
        auto parent = getParentModule();
        scenario = par("scenario").stdstringValue();
        variant = par("variant");
        auto radioMedium = parent->getSubmodule("radioMedium");
        medium = check_and_cast<IRadioMedium *>(radioMedium);
        radioMedium->subscribe(IRadioMedium::signalAddedSignal, this);
        if (scenario == "fatdma") {
            verifyWireVector();
            inspect = new cMessage("inspect decoded reservations");
            scheduleAt(SimTime(9), inspect);
        }
    }

    virtual void handleMessage(cMessage *) override
    {
        auto peer = getParentModule()->getSubmodule("peer");
        auto mac = check_and_cast<AsmMac *>(peer->getSubmodule("asmMac"));
        if (variant == 5) {
            // Table 33 increment 13 repeats the 15-slot block after
            // 1125 slots. Test the first and last slot and both neighbors.
            for (const int start : {410, 1535}) {
                const auto block = start + inspection * 2250;
                for (int i = -1; i <= 15; ++i)
                    ASM_CHECK(mac->isFatdmaExcluded(block + i) == (inspection < 2 && i >= 0 && i < 15));
                ASM_CHECK(!mac->isFatdmaExcluded(block + 2250));
            }
            if (++inspection < 3)
                scheduleAt(simTime() + SimTime(60), inspect);
        }
        else if (inspection++ == 0) {
            const bool near = variant != 2 && variant != 4 && variant != 6;
            ASM_CHECK(getAisMac("peer")->hasNearbyEquipmentBase(244001001) == near);
            ASM_CHECK(mac->isFatdmaExcluded(400) == near);
            ASM_CHECK(mac->isFatdmaExcluded(401) == near);
            ASM_CHECK(!mac->isFatdmaExcluded(402) && !mac->isFatdmaExcluded(2650));
            scheduleAt(SimTime(69), inspect);
        }
        else if (inspection == 2) {
            if (variant == 6)
                ASM_CHECK(getAisMac("peer")->hasNearbyEquipmentBase(244001001));
            ASM_CHECK(mac->isFatdmaExcluded(2650) == (variant == 0 || variant == 3 || variant == 6));
            if (variant >= 3)
                scheduleAt(SimTime(129), inspect);
        }
        else
            ASM_CHECK(!mac->isFatdmaExcluded(4900));
    }

    virtual void receiveSignal(cComponent *, simsignal_t, cObject *value, cObject *) override
    {
        const auto tx = check_and_cast<const ITransmission *>(value);
        const auto radio = medium->getRadio(tx->getTransmitterRadioId());
        const auto node = findContainingNode(dynamic_cast<const cModule *>(radio));
        if (node == nullptr)
            return;
        const auto packet = tx->getPacket();
        if (strcmp(node->getName(), "peer") == 0 && strcmp(packet->getName(), "ASM broadcast") == 0)
            peerBroadcasts.push_back(clock.slotAt(tx->getStartTime()));
        if (strcmp(node->getName(), "first") != 0)
            return;
        if (scenario == "designated") {
            if (dynamic_cast<const cModule *>(radio)->getParentModule() != node->getSubmodule("asmRadio"))
                return;
            const auto analog = check_and_cast<const ScalarTransmissionAnalogModel *>(tx->getAnalogModel());
            const auto frame = decodeAsmFrame(*packet);
            ASM_CHECK(frame && frame->getMessageId() == 2 && frame->getSourceId() == 244001001);
            verifyPayload(*frame, 0x1234, {0x5a});
            ASM_CHECK(analog->getCenterFrequency() == Hz(variant == 7 ? 161950000 : 162000000));
            ASM_CHECK(analog->getBandwidth() == Hz(16000));
            ASM_CHECK(tx->getStartTime() == clock.atSlot(variant == 7 ? 251 : 250));
            ASM_CHECK(tx->getDuration() == SimTime(248) / 9600);
            broadcasts.push_back(clock.slotAt(tx->getStartTime()));
            return;
        }
        if (dynamic_cast<const cModule *>(radio)->getParentModule() != node->getSubmodule("asmRadio"))
            return;
        if (scenario == "fatdma" && packet->peekAtFront<BytesChunk>(B(1))->getByte(0) == 5) {
            const auto analog = check_and_cast<const ScalarTransmissionAnalogModel *>(tx->getAnalogModel());
            ASM_CHECK(analog->getCenterFrequency() == Hz(161950000));
            const auto frame = decodeAsmFatdmaFrame(*packet);
            ASM_CHECK(frame && frame->getSourceId() == 244001001);
            ASM_CHECK(frame->getBlocks(0).offset == (variant == 5 ? 110 : 100) && frame->getBlocks(0).channel == 1);
            ASM_CHECK(frame->getBlocks(0).span == (variant == 5 ? 15 : 2) &&
                frame->getBlocks(0).increment == (variant == 5 ? 13 : 0) && frame->getBlocks(0).timeout == 1);
            ASM_CHECK(analog->getBandwidth() == Hz(16000));
            ASM_CHECK(tx->getStartTime() == clock.atSlot(300 + 2250 * advertisements));
            ASM_CHECK(tx->getDuration() == SimTime(248) / 9600);
            advertisements++;
        }
        else if (strcmp(packet->getName(), "ASM broadcast") == 0)
            broadcasts.push_back(clock.slotAt(tx->getStartTime()));
    }

    virtual void finish() override
    {
        if (scenario == "fatdma") {
            ASM_CHECK(advertisements == (variant == 1 ? 1 : 2));
            ASM_CHECK(broadcasts == std::vector<int64_t>{variant == 5 ? 410 : 400});
            if (variant >= 3 && variant <= 5) {
                // The peer is assigned the same opportunity each minute.
                // While the decoded shore reservation remains protected, only
                // the later post-expiry opportunity may carry the peer data.
                ASM_CHECK(peerBroadcasts == (variant == 5 ? std::vector<int64_t>{4924} : variant == 3 ? std::vector<int64_t>{4900} : std::vector<int64_t>{400}));
                ASM_CHECK(inspection == 3);
            }
        }
        else if (scenario == "designated") {
            ASM_CHECK(simTime() >= SimTime(75));
            if (variant == 1 || variant == 5 || variant == 6)
                ASM_CHECK(broadcasts.empty());
            else
                ASM_CHECK(broadcasts == std::vector<int64_t>{variant == 7 ? 251 : 250});
        }
        else {
            if (broadcasts.size() != 1)
                throw cRuntimeError("Expected one shore broadcast, got %zu", broadcasts.size());
            const auto slot = broadcasts.front();
            if (slot < 2250 || slot >= 2485)
                throw cRuntimeError("Shore broadcast outside the 235-slot selection interval");
            if (variant == 1) {
                const auto state = getAisMac("first")->getEquipmentSlotState(0, clock.atSlot(2270), clock.atSlot(2271));
                if (state != ais::AisMac::EquipmentSlotState::UNAVAILABLE || slot % 10 < 5)
                    throw cRuntimeError("Missing or violated shore reservation");
            }
        }
        EV << "ASM fixed access observations passed\n";
    }

  public:
    virtual ~FixedAccessProbe() { cancelAndDelete(inspect); }
};

Define_Module(FixedAccessProbe);

} // namespace inet::vdes::test

#endif

// SPDX-License-Identifier: LGPL-3.0-or-later
#include <ctime>
#include <fstream>
#include "ardora/linklayer/janus/JanusScheduleReq_m.h"
#include "ardora/physicallayer/wireless/janus/JanusCargo.h"
#include "inet/common/ProtocolTag_m.h"
#include "inet/common/Simsignals.h"
#include "inet/common/packet/chunk/BytesChunk.h"
#include "inet/physicallayer/wireless/common/contract/packetlevel/IReception.h"
#include "inet/physicallayer/wireless/common/contract/packetlevel/ITransmission.h"

using namespace inet;
using namespace inet::janus;
using namespace inet::physicallayer;

extern int acquired;

class Study : public cSimpleModule, public cListener
{
    using cListener::finish;
    int count, pulses, tone, cargo;
    int tx = 0, interference = 0, attempts = 0, phy = 0, valid = 0;
    simtime_t latency, offset;
    std::clock_t start;
    std::vector<uint8_t> header = {0x42,1,2,0,0,0,0,0x11};
    std::vector<uint8_t> expected;

    void initialize() override
    {
        start = std::clock();
        acquired = 0;
        count = par("count");
        pulses = par("pulses");
        tone = par("tone");
        cargo = par("cargo");
        offset = SimTime(par("offset").intValue(), SIMTIME_NS);
        expected = cargo ? makeJanusChat("OK", 17, 255, false, SimTime(1.1))->peekDataAsBytes()->getBytes() : header;
        auto network = getParentModule();
        for (auto name : {"source", "other"})
            network->getSubmodule(name)->subscribe(transmissionStartedSignal, this);
        network->getSubmodule("sink")->subscribe(receptionStartedSignal, this);
        for (int i = 0; i < count; ++i) {
            auto time = SimTime(1 + 3*i);
            scheduleAt(time, new cMessage("target"));
            for (int j = 0; j < pulses; ++j)
                scheduleAt(time + offset + SimTime(j * 25000001, SIMTIME_NS), new cMessage("jam"));
        }
    }

    void receiveSignal(cComponent *source, simsignal_t id, cObject *obj, cObject *) override
    {
        if (id == receptionStartedSignal) {
            auto rx = check_and_cast<const IReception *>(obj);
            if (rx->getTransmission()->getPacket()->isName("target"))
                ++attempts;
            return;
        }
        auto signal = check_and_cast<const ITransmission *>(obj);
        bool target = source->isName("source");
        int index = target ? tx++ : interference++;
        auto time = SimTime(1 + 3 * (target ? index : index / pulses));
        if (!target)
            time += offset + SimTime(index % pulses * 25000001, SIMTIME_NS);
        int ms = target && cargo ? 1600 : !target && tone >= 0 ? 25 : 1100;
        if (signal->getStartTime() != time || signal->getDuration() != SimTime(ms, SIMTIME_MS))
            throw cRuntimeError("Unexpected transmission timing");
    }

    void handleMessage(cMessage *msg) override
    {
        bool target = msg->isName("target");
        if (msg->isSelfMessage()) {
            auto bytes = target ? expected : header;
            if (target && cargo) {
                if (cargo == 2)
                    bytes.back() ^= 1;
                bytes = encodeJanusTones(bytes);
            }
            if (!target && tone >= 0)
                bytes.resize(1);
            auto packet = new Packet(msg->getName(), makeShared<BytesChunk>(bytes));
            packet->addTag<PacketProtocolTag>()->setProtocol(target && cargo ? &janusToneProtocol : &janusProtocol);
            if (!target && tone >= 0)
                packet->addTag<JanusWakeToneReq>()->setIndex(tone);
            send(packet, target ? "wanted" : "jam");
        }
        else if (target) {
            auto packet = check_and_cast<Packet *>(msg);
            if (!packet->hasBitError()) {
                ++phy;
                auto bytes = packet->peekDataAsBytes()->getBytes();
                if (cargo)
                    bytes = recoverJanusFrame(bytes);
                if (bytes == expected) {
                    ++valid;
                    latency += simTime() - SimTime(1 + 3 * (tx - 1));
                }
            }
        }
        delete msg;
    }

    void finish() override
    {
        if (tx != count || interference != pulses * count || attempts > count || phy > attempts || acquired > attempts)
            throw cRuntimeError("Invalid trial counts");
        std::ofstream out("study.csv", std::ios::app);
        out << par("row").intValue() << "," << tx << "," << attempts << "," << acquired << ","
            << phy << "," << valid << "," << latency.dbl() << ","
            << double(std::clock() - start) / CLOCKS_PER_SEC << "\n";
    }
};
Define_Module(Study);

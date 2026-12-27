// SPDX-License-Identifier: LGPL-3.0-or-later
#include "ardora/applications/observatoryfleet/Observation.h"
#include "inet/applications/udpapp/UdpBasicApp.h"
#include "inet/common/packet/chunk/BytesChunk.h"
#include "inet/networklayer/common/L3AddressTag_m.h"
#include <iomanip>
#include <sstream>

namespace inet
{
class PacketCollector : public UdpBasicApp
{
    survey::Ledger received;
    std::map<survey::Identity, uint32_t> attempts;
    int role = 0, rejected = 0, duplicates = 0, sent = 0, confirmed = 0;
    simtime_t lastArrival = 0;
    void transmit(const survey::Bytes &data, const L3Address &target, int port, uint32_t tx, bool ack)
    {
        survey::Bytes bytes{uint8_t(ack)};
        survey::put(bytes, tx);
        bytes.insert(bytes.end(), data.begin(), data.end());
        auto p = new Packet(ack ? "receipt" : "temperature", makeShared<BytesChunk>(bytes));
        socket.sendTo(p, target, port);
        sent++;
    }

    void initialize(int stage) override
    {
        UdpBasicApp::initialize(stage);
        if (stage == INITSTAGE_LOCAL)
            role = par("role");
    }

    void sendPacket() override
    {
        if (role == 0 && !sent) {
            survey::Reading observation{uint32_t(par("sourceId").intValue()), 1, 1,
                                        uint64_t(simTime().inUnit(SIMTIME_NS)), 15000};
            transmit(observation.encode(), chooseDestAddr(), destPort, 1, false);
        }
        if (role == 1 && simTime() < SimTime(par("contactEnd"))) {
            for (auto &[key, attempt] : attempts)
                if (attempt < 2)
                    transmit(received.accepted.at(key), chooseDestAddr(), destPort, ++attempt, false);
        }
    }

    void processPacket(Packet *p) override
    {
        std::unique_ptr<Packet> owner(p);
        if (p->hasBitError() || p->getDataLength() != B(41))
            return;
        auto envelope = p->peekDataAsBytes()->getBytes();
        auto attempt = survey::get(envelope, 1);
        survey::Bytes raw(envelope.begin() + 5, envelope.end());
        auto id = survey::Reading::decode(raw).key();
        if (envelope[0]) {
            if (role == 1 && simTime() < SimTime(par("contactEnd")) && attempts.count(id) &&
                attempts.at(id) == attempt && received.accepted.at(id) == raw &&
                p->getTag<L3AddressInd>()->getSrcAddress() == destAddresses.at(0)) {
                attempts.erase(id);
                confirmed++;
            }
            return;
        }
        if (role == 2 && simTime() >= SimTime(par("contactEnd"))) {
            rejected++;
            return;
        }
        auto receipt = received.receive(raw);
        if (receipt == survey::Receipt::Conflict)
            throw cRuntimeError("Conflicting observation");
        if (receipt == survey::Receipt::Duplicate)
            duplicates++;
        lastArrival = simTime();
        if (role == 1 && receipt == survey::Receipt::New)
            attempts.emplace(id, 0);
        if (role == 2) {
            if (receipt == survey::Receipt::New)
                transmit(raw, chooseDestAddr(), destPort, attempt, false);
            if (!par("loseAck").boolValue() || attempt > 1)
                transmit(raw, p->getTag<L3AddressInd>()->getSrcAddress(), 5901, attempt, true);
        }
        std::ostringstream wire;
        for (auto b : raw)
            wire << std::hex << std::setw(2) << std::setfill('0') << int(b);
        EV_INFO << "RECEIPT " << role << " " << simTime() << " " << wire.str() << endl;
    }

    void finish() override
    {
        recordScalar("uniqueRecords", received.accepted.size());
        recordScalar("txCount", sent);
        recordScalar("confirmed", confirmed);
        recordScalar("late", rejected);
        recordScalar("duplicates", duplicates);
        recordScalar("lastArrival", lastArrival.dbl());
        UdpBasicApp::finish();
    }
};
Define_Module(PacketCollector);
} // namespace inet

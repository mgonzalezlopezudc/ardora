// SPDX-License-Identifier: LGPL-3.0-or-later

#include <algorithm>
#include <cstdint>
#include <cmath>
#include <map>
#include <memory>

#include "inet/applications/base/ApplicationBase.h"
#include "inet/common/ModuleAccess.h"
#include "inet/common/Simsignals.h"
#include "inet/common/packet/chunk/BytesChunk.h"
#include "inet/linklayer/common/InterfaceTag_m.h"
#include "inet/networklayer/common/NetworkInterface.h"
#include "inet/networklayer/contract/IInterfaceTable.h"
#include "inet/networklayer/common/FragmentationTag_m.h"
#include "inet/networklayer/common/L3AddressTag_m.h"
#include "inet/transportlayer/contract/udp/UdpSocket.h"

namespace inet {

// Basagni et al., Channel-aware Routing for Underwater Wireless Networks,
// section III. This one-flow profile starts after hop discovery. It carries
// an application-level PING/PONG and one-packet DATA/ACK train over UDP.
class UnderwaterCarp : public ApplicationBase, public UdpSocket::ICallback
{
    enum Type { PING = 1, PONG, DATA, ACK };
    enum Phase { IDLE, TURNAROUND, COLLECTING, WAITING_ACK };
    struct Record {
        uint32_t sequence = 0;
        simtime_t created;
        std::vector<uint8_t> payload;
    };
    struct Offer {
        int hops;
        double quality;
    };

    UdpSocket socket;
    cMessage *sample = nullptr, *deadline = nullptr, *reply = nullptr;
    Record train, advertised;
    Ipv4Address requester, selected;
    std::map<Ipv4Address, Offer> offers;
    std::map<Ipv4Address, double> quality;
    Phase phase = IDLE;
    int hops = 0, port = 0, interfaceId = -1;
    simtime_t lifetime;
    uint32_t generated = 0, lastAccepted = 0;
    unsigned controls = 0, sent = 0, delivered = 0, droppedBusy = 0, noRelay = 0, unconfirmed = 0, expired = 0, socketErrors = 0;

    static constexpr int HEADER_BYTES = 16;

    double bestQuality() const
    {
        if (hops == 0 || quality.empty())
            return 1;
        double best = 0;
        for (auto& item : quality)
            best = std::max(best, item.second);
        return best;
    }

    void transmit(Type type, const Record& record, Ipv4Address peer)
    {
        if (simTime() - record.created >= lifetime) {
            ++expired;
            return;
        }
        // Private datagram format. All times use the simulation's common
        // tick resolution. Only DATA carries the original application bytes.
        std::vector<uint8_t> bytes{1, uint8_t(type), uint8_t(hops), uint8_t(std::lround(255 * bestQuality()))};
        auto append = [&](uint64_t value, int width) {
            while (width > 0)
                bytes.push_back(value >> (8 * --width));
        };
        append(record.sequence, 4);
        append(record.created.raw(), 8);
        if (type == DATA) {
            bytes.insert(bytes.end(), record.payload.begin(), record.payload.end());
            ++sent;
        }
        else
            ++controls;
        const char *names[] = {"", "CARP PING", "CARP PONG", "CARP DATA", "CARP ACK"};
        auto packet = new Packet(names[type], makeShared<BytesChunk>(bytes));
        packet->addTag<InterfaceReq>()->setInterfaceId(interfaceId);
        packet->addTag<FragmentationReq>()->setDontFragment(true);
        emit(packetSentSignal, packet);
        socket.sendTo(packet, peer, port);
    }

    void offer()
    {
        phase = COLLECTING;
        offers.clear();
        transmit(PING, train, Ipv4Address::ALLONES_ADDRESS);
        scheduleAt(std::min(simTime() + par("replyWindow"), train.created + lifetime), deadline);
    }

    void confirm(bool success)
    {
        auto& estimate = quality.at(selected);
        estimate += par("alpha").doubleValue() * (int(success) - estimate);
        if (!success)
            ++unconfirmed;
        cancelEvent(deadline);
        phase = IDLE;
    }

    void chooseRelay()
    {
        if (simTime() >= train.created + lifetime) {
            ++expired;
            phase = IDLE;
            return;
        }
        if (offers.empty()) {
            ++noRelay;
            phase = IDLE;
            return;
        }
        // Equal energy and queue availability. Ordered peer addresses break ties.
        double best = -1;
        for (const auto& [peer, candidate] : offers) {
            const double local = quality.emplace(peer, 1.0).first->second;
            double score = candidate.hops == 0 ? 2 : local * candidate.quality / candidate.hops;
            if (score > best) {
                best = score;
                selected = peer;
            }
        }
        emit(registerSignal("selectedPeer"), static_cast<unsigned long>(selected.getInt()));
        EV_INFO << "Selected CARP relay " << selected << " for record " << train.sequence << endl;
        phase = WAITING_ACK;
        transmit(DATA, train, selected);
        scheduleAt(std::min(simTime() + par("ackTimeout"), train.created + lifetime), deadline);
    }

    void socketDataArrived(UdpSocket *, Packet *packet) override
    {
        std::unique_ptr<Packet> owned(packet);
        if (operationalState != State::OPERATING || packet->getDataLength() < B(HEADER_BYTES) || packet->getDataLength() > B(HEADER_BYTES + 200))
            return;
        const auto& addresses = packet->getTag<L3AddressInd>();
        if (packet->getTag<InterfaceInd>()->getInterfaceId() != interfaceId)
            return;
        auto peer = addresses->getSrcAddress().toIpv4();
        const auto data = packet->peekDataAsBytes();
        const auto& bytes = data->getBytes();
        auto type = bytes[1];
        if (bytes[0] != 1 || type < PING || type > ACK ||
            ((type == DATA) != (bytes.size() > HEADER_BYTES)) ||
            ((type == PING) != (addresses->getDestAddress() == Ipv4Address::ALLONES_ADDRESS)))
            return;
        auto read = [&](int start, int count) {
            uint64_t value = 0;
            while (count--)
                value = (value << 8) | bytes[start++];
            return value;
        };
        if (read(8, 8) > uint64_t(simTime().raw()) || read(4, 4) == 0)
            return;
        Record record{uint32_t(read(4, 4)), SimTime::fromRaw(read(8, 8)), {}};
        if (simTime() - record.created >= lifetime) {
            ++expired;
            return;
        }
        int rank = bytes[2];
        bool matches = record.sequence == train.sequence && record.created == train.created &&
                       deadline->isScheduled() && simTime() < deadline->getArrivalTime();
        if (type == PING && rank > hops && phase == IDLE && !reply->isScheduled()) {
            requester = peer;
            advertised = record;
            scheduleAfter(par("replyDelay"), reply);
        }
        else if (type == PONG && rank < hops && phase == COLLECTING && matches)
            offers.emplace(peer, Offer{rank, bytes[3] / 255.0});
        else if (type == ACK && rank < hops && phase == WAITING_ACK && matches && peer == selected)
            confirm(true);
        else if (type == DATA && rank > hops && peer == requester && !reply->isScheduled() &&
                 record.sequence == advertised.sequence && record.created == advertised.created) {
            if (record.sequence <= lastAccepted) {
                transmit(ACK, record, peer);
                return;
            }
            if (phase != IDLE) {
                ++droppedBusy;
                return;
            }
            lastAccepted = record.sequence;
            transmit(ACK, record, peer);
            if (hops == 0) {
                ++delivered;
                emit(registerSignal("deliveredSequence"), static_cast<unsigned long>(record.sequence));
                emit(packetReceivedSignal, packet);
                emit(registerSignal("deliveryAge"), simTime() - record.created);
            }
            else {
                record.payload.assign(bytes.begin() + HEADER_BYTES, bytes.end());
                // Let the upstream ACK finish before starting a new
                // solicitation on the same half-duplex modem.
                train = std::move(record);
                phase = TURNAROUND;
                scheduleAt(std::min(simTime() + par("turnaround"), train.created + lifetime), deadline);
            }
        }
    }

    void handleMessageWhenUp(cMessage *msg) override
    {
        if (msg == sample) {
            std::string value = par("payload").stdstringValue();
            ++generated;
            if (phase == IDLE) {
                train = {generated, simTime(), {value.begin(), value.end()}};
                offer();
            }
            else
                ++droppedBusy;
            if (generated < par("recordCount").intValue())
                scheduleAfter(par("sendInterval"), sample);
        }
        else if (msg == reply)
            transmit(PONG, advertised, requester);
        else if (msg == deadline) {
            if (phase == TURNAROUND) {
                if (simTime() - train.created >= lifetime) {
                    ++expired;
                    phase = IDLE;
                }
                else
                    offer();
            }
            else if (phase == COLLECTING)
                chooseRelay();
            else
                confirm(false);
        }
        else
            socket.processMessage(msg);
    }

    void initialize(int stage) override
    {
        ApplicationBase::initialize(stage);
        if (stage != INITSTAGE_LOCAL)
            return;
        auto rank = par("hops").intValue();
        auto endpoint = par("port").intValue();
        lifetime = par("maxAge");
        const auto count = par("recordCount").intValue();
        const auto length = par("payload").stdstringValue().size();
        if (rank < 0 || rank > 255 || endpoint <= 0 || endpoint > 65535 || count < 0 || count > UINT32_MAX ||
            (count && !rank) || !length || length > 200 || lifetime <= SIMTIME_ZERO ||
            par("turnaround").doubleValue() <= 0 || par("replyDelay").doubleValue() < 0 || par("replyWindow").doubleValue() <= 0 ||
            par("ackTimeout").doubleValue() <= 0 || par("sendInterval").doubleValue() <= 0 ||
            !(par("alpha").doubleValue() > 0 && par("alpha").doubleValue() < 1))
            throw cRuntimeError("Invalid CARP rank, port, data, lifetime, timer or smoothing parameter");
        hops = rank;
        port = endpoint;
        sample = new cMessage("CARP sample");
        deadline = new cMessage("CARP timeout");
        reply = new cMessage("CARP reply");
    }

    void handleStartOperation(LifecycleOperation *) override
    {
        auto table = getModuleFromPar<IInterfaceTable>(par("interfaceTableModule"), this);
        auto link = table->findInterfaceByName(par("acousticInterface").stringValue());
        if (!link || link->getMtu() < 28 + HEADER_BYTES + 200)
            throw cRuntimeError("CARP needs an acoustic IPv4 interface with MTU at least 244 B");
        interfaceId = link->getInterfaceId();
        socket.setOutputGate(gate("socketOut"));
        socket.setCallback(this);
        socket.bind(port);
        socket.setBroadcast(true);
        socket.setTimeToLive(1);
        if (generated < par("recordCount").intValue())
            scheduleAt(std::max(simTime(), simtime_t(par("startTime"))), sample);
    }

    void reset()
    {
        cancelEvent(sample);
        cancelEvent(reply);
        cancelEvent(deadline);
        phase = IDLE;
        quality.clear();
        advertised = {};
        offers.clear();
    }

    void handleStopOperation(LifecycleOperation *) override
    {
        reset();
        socket.close();
        delayActiveOperationFinish(par("stopOperationTimeout"));
    }

    void handleCrashOperation(LifecycleOperation *operation) override
    {
        reset();
        if (operation->getRootModule() != getContainingNode(this))
            socket.destroy();
    }

    void socketErrorArrived(UdpSocket *, Indication *indication) override
    {
        ++socketErrors;
        delete indication;
    }

    void socketClosed(UdpSocket *) override
    {
        if (operationalState == State::STOPPING_OPERATION)
            finishActiveOperation();
    }

    void finish() override
    {
        recordScalar("sourceSubmitted", generated);
        recordScalar("dataSubmitted", sent);
        recordScalar("controlSubmitted", controls);
        recordScalar("sinkUnique", delivered);
        recordScalar("busyDrops", droppedBusy);
        recordScalar("ackTimeouts", unconfirmed);
        recordScalar("noRelay", noRelay);
        recordScalar("expired", expired);
        recordScalar("socketErrors", socketErrors);
        ApplicationBase::finish();
    }

  public:
    ~UnderwaterCarp() override
    {
        cancelAndDelete(sample);
        cancelAndDelete(reply);
        cancelAndDelete(deadline);
    }
};

Define_Module(UnderwaterCarp);

} // namespace inet

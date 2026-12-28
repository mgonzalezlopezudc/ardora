// SPDX-License-Identifier: LGPL-3.0-or-later
#include <map>
#include <optional>

#include "ardora/linklayer/oceanmac/OceanService.h"
#include "inet/common/MemoryInputStream.h"
#include "inet/common/MemoryOutputStream.h"
#include "inet/common/ProtocolGroup.h"
#include "inet/common/ProtocolTag_m.h"
#include "inet/common/checksum/Checksum.h"
#include "inet/common/packet/chunk/BytesChunk.h"
#include "inet/linklayer/base/MacProtocolBase.h"
#include "inet/linklayer/common/InterfaceTag_m.h"
#include "inet/linklayer/common/MacAddressTag_m.h"
#include "inet/physicallayer/wireless/common/contract/packetlevel/IRadio.h"
#include "inet/physicallayer/wireless/generic/GenericTransmitter.h"
#include "inet/queueing/contract/IActivePacketSink.h"

namespace inet {

using namespace physicallayer;
namespace {
// Unique name and PHY number avoid shadowing the ARDORA UWAN registration.
const Protocol uwanProtocol("observatoryViiUwanIpv4", "Observatory VII IPv4 UWAN research frame");
constexpr int HEADER = 43, CRC = 4;
}

EXECUTE_PRE_NETWORK_SETUP(
    auto group = ProtocolGroup::getInetPhyProtocolGroup();
    if (group->findProtocol(1019))
        throw cRuntimeError("INET PHY protocol number 1019 already registered");
    group->addProtocol(1019, &uwanProtocol);
);

class ObservatoryViiiUwanIpv4 : public MacProtocolBase, public queueing::IActivePacketSink
{
    enum Type { SYNC, DATA, HELLO };
    struct Neighbor {
        simtime_t arrival;
        simtime_t interval;
        bool missed = false;
    };
    MacAddress address;
    IRadio *radio = nullptr;
    cMessage *timer = nullptr;
    std::map<MacAddress, Neighbor> neighbors;
    std::optional<simtime_t> hello;
    simtime_t join, setupEnd, period, margin, guard, nextTx, txEnd, listenUntil, airtime;
    double rate = 1;
    int mtu = 0, cycle = 0, missed = 0, forgotten = 0, replies = 0, moved = 0;
    bool running = false;

    void initialize(int stage) override
    {
        MacProtocolBase::initialize(stage);
        if (stage == INITSTAGE_LOCAL) {
            address = parseMacAddressParameter(par("address").stringValue());
            if (address.isMulticast() || address.isUnspecified() || par("mtu").intValue() < 1 || par("mtu").intValue() > 65535)
                throw cRuntimeError("Invalid UWAN address or MTU");
            mtu = par("mtu");
            radio = check_and_cast<IRadio *>(gate(lowerLayerOutGateId)->getPathEndGate()->getOwnerModule());
            // IPv4 uses the interface queue directly; no ocean-routing service is installed.
            txQueue = getQueue(gate(upperLayerInGateId));
            timer = new cMessage("UWAN service");
            timer->setSchedulingPriority(1);
        }
        else if (stage == INITSTAGE_LINK_LAYER) {
            auto tx = check_and_cast<const GenericTransmitter *>(radio->getTransmitter());
            if (tx->getBitrate() != bps(par("bitrate").doubleValue()) || !(tx->getBitrate() > bps(0)))
                throw cRuntimeError("UWAN requires a fixed positive radio bitrate");
            airtime = tx->getPreambleDuration() + SimTime((tx->getHeaderLength() / tx->getBitrate()).get<s>()) +
                    SimTime((b(B(HEADER + mtu + CRC)) / tx->getBitrate()).get<s>());
            rate = 1 + par("driftPpm").doubleValue() * 1e-6;
            if (!(rate >= .9 && rate <= 1.1))
                throw cRuntimeError("Invalid UWAN schedule rate");
            period = SimTime(par("period")) / rate;
            margin = par("listenMargin");
            guard = par("guard");
            auto delay = SimTime(par("maxPropagation"));
            auto size = par("domainSize").intValue();
            if (size < 1 || size > 1024 || delay < 0 || margin <= 0 || guard < 0 || airtime <= 0 ||
                    period / size <= airtime + delay + 2 * margin || SimTime(par("phase")) < 0 ||
                    SimTime(par("phase")) / rate >= period || SimTime(par("joinTime")) < 0)
                throw cRuntimeError("UWAN domain cannot accommodate the configured timing");
            if (isUp())
                start();
        }
    }

    void configureNetworkInterface() override
    {
        networkInterface->setDatarate(par("bitrate"));
        networkInterface->setMacAddress(address);
        networkInterface->setInterfaceToken(address.formInterfaceIdentifier());
        networkInterface->setMtu(mtu);
        networkInterface->setBroadcast(true);
        networkInterface->setMulticast(false);
    }

    void start()
    {
        if (running)
            return;
        running = true;
        cycle = 0;
        join = simTime() + SimTime(par("joinTime"));
        setupEnd = join + period;
        nextTx = join + SimTime(par("phase")) / rate;
        txEnd = listenUntil = simTime();
        radio->setRadioMode(join > simTime() ? IRadio::RADIO_MODE_SLEEP : IRadio::RADIO_MODE_RECEIVER);
        scheduleAt(join, timer);
    }

    // Search at most one extra cycle. A new SYNC announces a changed
    // slot before using it. Keep the old phase if no protected slot fits.
    simtime_t nextDelay() const
    {
        if (guard == 0)
            return period;
        auto requested = simTime() + period;
        auto candidate = requested;
        while (candidate < requested + period) {
            auto end = candidate;
            for (const auto& [peer, n] : neighbors) {
                auto rx = n.arrival;
                auto m = (n.missed ? 2 : 1) * margin + guard;
                if (rx + airtime + m <= candidate)
                    rx += n.interval * (1 + (candidate - rx - airtime - m).raw() / n.interval.raw());
                if (candidate + airtime + m > rx)
                    end = std::max(end, rx + airtime + m);
            }
            if (end == candidate)
                return candidate - simTime();
            candidate = end;
        }
        return period;
    }

    void transmit(Type kind, simtime_t interval, Packet *payload = nullptr)
    {
        MemoryOutputStream out;
        out.writeUint8(1);
        out.writeUint8(kind);
        out.writeMacAddress(address);
        out.writeUint64Be((interval * rate).raw());
        std::vector<MacAddress> missing;
        for (const auto& [peer, n] : neighbors)
            if (n.missed && missing.size() < 4)
                missing.push_back(peer);
        out.writeUint8(missing.size());
        for (auto peer : missing)
            out.writeMacAddress(peer);
        out.writeByteRepeatedly(0, 6 * (4 - missing.size()));
        int size = payload ? payload->getDataLength().get<B>() : 0;
        out.writeUint16Be(size);
        if (payload)
            out.writeBytes(payload->peekDataAsBytes()->getBytes());
        out.writeByteRepeatedly(0, mtu - size);
        out.writeUint32Be(crc32_iso_hdlc(out.getData()));
        auto frame = new Packet(kind == DATA ? "UWAN data" : kind == HELLO ? "UWAN hello" : "UWAN sync");
        frame->insertAtFront(makeShared<BytesChunk>(out.getData()));
        frame->addTag<PacketProtocolTag>()->setProtocol(&uwanProtocol);
        radio->setRadioMode(IRadio::RADIO_MODE_TRANSMITTER);
        txEnd = simTime() + airtime;
        sendDown(frame);
        EV_INFO << "UWAN tx " << simTime().raw() << " " << address << " " << kind << " " << airtime.raw() << endl;
    }

    void handleUpperPacket(Packet *packet) override
    {
        std::unique_ptr<Packet> owner(packet);
        if (packet->getTag<PacketProtocolTag>()->getProtocol() != &Protocol::ipv4 || packet->getDataLength() > B(mtu)
                || packet->getDataLength().get<b>() % 8 || packet->getDataLength() == B(0))
            throw cRuntimeError("UWAN requires a byte-aligned network packet within the MTU");
        transmit(DATA, nextTx - simTime(), packet);
    }

    void handleSelfMessage(cMessage *) override
    {
        auto now = simTime();
        if (now == nextTx) {
            auto interval = nextDelay();
            nextTx += interval;
            if (interval != period)
                moved++;
            if (cycle++ != par("silentCycle").intValue()) {
                if (interval == period && now >= setupEnd && canDequeuePacket())
                    handleUpperPacket(dequeuePacket());
                else
                    transmit(SYNC, interval);
                listenUntil = txEnd + 2 * SimTime(par("maxPropagation")) + airtime + SimTime(21, SIMTIME_MS);
            }
        }
        if (hello && now == *hello) {
            hello.reset();
            if (txEnd <= now && nextTx > now + airtime)
                transmit(HELLO, nextTx - now);
        }
        update();
    }

    void update()
    {
        auto now = simTime();
        auto next = nextTx;
        auto consider = [&](simtime_t when) { if (when > now) next = std::min(next, when); };
        consider(txEnd);
        consider(setupEnd);
        consider(listenUntil);
        if (hello)
            consider(*hello);
        bool awake = now < setupEnd || now < listenUntil;
        for (auto it = neighbors.begin(); it != neighbors.end();) {
            auto& n = it->second;
            auto m = n.missed ? 2 * margin : margin;
            if (now >= n.arrival + airtime + m) {
                missed++;
                if (n.missed) {
                    it = neighbors.erase(it);
                    forgotten++;
                    continue;
                }
                n.missed = true;
                n.arrival += n.interval;
                m = 2 * margin;
            }
            consider(n.arrival - m);
            consider(n.arrival + airtime + m);
            awake |= now >= n.arrival - m;
            ++it;
        }
        if (now >= txEnd)
            radio->setRadioMode(awake ? IRadio::RADIO_MODE_RECEIVER : IRadio::RADIO_MODE_SLEEP);
        rescheduleAt(next, timer);
    }

    void handleLowerPacket(Packet *packet) override
    {
        std::unique_ptr<Packet> owner(packet);
        auto tag = packet->findTag<PacketProtocolTag>();
        if (packet->hasBitError() || !tag || tag->getProtocol() != &uwanProtocol ||
                packet->getDataLength() != B(HEADER + mtu + CRC) || simTime() < join)
            return;
        auto chunk = packet->peekDataAsBytes();
        const auto& bytes = chunk->getBytes();
        MemoryInputStream in(bytes);
        if (in.readUint8() != 1)
            return;
        int kind = in.readUint8();
        auto peer = in.readMacAddress();
        auto interval = in.readUint64Be();
        int count = in.readUint8();
        bool requested = false;
        for (int i = 0; i < 4; i++) {
            auto target = in.readMacAddress();
            requested |= i < count && target == address;
        }
        int size = in.readUint16Be();
        in.seek(B(HEADER + mtu));
        if (kind > HELLO || count > 4 || peer == address || peer.isMulticast() || peer.isUnspecified() ||
                interval == 0 || interval > uint64_t(period.raw()) * 3 || size > mtu || (kind == DATA) != (size > 0) ||
                in.readUint32Be() != crc32_iso_hdlc(bytes.data(), bytes.size() - CRC))
            return;
        auto delay = SimTime::fromRaw(interval) / rate;
        if (delay <= airtime)
            return;
        neighbors[peer] = {simTime() - airtime + delay, kind == HELLO ? period : delay};
        if (kind == HELLO)
            replies++;
        else if (requested || (join > 0 && simTime() < setupEnd))
            hello = simTime() + SimTime(uniform(.01, .02));
        if (kind == DATA) {
            auto data = new Packet("UWAN payload");
            data->insertAtFront(packet->peekDataAt(B(HEADER), B(size)));
            auto mac = data->addTag<MacAddressInd>();
            mac->setSrcAddress(peer);
            mac->setDestAddress(MacAddress::BROADCAST_ADDRESS);
            data->addTag<InterfaceInd>()->setInterfaceId(networkInterface->getInterfaceId());
            data->addTag<PacketProtocolTag>()->setProtocol(&Protocol::ipv4);
            data->addTag<DispatchProtocolReq>()->setProtocol(&Protocol::ipv4);
            sendUp(data);
        }
        update();
    }

    void stop()
    {
        running = false;
        cancelEvent(timer);
        neighbors.clear();
        hello.reset();
    }

    void handleStartOperation(LifecycleOperation *op) override { MacProtocolBase::handleStartOperation(op); if (period > 0) start(); }
    void handleStopOperation(LifecycleOperation *op) override { stop(); MacProtocolBase::handleStopOperation(op); }
    void handleCrashOperation(LifecycleOperation *op) override { stop(); MacProtocolBase::handleCrashOperation(op); }
    using cListener::finish;
    void finish() override
    {
        recordScalar("missed", missed);
        recordScalar("forgotten", forgotten);
        recordScalar("helloReceived", replies);
        recordScalar("rescheduled", moved);
        recordScalar("schedules", neighbors.size());
    }

  public:
    ~ObservatoryViiiUwanIpv4() override { cancelAndDelete(timer); }
    queueing::IPassivePacketSource *getProvider(const cGate *gate) override
        { return gate->getId() == upperLayerInGateId ? txQueue.get() : nullptr; }
    void handleCanPullPacketChanged(const cGate *) override {}
    void handlePullPacketProcessed(Packet *, const cGate *, bool) override
        { throw cRuntimeError("UWAN requires whole packets"); }
};

Define_Module(ObservatoryViiiUwanIpv4);

} // namespace inet

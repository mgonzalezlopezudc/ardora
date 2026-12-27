// SPDX-License-Identifier: LGPL-3.0-or-later
#include "ardora/networklayer/oceanrouting/OceanPolicy.h"
#include "ardora/applications/oceanaccess/MuSyncFit.h"
#include "ardora/linklayer/oceanmac/OceanService.h"

#include "inet/clock/model/SettableClock.h"
#include "inet/common/IProtocolRegistrationListener.h"
#include "inet/common/MemoryInputStream.h"
#include "inet/common/MemoryOutputStream.h"
#include "inet/common/ProtocolTag_m.h"
#include "inet/common/packet/chunk/BytesChunk.h"
#include "inet/linklayer/common/InterfaceTag_m.h"
#include "inet/linklayer/common/MacAddressTag_m.h"
#include "inet/networklayer/common/NetworkInterface.h"

namespace inet {

class NativeOceanRouting : public cSimpleModule, public IOceanService, private MuSyncFit
{
    using Id = ocean::Id;
    using Key = ocean::Key;
    using Window = ocean::Window;
    enum Kind { BEACON = 1, DATA, RECEIPT, PROBE, REPLY, FIT, GROUP };
    static constexpr int DATA_HEADER = 48, BEACON_HEADER = 37, COMMON = 14;
    struct Route {
        uint32_t sequence = 0;
        int hops = 0, direction = 0;
        simtime_t until;
    };
    struct Neighbor {
        MacAddress mac;
        simtime_t stamp;
        double depth, energy;
        Route route;
        std::set<Id> heard;
    };
    struct Data {
        Id origin;
        uint32_t epoch, sequence, window, offered;
        int hops;
        double ratio;
        simtime_t until;
        std::vector<uint8_t> payload;

        Key key() const { return {origin, epoch, sequence}; }
    };
    struct State {
        simtime_t until;
        bool suppressed = false, transmitted = false;
        cMessage *hold = nullptr;
    };
    NetworkInterface *nic = nullptr;
    SettableClock *clock = nullptr;
    cMessage *beacon = nullptr, *probe = nullptr;
    Id id = 0, reference = 0;
    bool eedbr = false, sink = false;
    simtime_t neighborLife, duplicateLife, slot, validUntil;
    uint32_t serial = 0, epoch = 0, sequence = 0, sample = 0, lastFit = 0;
    int delivered = 0, rejected = 0, suppressed = 0, updates = 0, receipts = 0;
    double compensation = 0;
    std::map<Id, Neighbor> neighbors;
    std::map<Key, State> seen;
    std::map<cMessage *, Data> pending;
    std::map<Window, ocean::Feedback> feedback;
    std::map<Id, std::vector<Exchange>> history;
    std::map<Id, uint32_t> replied;
    uint64_t departure = 0;

    double depth() const { return par("depth").doubleValue(); }
    double energy() const { return par("energyFraction").doubleValue(); }
    int numInitStages() const override { return NUM_INIT_STAGES; }

    void initialize(int stage) override
    {
        if (stage == INITSTAGE_LOCAL) {
            registerProtocol(oceanProtocol, gate("ifOut"), gate("ifIn"));
            auto validId = [&](const char *name) { auto n = par(name).intValue(); return n > 0 && n <= UINT32_MAX; };
            auto probability = par("receptionProbability").doubleValue();
            if (!validId("nodeId") || !validId("epoch") || !validId("windowSize") ||
                    (par("referenceId").intValue() && !validId("referenceId")) ||
                    par("maxHops").intValue() < 1 || par("maxHops").intValue() > 255 ||
                    par("maxPayload").intValue() < 1 || par("maxPayload").intValue() > 65535 ||
                    !(probability > 0 && probability <= 1))
                throw cRuntimeError("Invalid native routing configuration");
            for (auto name : {"neighborLifetime", "routeLifetime", "duplicateLifetime", "packetLifetime",
                    "holdSlot", "beaconInterval", "clockLifetime", "probeSpacing", "residualLimit"})
                if (SimTime(par(name)) <= 0)
                    throw cRuntimeError("Invalid native routing timer %s", name);
            id = par("nodeId").intValue();
            epoch = par("epoch").intValue();
            sink = par("sink");
            eedbr = par("policy").stdstringValue() == "eedbr";
            neighborLife = par("neighborLifetime");
            duplicateLife = par("duplicateLifetime");
            slot = par("holdSlot");
            reference = par("referenceId").intValue();
            if (reference)
                clock = check_and_cast<SettableClock *>(getModuleByPath("^.clock"));
            nic = check_and_cast<NetworkInterface *>(getModuleByPath("^.wlan[0]"));
        }
        else if (stage == INITSTAGE_NETWORK_LAYER) {
            auto mac = nic->getSubmodule("mac");
            std::string type = mac->getNedTypeName();
            if (!nic->isBroadcast() || (type != "ardora.linklayer.oceanmac.RMac" && type != "ardora.linklayer.oceanmac.Uwan") ||
                    !*mac->par("serviceModule").stringValue() || mac->getModuleByPath(mac->par("serviceModule")) != this ||
                    (mac->hasPar("useLocalClock") && mac->par("useLocalClock").boolValue() && !reference))
                throw cRuntimeError("Native routing requires group delivery, overhearing and compatible clock discovery");
            auto capacity = par("maxCandidates").intValue();
            if (capacity < 1 || capacity > 32 || nic->getMtu() < BEACON_HEADER + 32 * 4 ||
                    nic->getMtu() < DATA_HEADER + capacity * 4 + par("maxPayload").intValue())
                throw cRuntimeError("Native routing header and full candidate list exceed MTU");
            beacon = new cMessage("route advertisement");
            scheduleAt(SimTime(par("firstBeacon")), beacon);
            if (reference == id) {
                probe = new cMessage("clock discovery");
                scheduleAt(SimTime(par("firstProbe")), probe);
            }
        }
    }

    void prune()
    {
        for (auto it = neighbors.begin(); it != neighbors.end();)
            if (it->second.stamp + neighborLife <= simTime())
                it = neighbors.erase(it);
            else
                ++it;
        for (auto it = seen.begin(); it != seen.end();)
            if (it->second.until <= simTime() && !it->second.hold)
                it = seen.erase(it);
            else
                ++it;
    }

    // Only the sender's own pressure and received observations participate.
    Route route() const
    {
        if (sink)
            return {serial, 0, 1, simTime() + SimTime(par("routeLifetime"))};
        Route best;
        for (const auto& [peer, n] : neighbors) {
            const auto& r = n.route;
            if (n.energy <= 0 || !r.direction || r.until <= simTime() || r.hops >= 254 || n.depth == depth())
                continue;
            int direction = n.depth < depth() ? 1 : -1;
            if (r.sequence > best.sequence || (r.sequence == best.sequence &&
                    (r.hops + 1 < best.hops || (r.hops + 1 == best.hops && direction > best.direction))))
                best = {r.sequence, r.hops + 1, direction, r.until};
        }
        return best;
    }

    std::vector<Id> candidates()
    {
        prune();
        auto r = route();
        std::vector<Id> order;
        for (const auto& [peer, n] : neighbors) {
            bool eligible = eedbr ? n.depth < depth() :
                    r.direction && n.route.sequence == r.sequence && n.route.hops + 1 == r.hops &&
                    (n.depth - depth()) * r.direction < 0 && n.route.until > simTime();
            if (eligible && n.energy > 0)
                order.push_back(peer);
        }
        std::sort(order.begin(), order.end(), [&](Id a, Id b) {
            auto& x = neighbors.at(a);
            auto& y = neighbors.at(b);
            if (eedbr && x.energy != y.energy)
                return x.energy > y.energy;
            if (x.depth != y.depth)
                return !eedbr && r.direction < 0 ? x.depth > y.depth : x.depth < y.depth;
            return a < b;
        });
        if (eedbr || order.size() < 2)
            return order;
        // Score one mutually hearing cluster per seed, without peer coordinates.
        std::vector<Id> best;
        double score = -1;
        double probability = par("receptionProbability");
        for (auto seed : order) {
            std::vector<Id> cluster;
            double progress = 0, remaining = 1;
            for (auto peer : order) {
                auto mutual = [&](Id other) {
                    return other == peer || (neighbors.at(peer).heard.count(other) && neighbors.at(other).heard.count(peer));
                };
                if (mutual(seed) && std::all_of(cluster.begin(), cluster.end(), mutual)) {
                    cluster.push_back(peer);
                    progress += remaining * probability * std::abs(neighbors.at(peer).depth - depth());
                    remaining *= 1 - probability;
                }
            }
            if (progress > score) {
                score = progress;
                best = cluster;
            }
        }
        return best;
    }

    void header(MemoryOutputStream& out, Kind kind)
    {
        out.writeUint8(1);
        out.writeUint8(kind);
        out.writeUint32Be(id);
        out.writeUint64Be(simTime().raw());
    }

    void enqueue(MemoryOutputStream& out, MacAddress to = MacAddress::BROADCAST_ADDRESS)
    {
        if (out.getData().size() > size_t(nic->getMtu()))
            throw cRuntimeError("Native packet exceeds MTU");
        auto packet = new Packet("ocean service");
        packet->insertAtFront(makeShared<BytesChunk>(out.getData()));
        packet->addTag<PacketProtocolTag>()->setProtocol(&oceanProtocol);
        packet->addTag<InterfaceReq>()->setInterfaceId(nic->getInterfaceId());
        packet->addTag<MacAddressReq>()->setDestAddress(to);
        send(packet, "ifOut");
    }

    void advertise()
    {
        prune();
        if (!(depth() >= 0 && depth() <= 20000 && energy() >= 0 && energy() <= 1))
            throw cRuntimeError("Invalid pressure or residual energy observation");
        if (sink)
            ++serial;
        auto r = route();
        MemoryOutputStream out;
        header(out, BEACON);
        out.writeUint32Be(std::llround(depth() * 1000));
        out.writeUint32Be(std::llround(energy() * 1e6));
        out.writeUint32Be(r.sequence);
        out.writeUint8(r.hops);
        out.writeUint8(r.direction + 1);
        out.writeUint64Be(r.until.raw());
        out.writeUint8(neighbors.size());
        for (auto& [peer, n] : neighbors)
            out.writeUint32Be(peer);
        enqueue(out);
    }

    void forward(const Data& d)
    {
        auto list = candidates();
        auto it = seen.find(d.key());
        if (energy() <= 0 || !d.hops || d.until <= simTime() || it == seen.end() || it->second.suppressed || list.empty()) {
            rejected++;
            EV_INFO << "OCEAN rejected " << id << " " << d.sequence << " " << simTime() << endl;
            return;
        }
        EV_INFO << "OCEAN eligible " << id << " " << neighbors.size() << " " << list.size() << endl;
        if (list.size() > size_t(par("maxCandidates").intValue()))
            list.resize(par("maxCandidates").intValue());
        auto budget = (std::min(d.until, it->second.until) - simTime()).raw();
        while (!list.empty() && !ocean::admitted(list.size() - 1, eedbr, slot.raw(), budget))
            list.pop_back();
        if (list.empty()) {
            rejected++;
            return;
        }
        MemoryOutputStream out;
        header(out, DATA);
        out.writeUint32Be(d.origin);
        out.writeUint32Be(d.epoch);
        out.writeUint32Be(d.sequence);
        out.writeUint32Be(d.window);
        out.writeUint32Be(d.offered);
        out.writeUint8(d.hops - 1);
        out.writeUint32Be(std::llround(d.ratio * 1e6));
        out.writeUint64Be(d.until.raw());
        out.writeUint8(list.size());
        for (auto peer : list)
            out.writeUint32Be(peer);
        out.writeBytes(d.payload);
        enqueue(out, neighbors.at(list.front()).mac);
    }

    void offer(Packet *packet)
    {
        if (packet->getDataLength() > B(par("maxPayload").intValue()) || packet->getDataLength().get<b>() % 8 ||
                !packet->getDataLength().get<b>())
            throw cRuntimeError("Native payload exceeds configured size or alignment");
        auto boot = par("epoch").intValue();
        if (boot < epoch || boot > UINT32_MAX)
            throw cRuntimeError("Invalid boot epoch");
        if (boot != epoch) {
            epoch = boot;
            sequence = 0;
        }
        if (++sequence == 0)
            throw cRuntimeError("Advance epoch before sequence reuse");
        uint32_t size = par("windowSize").intValue();
        uint32_t window = (sequence - 1) / size;
        auto& current = feedback[{id, epoch, window}];
        auto ratio = current.offers ? current.ratio() : window ? feedback.at({id, epoch, window - 1}).ratio() : 1.;
        current.offers++;
        Data d{id, epoch, sequence, window, current.offers, int(par("maxHops").intValue()), ratio,
                simTime() + SimTime(par("packetLifetime")), packet->peekDataAsBytes()->getBytes()};
        seen[d.key()] = {simTime() + duplicateLife};
        forward(d);
    }

    void report(Id source, uint32_t boot, uint32_t window, uint32_t count, uint32_t ordinal, int hops)
    {
        auto& f = feedback[{source, boot, window}];
        if (!f.merge(count, ordinal))
            return;
        if (source == id) {
            receipts++;
            EV_INFO << "OCEAN feedback " << id << " " << boot << " " << window << " " << f.receipts.size()
                    << " " << f.offers << endl;
        }
        else if (hops > 0) {
            MemoryOutputStream out;
            header(out, RECEIPT);
            for (auto value : {source, boot, window, count, ordinal})
                out.writeUint32Be(value);
            out.writeUint8(hops - 1);
            enqueue(out);
        }
    }

    void receiveData(MemoryInputStream& in, size_t length)
    {
        Data d{};
        d.origin = in.readUint32Be();
        d.epoch = in.readUint32Be();
        d.sequence = in.readUint32Be();
        d.window = in.readUint32Be();
        d.offered = in.readUint32Be();
        d.hops = in.readUint8();
        d.ratio = in.readUint32Be() / 1e6;
        d.until = SimTime::fromRaw(in.readUint64Be());
        unsigned count = in.readUint8();
        if (!d.origin || !d.epoch || !d.sequence || !d.offered || d.ratio > 1 || d.until <= simTime() ||
                count > 32 || !count || length <= DATA_HEADER + 4 * count)
            return;
        unsigned rank = count;
        for (unsigned i = 0; i < count; ++i)
            if (in.readUint32Be() == id)
                rank = i;
        auto it = seen.find(d.key());
        if (it != seen.end()) {
            auto& state = it->second;
            if (!state.transmitted && !state.suppressed && d.origin != id && !sink && (!eedbr || uniform(0, 1) < d.ratio)) {
                state.suppressed = true;
                suppressed++;
                if (state.hold) {
                    pending.erase(state.hold);
                    cancelAndDelete(state.hold);
                    state.hold = nullptr;
                }
            }
            return;
        }
        auto lifetime = std::min(duplicateLife, d.until - simTime());
        if (rank == count || !ocean::admitted(rank, eedbr, slot.raw(), lifetime.raw()) || energy() <= 0)
            return;
        in.readBytes(d.payload, B(length - DATA_HEADER - 4 * count));
        auto& state = seen[d.key()];
        state.until = simTime() + lifetime;
        if (sink) {
            delivered++;
            auto packet = new Packet("native ocean delivery");
            packet->insertAtFront(makeShared<BytesChunk>(d.payload));
            if (gate("payloadOut")->isConnected())
                send(packet, "payloadOut");
            else
                delete packet;
            if (eedbr)
                report(d.origin, d.epoch, d.window, d.offered, d.offered, par("maxHops"));
            return;
        }
        if (!d.hops)
            return;
        auto delay = rank && eedbr ? slot * (int64_t(1) << rank) + slot * (1 - energy()) : slot * int(rank);
        state.hold = new cMessage("forwarding hold");
        state.hold->setSchedulingPriority(10);
        pending.emplace(state.hold, d);
        scheduleAfter(delay, state.hold);
        EV_INFO << "OCEAN hold " << id << " " << rank << " " << delay << endl;
    }

    void sync(Kind kind, Id peer, uint64_t stamp, MemoryInputStream& in)
    {
        auto number = in.readUint32Be();
        auto target = in.readUint32Be();
        auto a = in.readUint64Be();
        auto b = in.readUint64Be();
        auto local = clock->getClockTime().raw();
        auto seconds = [](uint64_t t) { return SimTime::fromRaw(t).dbl(); };
        if (kind == PROBE && peer == reference && number > sample) {
            sample = number;
            sendClock(REPLY, reference, local, 0);
        }
        else if (kind == REPLY && id == reference && target == id && number == sample && number > replied[peer]) {
            replied[peer] = number;
            auto& series = history[peer];
            series.push_back({seconds(departure), seconds(a), seconds(stamp), seconds(local)});
            if (series.size() == 3) {
                auto fit = estimateFit(series);
                series.clear();
                if (fit.rate >= .99 && fit.rate <= 1.01 && fit.residual <= par("residualLimit").doubleValue())
                    sendClock(FIT, peer, std::llround(fit.rate * 1e12), std::llround(fit.offset * 1e9));
            }
        }
        else if (kind == FIT && peer == reference && target == id && number == sample && number > lastFit) {
            double rate = a * 1e-12;
            if (!(rate >= .99 && rate <= 1.01))
                return;
            double corrected = (seconds(local) - int64_t(b) * 1e-9) / rate;
            if (corrected < 0 || corrected > SimTime::getMaxTime().dbl())
                return;
            compensation = ((1 + compensation / 1e6) / rate - 1) * 1e6;
            clock->setClockTime(SIMTIME_AS_CLOCKTIME(SimTime(corrected)), ppm(compensation), false);
            lastFit = number;
            updates++;
            validUntil = simTime() + SimTime(par("clockLifetime"));
            EV_INFO << "OCEAN fit " << id << " " << simTime().raw() << " " << validUntil.raw() << " " << compensation << endl;
        }
    }

    void sendClock(Kind kind, Id target, uint64_t a, uint64_t b)
    {
        MemoryOutputStream out;
        header(out, kind);
        out.writeUint32Be(sample);
        out.writeUint32Be(target);
        out.writeUint64Be(a);
        out.writeUint64Be(b);
        enqueue(out);
    }

    void receivePacket(Packet *packet)
    {
        auto chunk = packet->peekDataAsBytes();
        auto& bytes = chunk->getBytes();
        if (bytes.size() < COMMON)
            return;
        MemoryInputStream in(bytes);
        if (in.readUint8() != 1)
            return;
        auto kind = Kind(in.readUint8());
        Id peer = in.readUint32Be();
        auto stamp = in.readUint64Be();
        if (!peer || peer == id)
            return;
        prune();
        if (kind == BEACON && bytes.size() >= BEACON_HEADER) {
            Neighbor n;
            n.mac = packet->getTag<MacAddressInd>()->getSrcAddress();
            n.stamp = SimTime::fromRaw(stamp);
            n.depth = in.readUint32Be() / 1000.;
            n.energy = in.readUint32Be() / 1e6;
            n.route.sequence = in.readUint32Be();
            n.route.hops = in.readUint8();
            n.route.direction = int(in.readUint8()) - 1;
            n.route.until = SimTime::fromRaw(in.readUint64Be());
            auto count = in.readUint8();
            if (count > 32 || bytes.size() != BEACON_HEADER + 4u * count || n.energy > 1 || n.route.direction > 1 ||
                    n.stamp > simTime() || n.stamp + neighborLife <= simTime() ||
                    (neighbors.count(peer) && neighbors.at(peer).stamp >= n.stamp))
                return;
            for (int i = 0; i < count; ++i)
                n.heard.insert(in.readUint32Be());
            neighbors[peer] = n;
            ocean::trim(neighbors);
            EV_INFO << "OCEAN neighbor " << id << " " << peer << " " << n.depth << " " << n.energy << " " << n.stamp << endl;
        }
        else if (kind == GROUP && bytes.size() > COMMON && gate("groupOut")->isConnected()) {
            auto group = new Packet("native group delivery");
            group->insertAtBack(packet->peekDataAt(B(2), B(4)));
            group->insertAtBack(packet->peekDataAt(B(COMMON), B(bytes.size() - COMMON)));
            send(group, "groupOut");
        }
        else if (kind == DATA && bytes.size() >= DATA_HEADER)
            receiveData(in, bytes.size());
        else if (kind == RECEIPT && eedbr && bytes.size() == COMMON + 21) {
            auto source = in.readUint32Be();
            auto boot = in.readUint32Be();
            auto window = in.readUint32Be();
            auto count = in.readUint32Be();
            auto ordinal = in.readUint32Be();
            report(source, boot, window, count, ordinal, in.readUint8());
        }
        else if (reference && kind >= PROBE && kind <= FIT && bytes.size() == COMMON + 24)
            sync(kind, peer, stamp, in);
    }

    void handleMessage(cMessage *msg) override
    {
        if (msg == beacon) {
            advertise();
            scheduleAfter(SimTime(par("beaconInterval")), beacon);
        }
        else if (msg == probe) {
            sample++;
            sendClock(PROBE, 0, 0, 0);
            scheduleAfter(SimTime(par("probeSpacing")), probe);
        }
        else if (msg->isSelfMessage()) {
            auto data = pending.at(msg);
            pending.erase(msg);
            seen.at(data.key()).hold = nullptr;
            delete msg;
            forward(data);
        }
        else {
            std::unique_ptr<Packet> owner(check_and_cast<Packet *>(msg));
            if (msg->arrivedOn("groupIn")) {
                if (owner->getDataLength().get<b>() % 8 || owner->getDataLength() == B(0))
                    throw cRuntimeError("Native group payload must contain whole bytes");
                MemoryOutputStream out;
                header(out, GROUP);
                out.writeBytes(owner->peekDataAsBytes()->getBytes());
                enqueue(out);
            }
            else if (msg->arrivedOn("payloadIn"))
                offer(owner.get());
            else
                receivePacket(owner.get());
        }
    }

    bool clockReady() const override
    {
        return !reference || reference == id || simTime() < validUntil;
    }

    bool prepareDeparture(Packet *packet) override
    {
        Enter_Method("check native departure");
        auto bytes = packet->peekDataAsBytes()->getBytes();
        auto kind = Kind(bytes.at(1));
        if (kind == DATA) {
            MemoryInputStream in(bytes);
            in.seek(B(COMMON));
            Key key{in.readUint32Be(), in.readUint32Be(), in.readUint32Be()};
            in.seek(B(DATA_HEADER - 1));
            auto count = in.readUint8();
            auto list = candidates();
            auto it = seen.find(key);
            in.seek(B(DATA_HEADER - 9));
            auto until = SimTime::fromRaw(in.readUint64Be());
            bool valid = until > simTime() && it != seen.end() && !it->second.suppressed && energy() > 0;
            in.seek(B(DATA_HEADER));
            for (int i = 0; i < count; i++) {
                auto peer = in.readUint32Be();
                valid &= std::find(list.begin(), list.end(), peer) != list.end();
            }
            if (!valid) {
                rejected++;
                return false;
            }
            it->second.transmitted = true;
        }
        else if (kind == PROBE || kind == REPLY) {
            auto stamp = clock->getClockTime().raw();
            if (kind == PROBE)
                departure = stamp;
            for (int i = 0; i < 8; i++)
                bytes[6 + i] = stamp >> (56 - 8 * i);
            packet->replaceData(makeShared<BytesChunk>(bytes));
        }
        EV_INFO << "OCEAN tx " << id << " " << kind << " " << simTime().raw() << " " << bytes.size() << endl;
        return true;
    }

    void finish() override
    {
        recordScalar("neighbors", neighbors.size());
        recordScalar("delivered", delivered);
        recordScalar("rejected", rejected);
        recordScalar("suppressed", suppressed);
        recordScalar("updates", updates);
        recordScalar("receipts", receipts);
        recordScalar("clockReady", clockReady());
    }

  public:
    ~NativeOceanRouting() override
    {
        cancelAndDelete(beacon);
        cancelAndDelete(probe);
        for (auto& [timer, d] : pending)
            cancelAndDelete(timer);
    }
};

Define_Module(NativeOceanRouting);

} // namespace inet

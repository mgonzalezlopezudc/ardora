// SPDX-License-Identifier: LGPL-3.0-or-later
#include <algorithm>
#include <cmath>
#include <map>
#include <memory>
#include <sstream>
#include <set>
#include <string>
#include <vector>

#include "inet/applications/base/ApplicationBase.h"
#include "inet/common/ModuleAccess.h"
#include "inet/common/packet/chunk/BytesChunk.h"
#include "inet/linklayer/common/InterfaceTag_m.h"
#include "inet/mobility/contract/IMobility.h"
#include "inet/networklayer/common/NetworkInterface.h"
#include "inet/networklayer/contract/IInterfaceTable.h"
#include "inet/power/contract/IEpEnergyStorage.h"
#include "inet/transportlayer/contract/udp/UdpSocket.h"

namespace inet {

// Application-level anycast over one-hop UDP broadcasts, not an IP routing protocol.
class OceanRouting : public ApplicationBase, public UdpSocket::ICallback
{
    struct Neighbor { double depth, energy, routeUntil; int seq, hops, direction; simtime_t until; Coord position; std::set<int> links; };
    struct Data { int origin, sequence, hops; double ratio; std::vector<int> candidates; std::vector<uint8_t> payload; };
    using Key = std::pair<int, int>;
    struct Pending { Data data; cMessage *timer; };
    UdpSocket socket;
    IMobility *mobility = nullptr;
    power::IEpEnergyStorage *storage = nullptr;
    int id = 0, interfaceId = -1, mtu = 0, seq = 0, hops = 0, direction = 0, nextDirection = 0;
    int generated = 0, delivered = 0, forwarded = 0, suppressed = 0, noRoute = 0, duplicates = 0;
    int feedbackSent = 0, feedbackReceived = 0; double deliveryRatio = 1;
    std::map<int, int> feedbackSequence, sinkCounts;
    double routeUntil = 0, initialEnergy = 0;
    bool active = false, started = false, sink = false, origin = false;
    std::string policy;
    cMessage *beacon = nullptr, *traffic = nullptr, *duplicate = nullptr;
    Data lastTraffic{};
    std::map<int, Neighbor> neighbors;
    std::map<Key, simtime_t> seen;
    std::map<Key, Pending> pending;
    std::map<cMessage *, std::string> feedbackQueue;

    double depth() const { return par("depthOffset").doubleValue() - mobility->getCurrentPosition().z; }
    double energy() const { return storage->getResidualEnergyCapacity().get(); }
    void prune() {
        for (auto i = neighbors.begin(); i != neighbors.end(); )
            if (i->second.until <= simTime()) i = neighbors.erase(i); else ++i;
        for (auto i = seen.begin(); i != seen.end(); )
            if (i->second <= simTime()) i = seen.erase(i); else ++i;
    }
    bool remember(Key key) {
        prune();
        if (seen.count(key)) return false;
        if ((int)seen.size() >= par("maxSeen").intValue()) {
            auto oldest = std::min_element(seen.begin(), seen.end(), [](const auto& a, const auto& b) { return a.second < b.second; });
            seen.erase(oldest);
        }
        seen[key] = simTime() + par("seenLifetime").doubleValue();
        return true;
    }
    void updateRoute() {
        if (sink) { hops = 0; direction = 1; nextDirection = 1; return; }
        prune();
        // Re-evaluate the freshest route every time, including expiry and motion.
        if (routeUntil <= simTime().dbl()) { seq = 0; hops = 0; }
        int bestSeq = -1, bestHops = 1000000, bestDir = 0, bestNext = 0;
        double bestUntil = 0;
        for (const auto& [peer, n] : neighbors) {
            if (n.seq <= 0 || n.hops < 0 || n.routeUntil <= simTime().dbl() || !n.direction || n.depth == depth()) continue;
            if (n.seq < seq || (n.seq == seq && n.hops + 1 > hops)) continue;
            int dir = n.depth < depth() ? 1 : -1;
            if (n.seq > bestSeq || (n.seq == bestSeq && (n.hops + 1 < bestHops ||
                    (n.hops + 1 == bestHops && dir > bestDir)))) {
                bestSeq = n.seq; bestHops = n.hops + 1; bestDir = dir; bestNext = n.direction; bestUntil = n.routeUntil;
            }
        }
        if (bestSeq >= 0) { seq = bestSeq; hops = bestHops; routeUntil = bestUntil; }
        direction = bestDir; nextDirection = bestNext;
    }
    void sendWire(const std::string& wire) {
        if (wire.size() + 28 > size_t(mtu)) throw cRuntimeError("OceanRouting frame exceeds interface MTU");
        auto packet = new Packet("oceanRouting");
        packet->insertAtBack(makeShared<BytesChunk>(std::vector<uint8_t>(wire.begin(), wire.end())));
        packet->addTag<InterfaceReq>()->setInterfaceId(interfaceId);
        socket.sendTo(packet, Ipv4Address::ALLONES_ADDRESS, 5981);
        EV_INFO << "ROUTING tx " << simTime() << " " << id << " " << wire << endl;
    }
    void sendBeacon() {
        updateRoute();
        if (sink) { ++seq; routeUntil = (simTime() + par("routeLifetime").doubleValue()).dbl(); }
        std::ostringstream s;
        s.precision(17);
        auto pos = mobility->getCurrentPosition();
        s << "B " << id << ' ' << depth() << ' ' << energy() << ' ' << seq << ' ' << hops << ' ' << direction << ' ' << routeUntil
          << ' ' << pos.x << ' ' << pos.y << ' ' << pos.z << ' ' << std::min<size_t>(32, neighbors.size());
        int emitted = 0;
        for (const auto& n : neighbors) { if (emitted++ == 32) break; s << ' ' << n.first; }
        sendWire(s.str());
    }
    void forward(Data data) {
        updateRoute();
        if (data.hops <= 0) { noRoute++; return; }
        std::vector<std::pair<int, Neighbor>> candidates;
        for (const auto& n : neighbors) {
            bool eligible = policy == "vapr" ? direction && n.second.direction == nextDirection && n.second.routeUntil > simTime().dbl() &&
                    (direction == 1 ? n.second.depth < depth() : n.second.depth > depth()) : n.second.depth < depth();
            if (eligible && n.second.energy > 0) candidates.push_back(n);
        }
        std::sort(candidates.begin(), candidates.end(), [&](const auto& a, const auto& b) {
            if (policy == "eedbr" && a.second.energy != b.second.energy) return a.second.energy > b.second.energy;
            if (a.second.depth != b.second.depth) return direction == -1 && policy == "vapr" ? a.second.depth > b.second.depth : a.second.depth < b.second.depth;
            return a.first < b.first;
        });
        if (candidates.empty()) { noRoute++; return; }
        if (policy == "vapr" && candidates.size() > 1) {
            // Pairwise geometry is idealized; advertised hearing sets constrain
            // cluster membership and expose hidden terminals.
            const double range = par("clusterRange").doubleValue();
            auto compatible = [&](const auto& a, const auto& b, double maxDistance) {
                return a.second.links.count(b.first) && b.second.links.count(a.first) &&
                       a.second.position.distance(b.second.position) < maxDistance;
            };
            std::vector<std::vector<std::pair<int, Neighbor>>> groups;
            std::vector<bool> assigned(candidates.size(), false);
            for (size_t i = 0; i < candidates.size(); ++i) if (!assigned[i]) {
                assigned[i] = true; groups.push_back({candidates[i]});
                for (size_t j = i + 1; j < candidates.size(); ++j)
                    if (!assigned[j] && compatible(candidates[i], candidates[j], range / 2) &&
                        std::all_of(groups.back().begin(), groups.back().end(), [&](const auto& x) { return compatible(x, candidates[j], range); })) {
                        assigned[j] = true; groups.back().push_back(candidates[j]);
                    }
            }
            for (auto& group : groups) for (const auto& n : candidates) {
                if (std::any_of(group.begin(), group.end(), [&](const auto& x) { return x.first == n.first; })) continue;
                if (std::all_of(group.begin(), group.end(), [&](const auto& x) { return compatible(x, n, range); })) group.push_back(n);
            }
            double best = -1; size_t bestGroup = 0;
            double probability = par("candidateReceptionProbability").doubleValue();
            for (size_t i = 0; i < groups.size(); ++i) {
                std::sort(groups[i].begin(), groups[i].end(), [&](const auto& a, const auto& b) {
                    return direction == 1 ? a.second.depth < b.second.depth : a.second.depth > b.second.depth;
                });
                double score = 0, remaining = 1;
                for (const auto& n : groups[i]) {
                    score += remaining * probability * std::abs(n.second.depth - depth());
                    remaining *= 1 - probability;
                }
                if (score > best) { best = score; bestGroup = i; }
            }
            candidates = groups[bestGroup];
        }
        // Bound packet size and work. A deterministic list replaces VAPR's Bloom filter.
        if (candidates.size() > 32) candidates.resize(32);
        std::ostringstream s;
        s << "D " << id << ' ' << data.origin << ' ' << data.sequence << ' ' << data.hops - 1 << ' ' << data.ratio << ' ' << candidates.size();
        for (const auto& n : candidates) s << ' ' << n.first;
        static const char digits[] = "0123456789abcdef";
        s << ' ' << data.payload.size() << ' ';
        if (data.payload.empty()) s << '-';
        for (auto byte : data.payload) s << digits[byte >> 4] << digits[byte & 15];
        sendWire(s.str());
        forwarded++;
    }
    void receiveWire(const std::string& wire) {
        std::istringstream s(wire); char type; int sender;
        if (!(s >> type >> sender) || sender < 1 || sender > 255 || sender == id) return;
        if (type == 'B') {
            Neighbor n; int dir;
            int count;
            if (!(s >> n.depth >> n.energy >> n.seq >> n.hops >> dir >> n.routeUntil >> n.position.x >> n.position.y >> n.position.z >> count) || !std::isfinite(n.depth) ||
                !std::isfinite(n.energy) || !std::isfinite(n.routeUntil) || n.energy < 0 || n.seq < 0 || n.hops < 0 ||
                n.hops > 255 || dir < -1 || dir > 1 || count < 0 || count > 32 ||
                !std::isfinite(n.position.x) || !std::isfinite(n.position.y) || !std::isfinite(n.position.z)) return;
            for (int i = 0, link; i < count; ++i) { if (!(s >> link) || link < 1 || link > 255) return; n.links.insert(link); }
            n.direction = dir; n.until = simTime() + par("neighborLifetime").doubleValue();
            neighbors[sender] = n;
            updateRoute();
        }
        else if (type == 'F') {
            int source, number, remaining; double ratio;
            if (!(s >> source >> number >> ratio >> remaining) || source < 1 || source > 255 || number < 1 ||
                !std::isfinite(ratio) || ratio < 0 || ratio > 1 || remaining < 0 || remaining > 255) return;
            if (feedbackSequence[source] >= number) return;
            feedbackSequence[source] = number; feedbackReceived++;
            if (source == id) deliveryRatio = ratio;
            else if (remaining > 0 && (int)feedbackQueue.size() < par("maxSeen").intValue()) {
                std::ostringstream f; f << "F " << id << ' ' << source << ' ' << number << ' ' << ratio << ' ' << remaining - 1;
                auto timer = new cMessage("routing feedback");
                feedbackQueue.emplace(timer, f.str());
                scheduleAt(simTime() + par("feedbackSlot").doubleValue() * id, timer);
            }
        }
        else if (type == 'D') {
            Data d; int count;
            if (!(s >> d.origin >> d.sequence >> d.hops >> d.ratio >> count) || d.origin < 1 || d.origin > 255 ||
                d.sequence < 1 || !std::isfinite(d.ratio) || d.ratio < 0 || d.ratio > 1 || d.hops < 0 || d.hops > par("maxHops").intValue() || count < 0 || count > 32) return;
            for (int i = 0, x; i < count; ++i) { if (!(s >> x) || x < 1 || x > 255) return; d.candidates.push_back(x); }
            int length; std::string hex;
            if (!(s >> length >> hex) || length < 0 || length > 192 ||
                (length == 0 ? hex != "-" : hex.size() != size_t(2 * length))) return;
            auto nibble = [](char c) -> int {
                if (c >= '0' && c <= '9') return c - '0';
                if (c >= 'a' && c <= 'f') return c - 'a' + 10;
                return -1;
            };
            for (int i = 0; i < length; ++i) {
                int a = nibble(hex[2 * i]), b = nibble(hex[2 * i + 1]);
                if (a < 0 || b < 0) return;
                d.payload.push_back(static_cast<uint8_t>(16 * a + b));
            }
            Key key{d.origin, d.sequence};
            auto p = pending.find(key);
            if (p != pending.end()) {
                if (policy != "eedbr" || uniform(0, 1) < p->second.data.ratio) {
                    cancelAndDelete(p->second.timer); pending.erase(p); suppressed++;
                }
                return;
            }
            auto i = std::find(d.candidates.begin(), d.candidates.end(), id);
            if (i == d.candidates.end()) return;
            if (!remember(key)) { duplicates++; return; }
            if (sink) {
                if (d.sequence == par("dropSinkSequence").intValue()) return;
                delivered++;
                if (gate("payloadOut")->isConnected()) {
                    auto packet = new Packet("oceanDelivery");
                    if (!d.payload.empty()) packet->insertAtBack(makeShared<BytesChunk>(d.payload));
                    send(packet, "payloadOut");
                }
                double ratio = std::min(1.0, double(++sinkCounts[d.origin]) / d.sequence);
                if (policy == "eedbr" && ratio < par("deliveryThreshold").doubleValue()) {
                    feedbackSequence[d.origin] = d.sequence;
                    std::ostringstream f; f << "F " << id << ' ' << d.origin << ' ' << d.sequence << ' ' << ratio << ' ' << par("maxHops").intValue();
                    sendWire(f.str()); feedbackSent++;
                }
                return;
            }
            if (!d.hops) { noRoute++; return; }
            if ((int)pending.size() >= par("maxSeen").intValue()) { noRoute++; return; }
            auto timer = new cMessage("routing hold");
            timer->setSchedulingPriority(10);
            int rank = i - d.candidates.begin();
            double fraction = 1.0 - std::min(1.0, energy() / initialEnergy);
            // EEDBR equation (1): energy term plus priority doubling by list position.
            double delay = rank == 0 ? 0 : par("holdSlot").doubleValue() *
                (policy == "eedbr" ? fraction + std::ldexp(1.0, rank) : rank);
            pending.emplace(key, Pending{d, timer});
            scheduleAt(simTime() + delay, timer);
        }
    }
    void cleanup() {
        active = false;
        cancelAndDelete(beacon); beacon = nullptr;
        cancelAndDelete(traffic); traffic = nullptr;
        cancelAndDelete(duplicate); duplicate = nullptr;
        for (auto& [key, p] : pending) cancelAndDelete(p.timer);
        pending.clear();
        for (auto& f : feedbackQueue) cancelAndDelete(f.first);
        feedbackQueue.clear();
    }
    void handleStartOperation(LifecycleOperation *) override {
        if (started) return;
        started = active = true;
        id = par("nodeId"); policy = par("policy").stdstringValue(); sink = par("sink"); origin = par("origin");
        if (id < 1 || id > 255 || (policy != "vapr" && policy != "eedbr" && policy != "dbr") ||
            par("beaconInterval").doubleValue() <= 0 || par("neighborLifetime").doubleValue() <= 0 ||
            par("routeLifetime").doubleValue() <= 0 || par("holdSlot").doubleValue() <= 0 ||
            par("trafficInterval").doubleValue() <= 0 || par("seenLifetime").doubleValue() <= 0 ||
            par("maxSeen").intValue() < 1 || par("maxHops").intValue() < 1 || par("maxHops").intValue() > 255 ||
            par("trafficCount").intValue() < 0 || par("beaconSlot").doubleValue() < 0 ||
            par("duplicateDelay").doubleValue() < 0 || par("duplicateDelay").doubleValue() >= par("trafficInterval").doubleValue() ||
            par("clusterRange").doubleValue() <= 0 || par("candidateReceptionProbability").doubleValue() <= 0 ||
            par("candidateReceptionProbability").doubleValue() > 1 || par("deliveryThreshold").doubleValue() < 0 ||
            par("deliveryThreshold").doubleValue() > 1 || par("dropSinkSequence").intValue() < 0 ||
            par("feedbackSlot").doubleValue() <= 0)
            throw cRuntimeError("Invalid OceanRouting parameters");
        mobility = check_and_cast<IMobility *>(getModuleByPath("^.mobility"));
        storage = check_and_cast<power::IEpEnergyStorage *>(getModuleByPath("^.energyStorage"));
        initialEnergy = storage->getResidualEnergyCapacity().get();
        if (storage->getNominalEnergyCapacity().get() <= 0 || initialEnergy <= 0) throw cRuntimeError("OceanRouting requires positive initial energy");
        auto table = check_and_cast<IInterfaceTable *>(getModuleByPath("^.interfaceTable"));
        auto nic = table->findInterfaceByName("wlan0");
        if (!nic) throw cRuntimeError("OceanRouting requires wlan0");
        interfaceId = nic->getInterfaceId(); mtu = nic->getMtu();
        if (mtu < 68) throw cRuntimeError("OceanRouting requires an MTU of at least 68 bytes");
        socket.setOutputGate(gate("socketOut")); socket.setCallback(this); socket.bind(5981); socket.setBroadcast(true); socket.setTimeToLive(1);
        beacon = new cMessage("routing beacon"); traffic = new cMessage("routing traffic"); duplicate = new cMessage("routing duplicate");
        scheduleAt(simTime() + par("beaconSlot").doubleValue() * id, beacon);
        if (origin && par("trafficCount").intValue()) scheduleAt(simTime() + par("trafficStart").doubleValue(), traffic);
    }
    void handleStopOperation(LifecycleOperation *) override { cleanup(); socket.close(); delayActiveOperationFinish(SimTime(1)); }
    void handleCrashOperation(LifecycleOperation *op) override { cleanup(); if (op->getRootModule() != getContainingNode(this)) socket.destroy(); }
    void handleMessageWhenUp(cMessage *msg) override {
        if (!msg->isSelfMessage()) {
            if (msg->arrivedOn("payloadIn")) {
                std::unique_ptr<Packet> packet(check_and_cast<Packet *>(msg));
                if (packet->getDataLength() > B(192)) throw cRuntimeError("OceanRouting payload exceeds 192 bytes");
                std::vector<uint8_t> bytes;
                if (packet->getDataLength() != B(0)) bytes = packet->peekDataAsBytes()->getBytes();
                Data d{id, ++generated, static_cast<int>(par("maxHops").intValue()), deliveryRatio, {}, bytes};
                remember({id, generated}); forward(d);
            }
            else socket.processMessage(msg);
            return;
        }
        if (msg == beacon) { sendBeacon(); scheduleAt(simTime() + par("beaconInterval").doubleValue(), beacon); }
        else if (msg == traffic) {
            Data d{id, ++generated, static_cast<int>(par("maxHops").intValue()), deliveryRatio, {}, {}}; remember({id, generated}); forward(d); lastTraffic = d;
            if (par("duplicateDelay").doubleValue() > 0) scheduleAt(simTime() + par("duplicateDelay").doubleValue(), duplicate);
            if (generated < par("trafficCount").intValue()) scheduleAt(simTime() + par("trafficInterval").doubleValue(), traffic);
        }
        else if (msg == duplicate) forward(lastTraffic);
        else if (feedbackQueue.count(msg)) {
            auto wire = feedbackQueue.at(msg); feedbackQueue.erase(msg); delete msg; sendWire(wire);
        }
        else {
            auto it = std::find_if(pending.begin(), pending.end(), [msg](const auto& p) { return p.second.timer == msg; });
            if (it == pending.end()) throw cRuntimeError("Unknown OceanRouting timer");
            Data d = it->second.data; pending.erase(it); delete msg; forward(d);
        }
    }
    void socketDataArrived(UdpSocket *, Packet *packet) override {
        std::unique_ptr<Packet> owner(packet);
        if (!active || packet->getDataLength() > B(1024)) return;
        auto bytes = packet->peekDataAsBytes()->getBytes();
        receiveWire(std::string(bytes.begin(), bytes.end()));
    }
    void socketErrorArrived(UdpSocket *, Indication *indication) override { delete indication; }
    void socketClosed(UdpSocket *) override { if (operationalState == State::STOPPING_OPERATION) finishActiveOperation(); }
    void finish() override {
        recordScalar("generated", generated); recordScalar("delivered", delivered); recordScalar("forwarded", forwarded);
        recordScalar("feedbackSent", feedbackSent); recordScalar("feedbackReceived", feedbackReceived);
        recordScalar("deliveryRatio", deliveryRatio); recordScalar("suppressed", suppressed); recordScalar("duplicates", duplicates); recordScalar("noRoute", noRoute);
        recordScalar("routeDirection", direction); recordScalar("routeHops", hops);
        recordScalar("finalEnergyJ", energy()); ApplicationBase::finish();
    }
  public:
    ~OceanRouting() override { cleanup(); }
};
Define_Module(OceanRouting);
} // namespace inet

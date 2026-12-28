// SPDX-License-Identifier: LGPL-3.0-or-later
#include <algorithm>
#include <array>
#include <deque>
#include <set>
#include <map>
#include <vector>
#include "inet/applications/base/ApplicationBase.h"
#include "inet/common/packet/chunk/BytesChunk.h"
#include "inet/networklayer/common/L3AddressResolver.h"
#include "inet/linklayer/common/InterfaceTag_m.h"
#include "inet/networklayer/contract/IInterfaceTable.h"
#include "inet/networklayer/common/NetworkInterface.h"
#include "inet/networklayer/common/L3AddressTag_m.h"
#include "inet/transportlayer/contract/udp/UdpSocket.h"

namespace inet {

// A deliberately small service experiment: DATA carries 32 reading bytes, with
// a separate eight-byte experiment header. The ACK confirms unique delivery.
class ObservatoryViiiMacReadingService : public ApplicationBase, public UdpSocket::ICallback
{
    enum Kind { OFFER = 1, TIMEOUT, RELEASE, GRANT_EXPIRY };
    enum Type { RTS = 1, CTS, WARNING, DATA, ACK };
    struct Item { uint32_t sequence; simtime_t offered; int attempts = 0; };
    UdpSocket socket;
    cMessage *offerTimer = nullptr, *timeoutTimer = nullptr, *releaseTimer = nullptr, *grantTimer = nullptr;
    std::deque<Item> queue;
    std::set<std::pair<int, uint32_t>> received;
    int interfaceId = -1;
    int id = 0, made = 0, delivered = 0, acknowledgments = 0, attempts = 0, failures = 0, overflows = 0;
    int ctsCount = 0, warningCount = 0, warningsReceived = 0, retries = 0, duplicates = 0;
    std::map<int, int> deliveredBySource;
    int grantPeer = 0;
    uint32_t grantSequence = 0;
    bool active = false, waitingCts = false, waitingAck = false, ackDropped = false, ctsDropped = false;
    L3Address grantAddress;
    simtime_t requested;
    L3Address destination;
    simtime_t blockedUntil;
    simsignal_t delaySignal = registerSignal("readingDelay");
    simsignal_t receiptDelaySignal = registerSignal("receiptDelay");

    // Sources start at time zero and offer periodically, including overflow identities.
    simtime_t offeredAt(int source, uint32_t sequence) const {
        if (source < 2 || sequence == 0)
            throw cRuntimeError("Unexpected reading identity in benchmark");
        auto host = getParentModule()->getParentModule()->getSubmodule("sensor", source - 2);
        if (!host) throw cRuntimeError("Unknown reading source");
        auto app = host->getSubmodule("app", 0);
        if (sequence > static_cast<uint32_t>(app->par("offerCount").intValue()))
            throw cRuntimeError("Reading sequence exceeds configured offers");
        return SimTime(app->par("firstOffer")) + SimTime(app->par("interval")) * (sequence - 1);
    }
    void sendFrame(Type type, int target, uint32_t seq, const L3Address& addr) {
        const std::array<uint8_t, 8> header{1, static_cast<uint8_t>(type), static_cast<uint8_t>(id), static_cast<uint8_t>(target),
            static_cast<uint8_t>(seq >> 24), static_cast<uint8_t>(seq >> 16), static_cast<uint8_t>(seq >> 8), static_cast<uint8_t>(seq)};
        std::vector<uint8_t> bytes(type == DATA ? 40 : header.size(), 0x54); // 32 application reading bytes for DATA.
        std::copy(header.begin(), header.end(), bytes.begin());
        auto packet = new Packet(type == DATA ? "reading" : type == RTS ? "RTS" : type == CTS ? "CTS" : type == WARNING ? "WARNING" : "ACK");
        packet->insertAtBack(makeShared<BytesChunk>(bytes));
        if (addr == Ipv4Address::ALLONES_ADDRESS) packet->addTag<InterfaceReq>()->setInterfaceId(interfaceId);
        socket.sendTo(packet, addr, par("localPort"));
    }
    void cancel(cMessage *timer) { if (timer->isScheduled()) cancelEvent(timer); }
    void service() {
        if (!active || queue.empty() || waitingCts || waitingAck || releaseTimer->isScheduled()) return;
        if (simTime() < blockedUntil) { scheduleAt(blockedUntil, releaseTimer); return; }
        auto& item = queue.front();
        if (item.attempts >= par("maxAttempts").intValue()) { failures++; queue.pop_front(); service(); return; }
        item.attempts++; attempts++; if (item.attempts > 1) retries++;
        if (par("distance").boolValue()) {
            sendFrame(RTS, 1, item.sequence, Ipv4Address::ALLONES_ADDRESS);
            waitingCts = true;
            requested = simTime();
        }
        else {
            sendFrame(DATA, 1, item.sequence, destination);
            waitingAck = true;
        }
        scheduleAt(simTime() + par("timeout"), timeoutTimer);
    }
    void retry() {
        cancel(timeoutTimer); cancel(releaseTimer); waitingCts = waitingAck = false;
        blockedUntil = simTime() + uniform(0, par("backoff").doubleValue());
        service();
    }
    void handleStartOperation(LifecycleOperation *) override {
        id = par("nodeId");
        auto table = check_and_cast<IInterfaceTable *>(getModuleByPath("^.interfaceTable"));
        auto nic = table->findInterfaceByName("wlan0");
        if (!nic) throw cRuntimeError("Reading service needs wlan0");
        interfaceId = nic->getInterfaceId();
        if (id < 1 || id > 255 || par("queueCapacity").intValue() < 1 || par("maxAttempts").intValue() < 1 ||
            par("timeout").doubleValue() <= 0 || par("interval").doubleValue() <= 0 || par("maxPropagation").doubleValue() <= 0 || par("minHandshake").doubleValue() <= 0 ||
            par("minHandshake").doubleValue() > 2 * par("maxPropagation").doubleValue() ||
            par("interferenceMargin").doubleValue() < 0 || par("interferenceMargin").doubleValue() > par("maxPropagation").doubleValue() ||
            par("controlAirtime").doubleValue() <= 0 ||
            par("backoff").doubleValue() < 0 || par("offerCount").intValue() < 0)
            throw cRuntimeError("Invalid reading service configuration");
        socket.setOutputGate(gate("socketOut")); socket.setCallback(this); socket.bind(par("localPort")); socket.setBroadcast(true); socket.setTimeToLive(1);
        active = true;
        if (!par("sink").boolValue()) {
            destination = L3AddressResolver().resolve(par("destination"));
            if (par("offerCount").intValue()) scheduleAt(simTime() + par("firstOffer"), offerTimer);
        }
    }
    void clear() { active = false; for (auto *timer : {offerTimer, timeoutTimer, releaseTimer, grantTimer}) cancel(timer); }
    void handleStopOperation(LifecycleOperation *) override { clear(); socket.close(); }
    void handleCrashOperation(LifecycleOperation *) override { clear(); socket.destroy(); }
    void socketClosed(UdpSocket *) override {}
    void socketErrorArrived(UdpSocket *, Indication *indication) override { delete indication; }
    void initialize(int stage) override {
        ApplicationBase::initialize(stage);
        if (stage == INITSTAGE_LOCAL) { offerTimer = new cMessage("offer", OFFER); timeoutTimer = new cMessage("timeout", TIMEOUT); releaseTimer = new cMessage("release", RELEASE); grantTimer = new cMessage("grant expiry", GRANT_EXPIRY); }
    }
    void handleMessageWhenUp(cMessage *msg) override {
        if (!msg->isSelfMessage()) { socket.processMessage(msg); return; }
        switch (msg->getKind()) {
            case OFFER:
                made++;
                if (queue.size() >= static_cast<size_t>(par("queueCapacity").intValue())) overflows++;
                else queue.push_back({static_cast<uint32_t>(made), simTime(), 0});
                if (made < par("offerCount").intValue()) scheduleAt(simTime() + par("interval"), offerTimer);
                service(); break;
            case TIMEOUT: retry(); break;
            case RELEASE:
                if (waitingCts) { waitingCts = false; waitingAck = true; sendFrame(DATA, 1, queue.front().sequence, destination); scheduleAt(simTime() + par("timeout"), timeoutTimer); }
                else service();
                break;
            case GRANT_EXPIRY: grantPeer = 0; break;

        }
    }
    void socketDataArrived(UdpSocket *, Packet *packet) override {
        std::unique_ptr<Packet> owner(packet);
        if (!active || packet->getDataLength() < B(8)) return;
        const auto bytes = packet->peekDataAsBytes()->getBytes();
        if (bytes[0] != 1 || bytes[2] == id || bytes[2] == 0) return;
        auto type = bytes[1]; int source = bytes[2], target = bytes[3];
        uint32_t seq = (uint32_t(bytes[4]) << 24) | (uint32_t(bytes[5]) << 16) | (uint32_t(bytes[6]) << 8) | bytes[7];
        auto sourceAddress = packet->getTag<L3AddressInd>()->getSrcAddress();
        if (par("sink").boolValue()) {
            if (par("distance").boolValue() && type == RTS && target == id) {
                if (grantPeer && (grantPeer != source || grantSequence != seq)) { sendFrame(WARNING, grantPeer, grantSequence, grantAddress); warningCount++; grantPeer = 0; cancel(grantTimer); }
                else { grantPeer = source; grantSequence = seq; grantAddress = sourceAddress; cancel(grantTimer); scheduleAt(simTime() + 2 * par("timeout").doubleValue(), grantTimer); sendFrame(CTS, source, seq, sourceAddress); ctsCount++; }
            }
            else if (type == DATA && target == id && bytes.size() == 40 && (!par("distance").boolValue() || (grantPeer == source && grantSequence == seq))) {
                if (received.emplace(source, seq).second) {
                    delivered++; deliveredBySource[source]++;
                    emit(receiptDelaySignal, simTime() - offeredAt(source, seq));
                }
                else duplicates++;
                sendFrame(ACK, source, seq, sourceAddress);
                grantPeer = 0; cancel(grantTimer);
            }
        }
        else if (!queue.empty() && target == id && source == 1 && seq == queue.front().sequence) {
            if (type == CTS && waitingCts && !releaseTimer->isScheduled()) {
                if (par("dropFirstCts").boolValue() && !ctsDropped) { ctsDropped = true; return; }
                cancel(timeoutTimer);
                simtime_t limit = par("maxPropagation"), minimum = par("minHandshake"), margin = par("interferenceMargin"), airtime = par("controlAirtime");
                // The two serialized controls and propagation make up the observed RTT.
                auto delay = (simTime() - requested - 2 * airtime) / 2;
                if (delay < 0 || delay > limit) throw cRuntimeError("Measured propagation delay outside configured DACAP bound");
                auto t1 = (minimum - std::min({margin, airtime, 2 * limit - minimum})) / 2;
                auto wait = delay < t1 ? minimum - 2 * delay : 2 * (delay + margin) - minimum;
                scheduleAt(simTime() + std::max(wait, 2 * margin + SimTime::fromRaw(1)), releaseTimer);
            }
            else if (type == WARNING && (waitingCts || waitingAck)) { warningsReceived++; retry(); }
            else if (type == ACK && waitingAck) {
                if (par("dropAllAck").boolValue()) return;
                if (par("dropFirstAck").boolValue() && !ackDropped) { ackDropped = true; return; }
                cancel(timeoutTimer); waitingAck = false; acknowledgments++; emit(delaySignal, simTime() - queue.front().offered); queue.pop_front(); service();
            }
        }
        else if (par("distance").boolValue() && par("deferOverheard").boolValue() && (type == RTS || type == CTS) && target != id && !waitingCts && !waitingAck) {
            blockedUntil = std::max(blockedUntil, simTime() + par("timeout").doubleValue());
        }
    }
    void finish() override {
        recordScalar("offered", made); recordScalar("delivered", delivered); recordScalar("acknowledged", acknowledgments);
        recordScalar("attempts", attempts); recordScalar("retries", retries); recordScalar("failed", failures); recordScalar("overflow", overflows);
        for (auto [source, count] : deliveredBySource)
            recordScalar(("deliveredSource" + std::to_string(source)).c_str(), count);
        recordScalar("queued", queue.size()); recordScalar("cts", ctsCount); recordScalar("warnings", warningCount); recordScalar("warningsReceived", warningsReceived); recordScalar("duplicates", duplicates);
        ApplicationBase::finish();
    }
  public:
    ~ObservatoryViiiMacReadingService() override { for (auto *timer : {offerTimer, timeoutTimer, releaseTimer, grantTimer}) cancelAndDelete(timer); }
};
Define_Module(ObservatoryViiiMacReadingService);
}

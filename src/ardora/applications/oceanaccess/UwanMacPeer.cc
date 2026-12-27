// SPDX-License-Identifier: LGPL-3.0-or-later
#include <deque>
#include <map>
#include <set>
#include <optional>
#include <vector>
#include "inet/applications/base/ApplicationBase.h"
#include "inet/common/ModuleAccess.h"
#include "inet/common/packet/chunk/BytesChunk.h"
#include "inet/linklayer/common/InterfaceTag_m.h"
#include "inet/networklayer/common/NetworkInterface.h"
#include "inet/networklayer/contract/IInterfaceTable.h"
#include "inet/physicallayer/wireless/common/contract/packetlevel/IRadio.h"
#include "inet/transportlayer/contract/udp/UdpSocket.h"

namespace inet {

// Experimental application-level schedule learning, not a link-layer MAC.
class UwanMacPeer : public ApplicationBase, public UdpSocket::ICallback
{
    struct Neighbor { simtime_t nextEnd; simtime_t period; int misses = 0; };
    UdpSocket socket;
    physicallayer::IRadio *radio = nullptr;
    cMessage *timer = nullptr;
    std::map<unsigned, Neighbor> neighbors;
    std::set<unsigned> missing;
    std::optional<simtime_t> helloAt;
    simtime_t period, phase, margin, frameTime, nextTransmit, awakeUntil, setupEnd;
    int id = 0, interfaceId = -1, payloadBytes = 0, maxMissing = 0;
    std::deque<std::vector<uint8_t>> queue;
    int sent = 0, dataSent = 0, dataReceived = 0, learned = 0, wakeCount = 0;
    int missed = 0, forgotten = 0, hellosSent = 0, hellosReceived = 0, transmitIndex = 0;
    bool active = false;
    simtime_t join, guard;
    double rate = 1;
    int changes = 0, overflow = 0;

    // Guard both sides of the next transmission against every learned
    // reception interval. Search only one extra cycle to bound deferral.
    simtime_t nextDelay()
    {
        if (guard == SIMTIME_ZERO)
            return period;
        auto requested = simTime() + period;
        auto candidate = requested;
        while (candidate < requested + period) {
            auto end = candidate;
            for (const auto& entry : neighbors) {
                const auto& n = entry.second;
                simtime_t rx = n.nextEnd;
                auto m = n.misses ? 2 * margin : margin;
                if (rx + m + guard <= candidate)
                    rx += n.period * (1 + (candidate-rx-m-guard).raw() / n.period.raw());
                if (candidate + frameTime + guard > rx - frameTime - m)
                    end = std::max(end, rx + m + guard);
            }
            if (end == candidate)
                return candidate - simTime();
            candidate = end;
        }
        // No admissible slot at this load. Retain the previous schedule.
        return period;
    }

    void scheduleNext()
    {
        if (!active) return;
        simtime_t next = nextTransmit;
        if (simTime() < setupEnd) next = std::min(next, setupEnd);
        if (awakeUntil > simTime()) next = std::min(next, awakeUntil);
        if (helloAt) next = std::min(next, *helloAt);
        for (auto& [peer, n] : neighbors) {
            auto m = n.misses ? 2 * margin : margin;
            auto wake = n.nextEnd - frameTime - m;
            auto timeout = n.nextEnd + m;
            if (wake > simTime()) next = std::min(next, wake);
            if (timeout > simTime()) next = std::min(next, timeout);
        }
        if (timer->isScheduled()) cancelEvent(timer);
        scheduleAt(next, timer);
    }
    void sendEnvelope(uint8_t kind, simtime_t delay)
    {
        std::vector<uint8_t> bytes{1, static_cast<uint8_t>(id), kind};
        uint64_t ns = (delay * rate).inUnit(SIMTIME_NS);
        for (int shift = 56; shift >= 0; shift -= 8) bytes.push_back(ns >> shift);
        bytes.push_back(std::min<size_t>(missing.size(), maxMissing));
        for (auto peer : missing) { if (bytes.size() == size_t(12 + bytes[11])) break; bytes.push_back(peer); }
        if (kind == 1) { bytes.insert(bytes.end(), queue.front().begin(), queue.front().end()); queue.pop_front(); ++dataSent; }
        auto packet = new Packet(kind == 1 ? "UWAN data" : kind == 2 ? "UWAN hello" : "UWAN sync");
        packet->insertAtBack(makeShared<BytesChunk>(bytes));
        packet->addTag<InterfaceReq>()->setInterfaceId(interfaceId);
        socket.sendTo(packet, Ipv4Address::ALLONES_ADDRESS, 5981);
        ++sent;
        if (kind == 2) ++hellosSent;
    }
    void run()
    {
        auto now = simTime();
        if (now == nextTransmit) {
            radio->setRadioMode(physicallayer::IRadio::RADIO_MODE_TRANSCEIVER);
            awakeUntil = std::max(awakeUntil, now + frameTime + SimTime(par("replyListen")));
            auto delay = nextDelay();
            bool change = delay != period;
            bool payload = !change && now >= setupEnd && !queue.empty();
            if (transmitIndex != par("silentCycle").intValue() && (par("silentFromCycle").intValue() < 0 || transmitIndex < par("silentFromCycle").intValue()) && (payload || !par("suppressSync").boolValue()))
                sendEnvelope(payload ? 1 : 0, delay);
            if (change)
                changes++;
            ++transmitIndex;
            nextTransmit += delay;
        }
        if (helloAt && *helloAt == now) {
            helloAt.reset();
            if (nextTransmit > now + frameTime && !par("suppressHello").boolValue()) {
                radio->setRadioMode(physicallayer::IRadio::RADIO_MODE_TRANSCEIVER);
                awakeUntil = std::max(awakeUntil, now + frameTime);
                sendEnvelope(2, nextTransmit - now);
            }
        }
        for (auto it = neighbors.begin(); it != neighbors.end();) {
            auto& n = it->second;
            auto m = n.misses ? 2 * margin : margin;
            if (n.nextEnd + m <= now) {
                ++missed;
                missing.insert(it->first);
                if (++n.misses >= 2) { missing.erase(it->first); it = neighbors.erase(it); ++forgotten; continue; }
                n.nextEnd += n.period;
            }
            ++it;
        }
        // A successful reception moves nextEnd to the following cycle.
        // Re-evaluate the current window to sleep immediately on success.
        bool awake = now < setupEnd || now < awakeUntil || par("alwaysListen").boolValue();
        for (const auto& entry : neighbors) {
            const auto& n = entry.second;
            auto m = n.misses ? 2 * margin : margin;
            if (n.nextEnd - frameTime - m <= now && now < n.nextEnd + m)
                awake = true;
        }
        auto target = awake ? physicallayer::IRadio::RADIO_MODE_TRANSCEIVER : physicallayer::IRadio::RADIO_MODE_SLEEP;
        if (radio->getRadioMode() != target) {
            radio->setRadioMode(target);
            if (awake) ++wakeCount;
        }
        scheduleNext();
    }
    void handleStartOperation(LifecycleOperation *) override
    {
        id = par("nodeId").intValue(); int initialPackets = par("initialPackets").intValue(); payloadBytes = par("payloadBytes").intValue();
        period = par("period"); phase = par("phase"); margin = par("listenMargin"); frameTime = par("maximumFrameTime");
        join = par("joinTime");
        guard = par("guard");
        rate = 1 + par("driftPpm").doubleValue() * 1e-6;
        if (!(rate >= .9 && rate <= 1.1) || join < SIMTIME_ZERO || guard < SIMTIME_ZERO ||
            par("queueCapacity").intValue() < initialPackets || par("queueCapacity").intValue() <= 0)
            throw cRuntimeError("Invalid UWAN clock, join or queue parameters");
        period /= rate;
        phase = par("randomPhase").boolValue() ? SimTime(uniform(0, period.dbl())) : phase / rate;
        if (id < 1 || id > 255 || initialPackets < 0 || payloadBytes < 0 || payloadBytes > 1000 || SimTime(par("replyListen")) < SIMTIME_ZERO || period <= SIMTIME_ZERO || phase < SIMTIME_ZERO || phase >= period || margin < SIMTIME_ZERO || frameTime <= SIMTIME_ZERO || frameTime + 2 * margin >= period)
            throw cRuntimeError("Invalid UWAN peer parameters");
        auto table = check_and_cast<IInterfaceTable *>(getModuleByPath("^.interfaceTable"));
        auto nic = table->findInterfaceByName("wlan0");
        if (!nic || par("maxPayloadBytes").intValue() < payloadBytes || par("maxPayloadBytes").intValue() + 40 > nic->getMtu()) throw cRuntimeError("UWAN peer requires wlan0 with sufficient MTU");
        interfaceId = nic->getInterfaceId();
        maxMissing = std::min<int64_t>(255, nic->getMtu() - par("maxPayloadBytes").intValue() - 40);
        radio = check_and_cast<physicallayer::IRadio *>(getModuleByPath("^.wlan[0].radio"));
        socket.setOutputGate(gate("socketOut")); socket.setCallback(this); socket.bind(5981); socket.setBroadcast(true); socket.setTimeToLive(1);
        queue.clear();
        for (int i = 0; i < initialPackets; ++i) queue.emplace_back(payloadBytes, id);
        neighbors.clear(); missing.clear(); helloAt.reset(); transmitIndex = 0; active = true; setupEnd = simTime() + join + period; nextTransmit = simTime() + join + phase; awakeUntil = setupEnd;
        radio->setRadioMode(physicallayer::IRadio::RADIO_MODE_TRANSCEIVER);
        if (!timer) { timer = new cMessage("UWAN service"); timer->setSchedulingPriority(10); }
        if (join > SIMTIME_ZERO) {
            radio->setRadioMode(physicallayer::IRadio::RADIO_MODE_SLEEP);
            scheduleAfter(join, timer);
        }
        else
            scheduleNext();
    }
    void handleStopOperation(LifecycleOperation *) override { active = false; cancelEvent(timer); socket.close(); delayActiveOperationFinish(SimTime(1)); }
    void handleCrashOperation(LifecycleOperation *operation) override { active = false; cancelEvent(timer); if (operation->getRootModule() != getContainingNode(this)) socket.destroy(); }
    void socketClosed(UdpSocket *) override { if (operationalState == State::STOPPING_OPERATION) finishActiveOperation(); }
    void socketErrorArrived(UdpSocket *, Indication *indication) override { delete indication; }
    void handleMessageWhenUp(cMessage *msg) override
    {
        if (msg->isSelfMessage()) run();
        else if (msg->arrivedOn("payloadIn")) {
            std::unique_ptr<Packet> packet(check_and_cast<Packet *>(msg));
            auto length = packet->getDataLength();
            if (length.get<b>() % 8 || length > B(par("maxPayloadBytes").intValue()))
                throw cRuntimeError("UWAN payload exceeds maxPayloadBytes or is not byte aligned");
            if (queue.size() < size_t(par("queueCapacity").intValue()))
                queue.push_back(length == B(0) ? std::vector<uint8_t>() : packet->peekDataAsBytes()->getBytes());
            else
                overflow++;
        }
        else socket.processMessage(msg);
    }
    void socketDataArrived(UdpSocket *, Packet *packet) override
    {
        std::unique_ptr<Packet> owner(packet);
        if (!active || packet->getDataLength() < B(12)) return;
        auto bytes = packet->peekDataAsBytes()->getBytes();
        if (bytes[0] != 1 || bytes[1] == 0 || bytes[1] == id || bytes[2] > 2) return;
        uint64_t ns = 0; for (int i = 3; i != 11; ++i) ns = (ns << 8) | bytes[i];
        if (!ns || ns > uint64_t(INT64_MAX)) return;
        if (ns > uint64_t(SimTime::getMaxTime().inUnit(SIMTIME_NS)) / 2)
            return;
        simtime_t p = SimTime(ns, SIMTIME_NS) / rate;
        if ((bytes[2] != 2 && p <= frameTime + 2 * margin) || bytes.size() < 12 + bytes[11]) return;
        auto peer = bytes[1];
        if (!neighbors.count(peer)) ++learned;
        if (bytes[2] == 2) {
            ++hellosReceived;
            // HELLO carries the interval to the sender's next ordinary transmission.
            if (neighbors.count(peer)) { neighbors[peer].nextEnd = simTime() + p; neighbors[peer].misses = 0; }
            else neighbors[peer] = {simTime() + p, period, 0};
        }
        else neighbors[peer] = {simTime() + p, p, 0};
        missing.erase(peer);
        if (bytes[2] != 2 && ((join > SIMTIME_ZERO && simTime() < setupEnd) || std::find(bytes.begin() + 12, bytes.begin() + 12 + bytes[11], id) != bytes.begin() + 12 + bytes[11])) {
            // A short randomized response spreads replies from multiple missing neighbors.
            helloAt = simTime() + SimTime(uniform(0.01, 0.02));
            awakeUntil = std::max(awakeUntil, *helloAt + frameTime);
        }
        if (bytes[2] == 1) {
            ++dataReceived;
            if (gate("payloadOut")->isConnected()) {
                auto output = new Packet("received UWAN data");
                bytes.erase(bytes.begin(), bytes.begin() + 12 + bytes[11]);
                if (!bytes.empty())
                    output->insertAtBack(makeShared<BytesChunk>(bytes));
                send(output, "payloadOut");
            }
        }
        run();
    }
    void finish() override
    {
        recordScalar("rescheduled", changes);
        recordScalar("overflow", overflow);
        recordScalar("sent", sent); recordScalar("dataSent", dataSent); recordScalar("dataReceived", dataReceived);
        recordScalar("missed", missed); recordScalar("forgotten", forgotten);
        recordScalar("hellosSent", hellosSent); recordScalar("hellosReceived", hellosReceived);
        recordScalar("learned", learned); recordScalar("wakeCount", wakeCount); recordScalar("queued", queue.size());
        ApplicationBase::finish();
    }
  public:
    ~UwanMacPeer() override { if (timer) cancelAndDelete(timer); }
};
Define_Module(UwanMacPeer);
} // namespace inet

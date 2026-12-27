// SPDX-License-Identifier: LGPL-3.0-or-later

#include "ardora/applications/maritime/MarineBulkObservation.h"
#include "ardora/applications/maritime/MarineObservationCodec.h"
#include "ardora/applications/underwater/UnderwaterProbeApp.h"
#include "inet/common/Simsignals.h"
#include "inet/common/checksum/Checksum.h"
#include "inet/networklayer/common/FragmentationTag_m.h"

namespace inet {

using namespace marinebulk;

namespace {

enum Outcome { PROGRESS = 0, VERIFIED = 1, FAILED = 2 };
constexpr size_t REPLY_HEADER = 32;

struct Object {
    uint32_t source;
    uint64_t id;
    uint64_t createdNs;
    size_t size;
    uint32_t checksum;

    // One byte for reply version, one for terminal state, then fixed metadata.
    std::vector<uint8_t> reply(Outcome status, const std::vector<bool>& present) const
    {
        std::vector<uint8_t> bytes{1, static_cast<uint8_t>(status)};
        appendUnsigned(bytes, source, 4);
        appendUnsigned(bytes, id, 8);
        appendUnsigned(bytes, createdNs, 8);
        appendUnsigned(bytes, size, 4);
        appendUnsigned(bytes, checksum, 4);
        appendUnsigned(bytes, present.size(), 2);
        bytes.resize(REPLY_HEADER + (present.size() + 7) / 8);
        for (size_t i = 0; i < present.size(); ++i)
            if (present[i])
                bytes[REPLY_HEADER + i / 8] |= 1 << (i % 8);
        return bytes;
    }
};

void sendDatagram(UdpSocket& socket, Packet *packet, const L3Address& address, int port)
{
    packet->addTag<FragmentationReq>()->setDontFragment(true);
    socket.sendTo(packet, address, port);
}

void checkPorts(int localPort, int destPort)
{
    if (localPort <= 0 || destPort <= 0 || localPort > 65535 || destPort > 65535 || localPort == destPort)
        throw cRuntimeError("Data and feedback require separate UDP ports");
}

} // namespace

// The probing application owns its deadline. These four timers belong to one generation.
class OceanTransferSender : public UnderwaterProbeApp
{
    Object object{};
    std::string payload;
    std::vector<bool> acknowledged;
    std::vector<int> attempts;
    std::vector<size_t> burst;
    size_t next = 0;
    uint64_t nextId = 0;
    uint64_t recordSequence = 0;
    simtime_t interval, age, gap, retryTimeout;
    int window = 0, retryLimit = 0;
    int previousBearer = -1;
    int confirmed = 0, expired = 0, exhausted = 0, rejected = 0, timeouts = 0;
    bool completionProbe = false, lost = false;
    cMessage *pace = nullptr, *retry = nullptr, *offer = nullptr, *expiry = nullptr;

    void initialize(int stage) override
    {
        UnderwaterProbeApp::initialize(stage);
        if (stage != INITSTAGE_LOCAL)
            return;
        checkPorts(localPort, destPort);
        auto source = par("sourceId").intValue();
        payload = par("objectPayload").stdstringValue();
        interval = par("sendInterval");
        age = par("maximumAge");
        gap = par("burstGap");
        retryTimeout = par("retryTimeout");
        if (source < 1 || source > UINT32_MAX || par("firstObjectId").intValue() < 0 ||
            payload.empty() || payload.size() > MAX_OBJECT_BYTES || localPort == probePort ||
            par("windowSize").intValue() < 1 || par("windowSize").intValue() > 4 ||
            par("retryLimit").intValue() < 0 || par("retryLimit").intValue() > 100 ||
            interval <= SIMTIME_ZERO || age <= SIMTIME_ZERO || gap <= SIMTIME_ZERO ||
            retryTimeout <= interval * (par("windowSize").intValue() - 1))
            throw cRuntimeError("Invalid transfer identity, size, window, retry budget or timing");
        window = par("windowSize");
        retryLimit = par("retryLimit");
        nextId = par("firstObjectId").intValue();
        object.source = source;
        object.size = payload.size();
        object.checksum = crc32_iso_hdlc(reinterpret_cast<const uint8_t *>(payload.data()), payload.size());
        pace = new cMessage("next segment");
        retry = new cMessage("feedback timeout");
        offer = new cMessage("probe next burst");
        expiry = new cMessage("object expiry");
        expiry->setSchedulingPriority(-1);
    }

    void processSend() override
    {
        auto timestamp = MarineObservationCodec::encodeTimestamp(simTime());
        if (!timestamp || nextId == UINT64_MAX || age > SimTime::getMaxTime() - simTime())
            throw cRuntimeError("Object generation outside representable range");
        object.id = nextId++;
        object.createdNs = *timestamp;
        acknowledged.assign(numberOfSegments(payload.size()), false);
        attempts.assign(acknowledged.size(), 0);
        completionProbe = lost = false;
        previousBearer = -1;
        scheduleAfter(age, expiry);
        if (stopTime >= CLOCKTIME_ZERO) {
            selfMsg->setKind(STOP);
            scheduleClockEventAt(stopTime, selfMsg);
        }
        chooseLink();
    }

    void chooseLink()
    {
        if (par("acousticOnly").boolValue()) {
            if (destAddresses[1].isUnspecified())
                throw cRuntimeError("Unresolved acoustic peer");
            sendObservation(1);
        }
        else
            UnderwaterProbeApp::sendPacket();
    }

    void sendSelected() override
    {
        if (previousBearer >= 0 && selected != previousBearer && par("restartOnChange").boolValue()) {
            acknowledged.assign(acknowledged.size(), false);
            completionProbe = false;
        }
        previousBearer = selected;
        // A missing success reply is indistinguishable from a wholly lost burst.
        // Repeat its last record first to solicit the current receiver bitmap.
        if (completionProbe)
            burst = {burst.back()};
        else {
            burst.clear();
            for (size_t i = 0; i < acknowledged.size() && burst.size() < size_t(window); ++i)
                if (!acknowledged[i])
                    burst.push_back(i);
            if (burst.empty())
                burst.push_back(acknowledged.size() - 1);
        }
        for (auto index : burst)
            if (attempts[index] > retryLimit) {
                ++exhausted;
                cancelTransfer();
                return;
            }
        next = 0;
        scheduleAfter(retryTimeout, retry);
        transmit();
    }

    void transmit()
    {
        auto index = burst.at(next++);
        ++attempts[index];
        auto offset = index * SEGMENT_BYTES;
        std::vector<uint8_t> bytes;
        appendUnsigned(bytes, VERSION, 4);
        appendUnsigned(bytes, object.id, 8);
        appendUnsigned(bytes, object.size, 4);
        appendUnsigned(bytes, index, 2);
        appendUnsigned(bytes, acknowledged.size(), 2);
        appendUnsigned(bytes, object.checksum, 4);
        bytes.insert(bytes.end(), payload.begin() + offset, payload.begin() + std::min(offset + SEGMENT_BYTES, object.size));
        auto header = makeShared<MarineObservationHeader>();
        header->setSourceId(object.source);
        header->setSequence(recordSequence++);
        header->setCreationTimeNs(object.createdNs);
        header->setPayloadLength(bytes.size());
        auto packet = new Packet("object segment", header);
        packet->insertAtBack(makeShared<BytesChunk>(std::move(bytes)));
        emit(registerSignal("segmentSent"), static_cast<intval_t>(index));
        emit(packetSentSignal, packet);
        sendDatagram(socket, packet, destAddresses[selected], destPort);
        ++numSent;
        if (next < burst.size())
            scheduleAfter(interval, pace);
    }

    void processPacket(Packet *packet) override
    {
        if (packet->getTag<L4PortInd>()->getSrcPort() == probePort) {
            UnderwaterProbeApp::processPacket(packet);
            return;
        }
        std::unique_ptr<Packet> owned(packet);
        if (!retry->isScheduled() || pace->isScheduled() || packet->hasBitError() ||
            packet->getTag<L4PortInd>()->getSrcPort() != destPort ||
            packet->getTag<L3AddressInd>()->getSrcAddress() != destAddresses[selected] ||
            packet->getDataLength() != B(REPLY_HEADER + (acknowledged.size() + 7) / 8))
            return;
        auto wire = MarineObservationCodec::readBytes(*packet);
        if (!wire)
            return;
        const auto& bytes = wire->getBytes();
        auto status = bytes[1];
        if (status > FAILED)
            return;
        std::vector<bool> present(acknowledged.size());
        bool advances = false;
        for (size_t i = 0; i < present.size(); ++i) {
            present[i] = bytes[REPLY_HEADER + i / 8] & (1 << (i % 8));
            if (present[i] && !acknowledged[i])
                advances = true;
        }
        // A delayed bitmap from a previous burst must not cancel the current
        // timeout. A terminal reply can still confirm or reject unchanged bits.
        if (status == PROGRESS && !advances)
            return;
        // Re-encoding validates identity, count and zero padding outside the index range.
        if (object.reply(static_cast<Outcome>(status), present) != bytes ||
            (status == VERIFIED && std::find(present.begin(), present.end(), false) != present.end()))
            return;
        if (!lost && par("loseFirstReply").boolValue()) {
            lost = true;
            return;
        }
        ++numReceived;
        emit(packetReceivedSignal, packet);
        cancelEvent(retry);
        for (size_t i = 0; i < present.size(); ++i)
            acknowledged[i] = acknowledged[i] || present[i];
        emit(registerSignal("progress"), static_cast<intval_t>(std::count(acknowledged.begin(), acknowledged.end(), true)));
        if (status == PROGRESS) {
            completionProbe = false;
            scheduleAfter(gap, offer);
        }
        else {
            status == VERIFIED ? ++confirmed : ++rejected;
            cancelTransfer();
        }
    }

    void handleMessageWhenUp(cMessage *msg) override
    {
        if (msg == expiry) {
            ++expired;
            cancelTransfer();
        }
        else if (msg == pace)
            transmit();
        else if (msg == retry) {
            ++timeouts;
            completionProbe = true;
            chooseLink();
        }
        else if (msg == offer)
            chooseLink();
        else
            UnderwaterProbeApp::handleMessageWhenUp(msg);
    }

    void cancelTransfer()
    {
        for (auto timer : {pace, retry, offer, expiry, deadline})
            cancelEvent(timer);
    }

    void processStop() override { cancelTransfer(); UnderwaterProbeApp::processStop(); }
    void handleStopOperation(LifecycleOperation *op) override { cancelTransfer(); UnderwaterProbeApp::handleStopOperation(op); }
    void handleCrashOperation(LifecycleOperation *op) override { cancelTransfer(); UnderwaterProbeApp::handleCrashOperation(op); }

    void finish() override
    {
        UnderwaterProbeApp::finish();
        recordScalar("confirmed", confirmed);
        recordScalar("expired", expired);
        recordScalar("retryExhausted", exhausted);
        recordScalar("rejected", rejected);
        recordScalar("timeouts", timeouts);
        recordScalar("probes", probesSent);
    }

  public:
    ~OceanTransferSender() override
    {
        for (auto timer : {pace, retry, offer, expiry})
            cancelAndDelete(timer);
    }
};

Define_Module(OceanTransferSender);

class OceanTransferReceiver : public UdpBasicApp
{
    struct Assembly {
        Object object;
        simtime_t expiry;
        std::vector<uint8_t> data;
        std::vector<bool> present;
        Outcome status = PROGRESS;
        L3Address peer;
        std::optional<simtime_t> replyAt;
    };

    std::map<std::pair<uint32_t, uint64_t>, Assembly> entries;
    simtime_t age, idle, lossEnd;
    int capacity = 0, drop = -1;
    int expired = 0, late = 0, refused = 0, duplicates = 0, conflicts = 0, corrupt = 0;
    cMessage *timer = nullptr;

    void initialize(int stage) override
    {
        UdpBasicApp::initialize(stage);
        if (stage == INITSTAGE_LOCAL) {
            checkPorts(localPort, destPort);
            age = par("maximumAge");
            idle = par("replyIdle");
            lossEnd = par("firstBurstEnd");
            if (age <= SIMTIME_ZERO || idle <= SIMTIME_ZERO || par("capacity").intValue() < 1 ||
                par("capacity").intValue() > MAX_ACTIVE || par("dropFirst").intValue() < -1 ||
                par("dropFirst").intValue() >= int(numberOfSegments(MAX_OBJECT_BYTES)) ||
                (par("dropFirstBurst").boolValue() && lossEnd <= SIMTIME_ZERO))
                throw cRuntimeError("Invalid receive bounds or loss selection");
            capacity = par("capacity");
            drop = par("dropFirst");
            timer = new cMessage("object feedback or expiry");
        }
    }

    void service()
    {
        cancelEvent(timer);
        simtime_t next = SimTime::getMaxTime();
        for (auto it = entries.begin(); it != entries.end();) {
            auto& entry = it->second;
            if (simTime() >= entry.expiry) {
                if (entry.status == PROGRESS)
                    ++expired;
                it = entries.erase(it);
                continue;
            }
            next = std::min(next, entry.expiry);
            if (entry.replyAt && simTime() >= *entry.replyAt) {
                auto bytes = entry.object.reply(entry.status, entry.present);
                auto packet = new Packet("object bitmap", makeShared<BytesChunk>(std::move(bytes)));
                emit(registerSignal("replyStatus"), static_cast<intval_t>(entry.status));
                emit(packetSentSignal, packet);
                sendDatagram(socket, packet, entry.peer, destPort);
                ++numSent;
                entry.replyAt.reset();
            }
            if (entry.replyAt)
                next = std::min(next, *entry.replyAt);
            ++it;
        }
        if (!entries.empty())
            scheduleAt(next, timer);
    }

    void processPacket(Packet *packet) override
    {
        std::unique_ptr<Packet> owned(packet);
        simtime_t created;
        auto header = MarineObservationCodec::readHeader(*packet, HEADER_BYTES + SEGMENT_BYTES, simTime(), created);
        if (!header || header->getPayloadLength() <= HEADER_BYTES || age > SimTime::getMaxTime() - created ||
            packet->getTag<L4PortInd>()->getSrcPort() != destPort)
            return;
        auto wire = MarineObservationCodec::readBytes(*packet);
        if (!wire)
            return;
        const auto& bytes = wire->getBytes();
        constexpr auto base = MarineObservationCodec::HEADER_BYTES;
        Object object{header->getSourceId(), readUnsigned(bytes, base + 4, 8), header->getCreationTimeNs(),
                      size_t(readUnsigned(bytes, base + 12, 4)), uint32_t(readUnsigned(bytes, base + 20, 4))};
        size_t index = readUnsigned(bytes, base + 16, 2);
        size_t count = readUnsigned(bytes, base + 18, 2);
        size_t offset = index * SEGMENT_BYTES;
        if (readUnsigned(bytes, base, 4) != VERSION || !object.size || object.size > MAX_OBJECT_BYTES ||
            count != numberOfSegments(object.size) || index >= count ||
            bytes.size() != base + HEADER_BYTES + std::min<size_t>(SEGMENT_BYTES, object.size - offset))
            return;
        if (simTime() >= created + age) {
            ++late;
            return;
        }
        if (par("dropFirstBurst").boolValue() && simTime() < lossEnd)
            return;
        if (int(index) == drop) {
            drop = -1;
            return;
        }
        ++numReceived;
        emit(packetReceivedSignal, packet);
        emit(registerSignal("segmentReceived"), static_cast<intval_t>(index));
        service();
        auto key = std::make_pair(object.source, object.id);
        auto it = entries.find(key);
        if (it == entries.end()) {
            if (entries.size() >= size_t(capacity)) {
                ++refused;
                return;
            }
            it = entries.emplace(key, Assembly{object, created + age, std::vector<uint8_t>(object.size),
                                               std::vector<bool>(count), PROGRESS, {}, {}}).first;
        }
        auto& entry = it->second;
        auto begin = bytes.begin() + base + HEADER_BYTES;
        if (entry.object.createdNs != object.createdNs || entry.object.size != object.size ||
            entry.object.checksum != object.checksum ||
            (entry.present[index] && !std::equal(begin, bytes.end(), entry.data.begin() + offset))) {
            ++conflicts;
            if (entry.status == PROGRESS)
                entry.status = FAILED;
            entry.replyAt.reset();
        }
        else {
            entry.peer = packet->getTag<L3AddressInd>()->getSrcAddress();
            entry.replyAt = simTime() + idle;
            if (entry.present[index])
                ++duplicates;
            else if (entry.status == PROGRESS) {
                std::copy(begin, bytes.end(), entry.data.begin() + offset);
                entry.present[index] = true;
                if (std::find(entry.present.begin(), entry.present.end(), false) == entry.present.end()) {
                    if (crc32_iso_hdlc(entry.data) == object.checksum) {
                        entry.status = VERIFIED;
                        Packet delivery("verified object", makeShared<BytesChunk>(entry.data));
                        emit(registerSignal("objectReceived"), &delivery);
                        auto signal = registerSignal("deliveredOctet");
                        if (hasListeners(signal))
                            for (auto octet : entry.data)
                                emit(signal, static_cast<intval_t>(octet));
                    }
                    else {
                        entry.status = FAILED;
                        ++corrupt;
                    }
                }
            }
        }
        service();
    }

    void handleMessageWhenUp(cMessage *msg) override
    {
        if (msg == timer)
            service();
        else
            UdpBasicApp::handleMessageWhenUp(msg);
    }

    // Preserve entries including terminal outcomes across restart until their original expiry.
    void suspend()
    {
        cancelEvent(timer);
        for (auto& pair : entries)
            pair.second.replyAt.reset();
    }

    void processStart() override { UdpBasicApp::processStart(); service(); }
    void processStop() override { suspend(); UdpBasicApp::processStop(); }
    void handleStopOperation(LifecycleOperation *op) override { suspend(); UdpBasicApp::handleStopOperation(op); }
    void handleCrashOperation(LifecycleOperation *op) override { suspend(); UdpBasicApp::handleCrashOperation(op); }

    void finish() override
    {
        UdpBasicApp::finish();
        recordScalar("expiredIncomplete", expired);
        recordScalar("lateSegments", late);
        recordScalar("refused", refused);
        recordScalar("duplicates", duplicates);
        recordScalar("conflicts", conflicts);
        recordScalar("checksumFailures", corrupt);
    }

  public:
    ~OceanTransferReceiver() override { cancelAndDelete(timer); }
};

Define_Module(OceanTransferReceiver);

} // namespace inet

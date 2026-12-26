// SPDX-License-Identifier: LGPL-3.0-or-later
#include "ardora/applications/dtn/BundleProtocolAgent.h"
#include "inet/networklayer/common/L3AddressResolver.h"
#include "inet/networklayer/common/L3AddressTag_m.h"
#include "inet/transportlayer/common/L4PortTag_m.h"
#include "inet/transportlayer/contract/udp/UdpSocket.h"

namespace inet::dtn {

namespace {

using Bytes = std::vector<uint8_t>;

// RFC 5326 §§3.1–3.2. One complete red block, one full reception
// claim and no extensions. Serial numbers and offsets fit 32 bits.
enum Segment : uint8_t { CHECKPOINT_END = 3, REPORT = 8, REPORT_ACK = 9 };

void appendNumber(Bytes& wire, uint32_t value)
{
    int shift = 0;
    while ((value >> shift) >= 128)
        shift += 7;
    for (; shift >= 0; shift -= 7)
        wire.push_back(((value >> shift) & 127) | (shift ? 128 : 0));
}

struct Reader
{
    const Bytes& wire;
    size_t cursor = 0;
    bool valid = true;

    uint32_t number()
    {
        uint32_t value = 0;
        for (int i = 0; i < 5 && cursor < wire.size(); ++i) {
            uint8_t octet = wire[cursor++];
            if ((i == 0 && octet == 128) || value > (UINT32_MAX >> 7))
                break;
            value = (value << 7) | (octet & 127);
            if (!(octet & 128))
                return value;
        }
        valid = false;
        return 0;
    }
};

} // namespace

class BundleLtpCla : public ApplicationBase, public UdpSocket::ICallback
{
    UdpSocket socket;
    L3Address peer;
    cMessage *timer = nullptr;
    bool sender = false, confirmed = false, started = false, deferred = false;
    simtime_t gapStart, gapEnd, timeout, expiry;
    int port = 0, attempts = 0, maxRetries = 0, ignored = 0, acknowledgments = 0;
    uint32_t engine = 0, session = 0, checkpoint = 0, report = 0;
    Bytes block;
    int64_t wireBytes = 0, repeatedBytes = 0;
    simtime_t suspended, confirmedAt;

    Bytes header(Segment type) const
    {
        Bytes bytes{type};
        appendNumber(bytes, engine);
        appendNumber(bytes, session);
        bytes.push_back(0);
        return bytes;
    }

    void transmit(const Bytes& bytes)
    {
        wireBytes += bytes.size();
        if (attempts > 1 && bytes.front() == CHECKPOINT_END)
            repeatedBytes += block.size();
        EV_INFO << "LTP session=" << session << " type=" << int(bytes.front()) << " bytes=" << bytes.size() << endl;
        socket.sendTo(new Packet("LTP", makeShared<BytesChunk>(bytes)), peer, port);
    }

    void armTimeout()
    {
        // The sender cannot expect a report while the reverse link is
        // down. Store residence and expiry continue on simulation time.
        auto due = simTime() + timeout;
        if (sender && simTime() < gapEnd && due > gapStart) {
            auto pause = gapEnd - std::max(simTime(), gapStart);
            due += pause;
            suspended += std::max(SIMTIME_ZERO, std::min(expiry, gapEnd) - std::max(simTime(), gapStart));
        }
        scheduleAt(sender ? std::min(due, expiry) : due, timer);
    }

    void sendCheckpoint()
    {
        if (simTime() >= expiry || attempts > maxRetries)
            return;
        ++attempts;
        auto bytes = header(CHECKPOINT_END);
        for (auto value : {1u, 0u, uint32_t(block.size()), checkpoint, 0u})
            appendNumber(bytes, value); // BP client, offset, length, checkpoint, original transmission.
        bytes.insert(bytes.end(), block.begin(), block.end());
        transmit(bytes);
        armTimeout();
    }

    void sendReport()
    {
        if (attempts > maxRetries || confirmed)
            return;
        if (gapStart <= simTime() && simTime() < gapEnd) {
            deferred = true;
            scheduleAt(gapEnd, timer);
            return;
        }
        ++attempts;
        auto bytes = header(REPORT);
        for (auto value : {report, checkpoint, uint32_t(block.size()), 0u, 1u, 0u, uint32_t(block.size())})
            appendNumber(bytes, value);
        if (attempts != 1 || !par("loseFirstReport").boolValue())
            transmit(bytes);
        armTimeout();
    }

    bool processSegment(const Bytes& bytes)
    {
        if (bytes.size() < 4)
            return false;
        Reader in{bytes, 1};
        if (in.number() != engine)
            return false;
        uint32_t id = in.number();
        if (!id || (session && id != session) || in.cursor >= bytes.size() || bytes[in.cursor++] != 0)
            return false;
        if (!sender && bytes[0] == CHECKPOINT_END) {
            if (in.number() != 1 || in.number() != 0)
                return false;
            uint32_t length = in.number(), serial = in.number();
            if (in.number() || !in.valid || !length || !serial || length != bytes.size() - in.cursor)
                return false;
            Bytes data(bytes.begin() + in.cursor, bytes.end());
            if (session)
                return serial == checkpoint && data == block; // The report has its own retry timer.
            session = id;
            checkpoint = serial;
            report = intuniform(1, INT_MAX - 1);
            block = std::move(data);
            send(new Packet("BPv7 block", makeShared<BytesChunk>(block)), "bundleOut");
            sendReport();
            return true;
        }
        if (sender && session && bytes[0] == REPORT) {
            uint32_t serial = in.number();
            if (!serial || (report && report != serial) || in.number() != checkpoint || in.number() != block.size() ||
                in.number() != 0 || in.number() != 1 || in.number() != 0 || in.number() != block.size() ||
                !in.valid || in.cursor != bytes.size())
                return false;
            report = serial;
            ++acknowledgments;
            auto ack = header(REPORT_ACK);
            appendNumber(ack, report);
            if (acknowledgments > 1 || !par("loseFirstAck").boolValue())
                transmit(ack);
        }
        else if (!sender && session && bytes[0] == REPORT_ACK) {
            if (in.number() != report || !in.valid || in.cursor != bytes.size())
                return false;
        }
        else
            return false;
        cancelEvent(timer);
        if (!confirmed)
            confirmedAt = simTime();
        confirmed = true;
        return true;
    }

  protected:
    int numInitStages() const override { return NUM_INIT_STAGES; }
    void initialize(int stage) override
    {
        ApplicationBase::initialize(stage);
        if (stage == INITSTAGE_LOCAL) {
            timer = new cMessage("LTP contact or retransmission");
            sender = par("sender");
            gapStart = par("gapStart");
            gapEnd = par("gapEnd");
            timeout = par("timeout");
            maxRetries = par("maxRetries");
            port = par("port");
            auto originator = par("originator").intValue();
            if (originator < 1 || originator > UINT32_MAX || gapStart < SIMTIME_ZERO || gapEnd < gapStart ||
                timeout <= SIMTIME_ZERO || maxRetries < 0 || port < 1 || port > 65535)
                throw cRuntimeError("Invalid LTP engine, contact or retransmission configuration");
            engine = originator;
        }
    }

    void handleStartOperation(LifecycleOperation *) override
    {
        if (started)
            throw cRuntimeError("Single-session LTP does not support restart");
        started = true;
        peer = L3AddressResolver().resolve(par("peerAddress"), L3AddressResolver::ADDR_IPv4);
        socket.setOutputGate(gate("socketOut"));
        socket.setCallback(this);
        socket.bind(port);
        if (sender)
            scheduleAt(par("startTime"), timer);
    }
    void handleStopOperation(LifecycleOperation *) override { cancelEvent(timer); socket.close(); }
    void handleCrashOperation(LifecycleOperation *) override { cancelEvent(timer); socket.destroy(); }

    void handleMessageWhenUp(cMessage *msg) override
    {
        if (msg != timer) {
            socket.processMessage(msg);
            return;
        }
        if (!sender) {
            sendReport();
            return;
        }
        if (!session) {
            auto agent = check_and_cast<BundleProtocolAgent *>(getModuleByPath(par("agentModule")));
            const auto& records = agent->getForwardingRecords();
            if (records.empty())
                return;
            if (records.size() != 1 || agent->usesCreditTransfers())
                throw cRuntimeError("LTP example requires a single whole bundle without spray credits");
            const auto& id = records.begin()->first;
            auto deadline = agent->getForwardingExpiry(id);
            if (!deadline || *deadline <= simTime())
                return;
            expiry = *deadline;
            auto data = agent->prepareForwardingData(id);
            if (!data || data->getByteArraySize() > 1400 || id.fragmentExtent)
                throw cRuntimeError("Expected one BPv7 block of at most 1400 bytes");
            block = data->getBytes();
            session = intuniform(1, INT_MAX - 1);
            checkpoint = intuniform(1, INT_MAX - 1);
        }
        sendCheckpoint();
    }

    void socketDataArrived(UdpSocket *, Packet *packet) override
    {
        std::unique_ptr<Packet> owner(packet);
        auto address = packet->findTag<L3AddressInd>();
        auto source = packet->findTag<L4PortInd>();
        if (!address || !source || address->getSrcAddress() != peer || source->getSrcPort() != port ||
            packet->hasBitError() || packet->getByteLength() > 1472 || !processSegment(packet->peekDataAsBytes()->getBytes()))
            ++ignored;
    }
    void socketErrorArrived(UdpSocket *, Indication *indication) override { delete indication; }
    void socketClosed(UdpSocket *) override {}
    void finish() override
    {
        ApplicationBase::finish();
        recordScalar("ltpConfirmed", confirmed);
        if (confirmed)
            recordScalar("ltpConfirmedAt", confirmedAt.dbl());
        recordScalar("ltpDeferred", deferred);
        recordScalar("ltpSuspendedSeconds", suspended.dbl());
        recordScalar("ltpAttempts", attempts);
        recordScalar("ltpWireBytes", wireBytes);
        recordScalar("ltpDuplicateBlockBytes", repeatedBytes);
        recordScalar("ltpIgnored", ignored);
    }

  public:
    ~BundleLtpCla() override { cancelAndDelete(timer); }
};

Define_Module(BundleLtpCla);

} // namespace inet::dtn

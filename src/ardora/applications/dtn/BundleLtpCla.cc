// SPDX-License-Identifier: LGPL-3.0-or-later
#include <algorithm>
#include <map>
#include <memory>

#include "ardora/applications/dtn/BundleProtocolAgent.h"
#include "ardora/applications/dtn/LtpSegment.h"
#include "inet/networklayer/common/L3AddressResolver.h"
#include "inet/networklayer/common/L3AddressTag_m.h"
#include "inet/transportlayer/common/L4PortTag_m.h"
#include "inet/transportlayer/contract/udp/UdpSocket.h"

namespace inet::dtn {

using namespace ltp;

class BundleLtpCla : public ApplicationBase, public UdpSocket::ICallback
{
    struct Outage {
        simtime_t begin, end;
    };
    struct Pending {
        Segment segment;
        simtime_t due;
        int transmissions = 0;
        std::optional<simtime_t> sentAt;

        explicit Pending(const Segment& segment) : segment(segment), due(simTime()) {}
    };
    struct Offer {
        BundleIdentity identity;
        simtime_t admissionTime;
    };
    struct Session {
        uint32_t id;
        std::optional<Offer> offer;
        Bytes block;
        std::vector<bool> known; // Received here, or claimed by the peer.
        std::vector<bool> reported; // At the sink, coverage of issued reports.
        std::optional<Segment> lastCheckpoint;
        bool endSeen = false, delivered = false, cancelled = false, confirmed = false;
        uint32_t checkpoint = 0, report = 0;
        int repairs = 0;
        simtime_t expiry = SimTime::getMaxTime();
        // One checkpoint or cancellation (key 0), or outstanding reports
        // indexed by serial. Each report needs its own acknowledgement.
        std::map<uint32_t, Pending> pending;
        std::vector<Segment> beforeCheckpoint;
        explicit Session(uint32_t id) : id(id) {}
    };

    BundleProtocolAgent *agent = nullptr;
    UdpSocket socket;
    L3Address peer;
    cMessage *timer = nullptr;
    bool sender = false, started = false, deferred = false, planned = false;
    std::optional<simtime_t> offerAt;
    simtime_t timeout, nominalReportDelay, suspended, confirmedAt;
    std::vector<Outage> outages;
    std::map<uint32_t, Session> sessions;
    std::multimap<simtime_t, Segment> acknowledgments;
    int port = 0, maxRetries = 0, maxRepairs = 0, maxSessions = 0;
    uint32_t engine = 0, segmentBytes = 0;
    int attempts = 0, confirmed = 0, ignored = 0, socketErrors = 0, repeatedCheckpoints = 0;
    int reportsAcked = 0, delivered = 0, cancelled = 0, cancelSent = 0, cancelAcks = 0;
    int64_t wireBytes = 0, repeatedBytes = 0;

    const Outage *outageAt(simtime_t time) const
    {
        for (const auto& outage : outages)
            if (outage.begin <= time && time < outage.end)
                return &outage;
        return nullptr;
    }

    void transmit(const Segment& segment)
    {
        auto bytes = segment.encode(engine);
        wireBytes += bytes.size();
        EV_INFO << "LTP session=" << segment.session << " type=" << int(segment.type) << " bytes=" << bytes.size() << endl;
        socket.sendTo(new Packet("LTP", makeShared<BytesChunk>(bytes)), peer, port);
    }

    void acknowledge(const Segment& ack)
    {
        // Preserve the single-gap experiment's immediate UDP submission.
        // An explicit outage plan instead queues all control traffic.
        const auto *outage = planned ? outageAt(simTime()) : nullptr;
        if (outage)
            acknowledgments.emplace(outage->end, ack);
        else
            transmit(ack);
    }

    void account(Pending& item)
    {
        if (!item.sentAt)
            return;
        // Even a short outage that ends before the nominal response
        // pauses the timer. In that case the deadline stays unchanged.
        for (const auto& outage : outages)
            if (outage.begin >= *item.sentAt && outage.begin <= *item.sentAt + nominalReportDelay && outage.begin < simTime())
                suspended += std::min(simTime(), outage.end) - outage.begin;
        item.sentAt.reset();
    }

    void release(Session& s)
    {
        for (auto& [key, item] : s.pending)
            account(item);
        s.offer.reset();
        s.pending.clear();
        s.beforeCheckpoint.clear();
        s.lastCheckpoint.reset();
        Bytes().swap(s.block);
        std::vector<bool>().swap(s.known);
        std::vector<bool>().swap(s.reported);
    }

    void confirm(Session& s)
    {
        if (!s.confirmed) {
            ++confirmed;
            confirmedAt = simTime();
            s.confirmed = true;
            release(s);
        }
    }

    void cancel(Session& s, std::optional<uint8_t> reason)
    {
        // Keep only the session identity as a duplicate guard once closed.
        release(s);
        if (!s.cancelled) {
            s.cancelled = true;
            ++cancelled;
        }
        if (reason) {
            Segment request{sender ? CANCEL_SENDER : CANCEL_RECEIVER, s.id};
            request.reason = *reason;
            s.pending.emplace(0, request);
        }
    }

    void sendDue(Session& s, Pending& item)
    {
        auto& segment = item.segment;
        if (segment.type == REPORT) {
            ++attempts;
            if (!item.transmissions) {
                s.reported.resize(s.block.size());
                for (const auto& range : segment.claims)
                    std::fill(s.reported.begin() + range.begin, s.reported.begin() + range.end, true);
            }
            if (attempts != 1 || !par("loseFirstReport").boolValue())
                transmit(segment);
        }
        else if (segment.type == CHECKPOINT || segment.type == CHECKPOINT_END) {
            // A timer retry repeats only the checkpoint. A repair cycle
            // sends all missing ranges, ending in one new checkpoint.
            for (const auto& data : s.beforeCheckpoint) {
                if (s.repairs)
                    repeatedBytes += data.data.size();
                transmit(data);
            }
            s.beforeCheckpoint.clear();
            ++attempts;
            if (item.transmissions || s.repairs)
                repeatedBytes += segment.data.size();
            transmit(segment);
        }
        else {
            ++cancelSent;
            transmit(segment);
        }
        ++item.transmissions;
        item.due = simTime() + timeout;
        // RFC 5326 §§6.5–6.6. A response already travelling when a
        // contact closes needs no extra time. Only charge elapsed pauses.
        if (sender || planned) {
            auto nominal = simTime() + nominalReportDelay;
            item.sentAt = simTime();
            if (auto outage = outageAt(nominal))
                item.due += outage->end - nominal;
        }
        if (sender && !s.cancelled)
            item.due = std::min(item.due, s.expiry);
    }

    void dispatch()
    {
        cancelEvent(timer);
        while (!acknowledgments.empty() && acknowledgments.begin()->first <= simTime()) {
            transmit(acknowledgments.begin()->second);
            acknowledgments.erase(acknowledgments.begin());
        }
        auto next = acknowledgments.empty() ? SimTime::getMaxTime() : acknowledgments.begin()->first;
        if (offerAt)
            next = std::min(next, *offerAt);
        for (auto& [id, s] : sessions) {
            if (s.offer) {
                if (simTime() >= s.expiry)
                    s.offer.reset();
                else if (auto gap = outageAt(simTime())) {
                    deferred = true;
                    next = std::min({next, gap->end, s.expiry});
                    continue;
                }
                else
                    startBlock(s);
            }
            for (auto& [key, item] : s.pending) {
                if (item.due <= simTime()) {
                    account(item);
                    if (sender && !s.cancelled && simTime() >= s.expiry) {
                        cancel(s, 0);
                        break;
                    }
                    if (item.transmissions > maxRetries) {
                        if (s.cancelled)
                            release(s);
                        else
                            cancel(s, 2); // RLEXC
                        break;
                    }
                    if (auto gap = outageAt(simTime())) {
                        deferred = true;
                        item.due = sender && !s.cancelled ? std::min(gap->end, s.expiry) : gap->end;
                    }
                    else
                        sendDue(s, item);
                }
            }
            for (const auto& [key, item] : s.pending)
                next = std::min(next, item.due);
        }
        if (next != SimTime::getMaxTime())
            scheduleAt(next, timer);
    }

    // RFC 5326 §6.13. Claims from every preceding report remain valid,
    // even beyond the (possibly shorter) scope of the next checkpoint.
    void queueMissing(Session& s, uint32_t upper)
    {
        for (uint32_t pos = 0; pos < upper; ) {
            if (s.known[pos]) {
                ++pos;
                continue;
            }
            const auto start = pos;
            while (pos < upper && pos - start < segmentBytes && !s.known[pos])
                ++pos;
            Segment data{DATA, s.id};
            data.offset = start;
            data.upper = pos;
            data.data.assign(s.block.begin() + start, s.block.begin() + pos);
            s.beforeCheckpoint.push_back(std::move(data));
        }
        if (s.beforeCheckpoint.empty())
            throw cRuntimeError("Empty LTP repair cycle");
        auto& last = s.beforeCheckpoint.back();
        last.type = s.repairs ? CHECKPOINT : CHECKPOINT_END;
        last.checkpoint = s.checkpoint;
        last.report = s.report;
        s.pending.emplace(0, last);
        s.beforeCheckpoint.pop_back();
    }

    void offerBundles()
    {
        agent = check_and_cast<BundleProtocolAgent *>(getModuleByPath(par("agentModule")));
        if (agent->usesCreditTransfers())
            throw cRuntimeError("LTP does not transfer spray credits");
        for (const auto& [identity, record] : agent->getForwardingRecords()) {
            auto deadline = agent->getForwardingExpiry(identity);
            if (!deadline || *deadline <= simTime())
                continue;
            if (identity.fragmentExtent || sessions.size() >= size_t(maxSessions))
                throw cRuntimeError("Expected whole BPv7 bundles within LTP session and segment limits");
            uint32_t id;
            do {
                id = intuniform(1, INT_MAX - 1);
            } while (sessions.count(id));
            Session& s = sessions.try_emplace(id, id).first->second;
            s.expiry = *deadline;
            s.offer = Offer{identity, record.admissionTime};
            s.checkpoint = intuniform(1, INT_MAX - 1);
        }
    }

    void startBlock(Session& s)
    {
        // Select identities at startTime, but count residence through the first
        // open contact. Retries and repairs must use these same serialized bytes.
        auto offer = std::move(*s.offer);
        s.offer.reset();
        const auto& records = agent->getForwardingRecords();
        auto it = records.find(offer.identity);
        if (it == records.end() || it->second.admissionTime != offer.admissionTime)
            return; // A store restart can replace a bundle under the same identity.
        auto data = agent->prepareForwardingData(offer.identity);
        if (!data || !data->getByteArraySize() || data->getByteArraySize() > std::min(MAX_BLOCK, segmentBytes * MAX_CLAIMS))
            throw cRuntimeError("Expected whole BPv7 bundles within LTP session and segment limits");
        s.block = data->getBytes();
        s.known.resize(s.block.size());
        queueMissing(s, s.block.size());
        agent->recordLtpSubmission(offer.identity);
    }

    bool receiveReport(Session& s, const Segment& segment)
    {
        auto& cp = s.pending.at(0);
        if (!cp.transmissions || segment.checkpoint != s.checkpoint || segment.upper != cp.segment.upper ||
            segment.claims.back().end != segment.upper || segment.claims.back().begin > cp.segment.offset ||
            (s.report && segment.report != s.report + 1))
            return false;
        account(cp);
        s.pending.erase(0);
        s.report = segment.report;
        for (const auto& range : segment.claims)
            std::fill(s.known.begin() + range.begin, s.known.begin() + range.end, true);
        if (std::all_of(s.known.begin(), s.known.end(), [](bool b) { return b; }))
            confirm(s);
        else if (s.repairs >= maxRepairs)
            cancel(s, 5); // RXMTCYCEXC
        else {
            ++s.repairs;
            ++s.checkpoint;
            queueMissing(s, segment.upper);
        }
        return true;
    }

    bool receiveData(Session& s, const Segment& segment)
    {
        if (s.confirmed || s.cancelled)
            return true;
        if (s.endSeen && segment.upper > s.block.size())
            return false;
        if (segment.type == CHECKPOINT_END && segment.upper < s.block.size())
            return false;
        if (segment.type == CHECKPOINT && (!s.endSeen || segment.upper >= s.block.size()))
            return false;
        if (segment.checkpoint && s.checkpoint && segment.checkpoint != s.checkpoint &&
            (segment.checkpoint != s.checkpoint + 1 || segment.type != CHECKPOINT || segment.report != s.report))
            return false;
        for (size_t i = segment.offset; i < std::min<size_t>(segment.upper, s.block.size()); ++i)
            if (s.known[i] && s.block[i] != segment.data[i - segment.offset])
                return false;

        if (segment.checkpoint && s.checkpoint == segment.checkpoint) {
            const auto& original = *s.lastCheckpoint;
            if (segment.type != original.type || segment.report != original.report ||
                segment.offset != original.offset || segment.data != original.data)
                return false;
            ++repeatedCheckpoints;
            auto it = s.pending.find(s.report);
            if (it != s.pending.end() && it->second.transmissions)
                it->second.due = simTime();
            return true;
        }
        if (segment.upper > s.block.size()) {
            s.block.resize(segment.upper);
            s.known.resize(segment.upper);
        }
        std::copy(segment.data.begin(), segment.data.end(), s.block.begin() + segment.offset);
        std::fill(s.known.begin() + segment.offset, s.known.begin() + segment.upper, true);
        if (segment.type == CHECKPOINT_END)
            s.endSeen = true;
        if (s.endSeen && !s.delivered && std::all_of(s.known.begin(), s.known.end(), [](bool b) { return b; })) {
            ++delivered;
            s.delivered = true;
            send(new Packet("BPv7 block", makeShared<BytesChunk>(s.block)), "bundleOut");
        }
        if (segment.checkpoint) {
            s.lastCheckpoint = segment;
            s.checkpoint = segment.checkpoint;
            s.report = s.report ? s.report + 1 : intuniform(1, INT_MAX - 1);
            Segment report{REPORT, s.id};
            report.report = s.report;
            report.checkpoint = s.checkpoint;
            report.upper = segment.upper;
            for (uint32_t pos = 0; pos < segment.upper; ) {
                if (!s.known[pos]) {
                    ++pos;
                    continue;
                }
                const auto begin = pos;
                while (pos < segment.upper && s.known[pos])
                    ++pos;
                report.claims.push_back({begin, pos});
            }
            if (report.claims.size() > MAX_CLAIMS || s.pending.size() >= MAX_CLAIMS) {
                cancel(s, 2);
                return true;
            }
            s.pending.emplace(s.report, report);
        }
        return true;
    }

    bool processSegment(const Segment& segment)
    {
        auto it = sessions.find(segment.session);
        if (segment.type == (sender ? CANCEL_RECEIVER : CANCEL_SENDER)) {
            acknowledge(Segment{sender ? ACK_RECEIVER : ACK_SENDER, segment.session});
            if (it != sessions.end() && !it->second.confirmed)
                cancel(it->second, std::nullopt);
            return true;
        }
        if (sender && segment.type == REPORT) {
            // Reject a new report with an inconsistent checkpoint before
            // queuing its acknowledgement. Duplicates and late reports
            // still get an RA. Repairs leave later, in dispatch().
            if (it != sessions.end()) {
                auto& s = it->second;
                if (s.offer)
                    return false; // No checkpoint has left yet.
                if (!s.confirmed && !s.cancelled && !s.pending.empty() &&
                    segment.report > s.report && !receiveReport(s, segment))
                    return false;
            }
            Segment ack{REPORT_ACK, segment.session};
            ack.report = segment.report;
            if (++reportsAcked > 1 || !par("loseFirstAck").boolValue())
                acknowledge(ack);
            return true;
        }
        if (!sender && segment.type <= CHECKPOINT_END) {
            if (it == sessions.end()) {
                if (sessions.size() >= size_t(maxSessions) || segment.type == CHECKPOINT)
                    return false;
                it = sessions.try_emplace(segment.session, segment.session).first;
            }
            return receiveData(it->second, segment);
        }
        if (it == sessions.end())
            return false;
        auto& s = it->second;
        if (segment.type == (sender ? ACK_SENDER : ACK_RECEIVER) && s.cancelled && s.pending.count(0) && s.pending.at(0).transmissions) {
            ++cancelAcks;
            release(s);
            return true;
        }
        if (!sender && segment.type == REPORT_ACK &&
            s.pending.count(segment.report) && s.pending.at(segment.report).transmissions) {
            account(s.pending.at(segment.report));
            s.pending.erase(segment.report);
            // A late data segment can fill the last gap after the report
            // was sent. The sender still needs a response to its repair.
            if (s.delivered && s.pending.empty() &&
                std::all_of(s.reported.begin(), s.reported.end(), [](bool b) { return b; }))
                confirm(s);
            return true;
        }
        return false;
    }

  protected:
    void initialize(int stage) override
    {
        ApplicationBase::initialize(stage);
        if (stage == INITSTAGE_LOCAL) {
            timer = new cMessage("LTP contact or retransmission");
            sender = par("sender");
            timeout = par("timeout");
            nominalReportDelay = par("nominalReportDelay");
            maxRetries = par("maxRetries");
            maxRepairs = par("maxRepairs");
            maxSessions = par("maxSessions");
            port = par("port");
            auto originator = par("originator").intValue();
            auto limit = par("segmentBytes").intValue();
            if (originator < 1 || originator > UINT32_MAX || timeout <= SIMTIME_ZERO ||
                nominalReportDelay < SIMTIME_ZERO || nominalReportDelay >= timeout || maxRetries < 0 ||
                maxRepairs < 0 || maxSessions < 1 || limit < 1 || limit > MAX_DATA || port < 1 || port > 65535)
                throw cRuntimeError("Invalid LTP engine, contact or retransmission configuration");
            engine = originator;
            segmentBytes = limit;
            simtime_t start = par("gapStart"), end = par("gapEnd");
            planned = !par("outages").xmlValue()->getChildren().empty();
            if (start < SIMTIME_ZERO || end < start || (planned && end > start))
                throw cRuntimeError("Specify either an LTP outage plan or one gap");
            if (end > start)
                outages.push_back({start, end});
            for (auto child : par("outages").xmlValue()->getChildren()) {
                if (std::string(child->getTagName()) != "gap" || !child->getAttribute("start") || !child->getAttribute("end"))
                    throw cRuntimeError("Expected LTP gap with start and end");
                start = SimTime::parse(child->getAttribute("start"));
                end = SimTime::parse(child->getAttribute("end"));
                if (start < SIMTIME_ZERO || end <= start || (!outages.empty() && start <= outages.back().end))
                    throw cRuntimeError("Expected ordered disjoint LTP outages");
                outages.push_back({start, end});
            }
        }
    }

    void handleStartOperation(LifecycleOperation *) override
    {
        if (started)
            throw cRuntimeError("LTP does not support restart");
        started = true;
        peer = L3AddressResolver().resolve(par("peerAddress"), L3AddressResolver::ADDR_IPv4);
        socket.setOutputGate(gate("socketOut"));
        socket.setCallback(this);
        socket.bind(port);
        if (sender) {
            offerAt = simtime_t(par("startTime"));
            scheduleAt(*offerAt, timer);
        }
    }
    void stopTimers()
    {
        cancelEvent(timer);
        for (auto& [id, s] : sessions)
            for (auto& [key, item] : s.pending)
                account(item);
    }
    void handleStopOperation(LifecycleOperation *) override { stopTimers(); socket.close(); }
    void handleCrashOperation(LifecycleOperation *) override { stopTimers(); socket.destroy(); }

    void handleMessageWhenUp(cMessage *msg) override
    {
        if (msg != timer) {
            socket.processMessage(msg);
            return;
        }
        if (offerAt && *offerAt <= simTime()) {
            offerAt.reset();
            offerBundles();
        }
        dispatch();
    }

    void socketDataArrived(UdpSocket *, Packet *packet) override
    {
        std::unique_ptr<Packet> owner(packet);
        auto address = packet->findTag<L3AddressInd>();
        auto source = packet->findTag<L4PortInd>();
        if (!address || !source || address->getSrcAddress() != peer || source->getSrcPort() != port ||
            packet->hasBitError() || packet->getByteLength() > 1472) {
            ++ignored;
            return;
        }
        auto segment = Segment::decode(packet->peekDataAsBytes()->getBytes(), engine);
        if (!segment || !processSegment(*segment))
            ++ignored;
        else
            dispatch();
    }
    void socketErrorArrived(UdpSocket *, Indication *indication) override { ++socketErrors; delete indication; }
    void socketClosed(UdpSocket *) override {}
    void finish() override
    {
        stopTimers();
        ApplicationBase::finish();
        recordScalar("ltpSessions", sessions.size());
        recordScalar("ltpDelivered", delivered);
        recordScalar("ltpCancelled", cancelled);
        recordScalar("ltpCancelSent", cancelSent);
        recordScalar("ltpCancelAcks", cancelAcks);
        recordScalar("ltpRepeatedCheckpoints", repeatedCheckpoints);
        recordScalar("ltpSocketErrors", socketErrors);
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

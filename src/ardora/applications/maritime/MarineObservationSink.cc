// SPDX-License-Identifier: LGPL-3.0-or-later

#include "ardora/applications/maritime/MarineObservationSink.h"

#include "ardora/applications/maritime/MarineNumericReading.h"
#include "ardora/applications/maritime/MarineSurvey.h"
#include "ardora/applications/maritime/MarineObservationAck.h"
#include "ardora/applications/maritime/MarineObservationCodec.h"
#include "ardora/applications/maritime/MarineObservationTiming.h"
#include "inet/common/ModuleAccess.h"
#include "inet/common/Simsignals.h"
#include "inet/networklayer/common/L3AddressResolver.h"
#include "inet/networklayer/common/L3AddressTag_m.h"
#include "inet/transportlayer/common/L4PortTag_m.h"

namespace inet {

Define_Module(MarineObservationSink);

static simsignal_t uniqueSignal = cComponent::registerSignal("unique");
static simsignal_t observationConfirmedSignal = cComponent::registerSignal("observationConfirmed");
static simsignal_t duplicatesSignal = cComponent::registerSignal("duplicates");
static simsignal_t conflictsSignal = cComponent::registerSignal("conflicts");
static simsignal_t malformedSignal = cComponent::registerSignal("malformed");
static simsignal_t uniquePayloadBytesSignal = cComponent::registerSignal("uniquePayloadBytes");
static simsignal_t observationDelaySignal = cComponent::registerSignal("observationDelay");
static simsignal_t batchItemReceivedSignal = cComponent::registerSignal("batchItemReceived");

void MarineObservationSink::initialize(int stage)
{
    ApplicationBase::initialize(stage);
    if (stage == INITSTAGE_LOCAL) {
        auto limit = par("maxPayloadBytes").intValue();
        if (limit < 0 || limit > MarineObservationCodec::MAX_IPV4_PAYLOAD_BYTES)
            throw cRuntimeError("Invalid maxPayloadBytes");
        maxPayloadBytes = limit;
        numericPayload = par("numericPayload").boolValue();
        readingUnit = MarineNumericReading::unitCode(par("numericUnit").stdstringValue());
        if (!numericPayload && readingUnit != MarineNumericReading::CELSIUS)
            throw cRuntimeError("Unit selection requires numeric payload validation");
        if (numericPayload && maxPayloadBytes < MarineNumericReading::BYTES)
            throw cRuntimeError("Numeric observations require a payload limit of at least 18 bytes");
        auto itemLimit = par("maxBatchItems").intValue();
        if (itemLimit < 0 || itemLimit > std::numeric_limits<uint16_t>::max() || (itemLimit > 0 && numericPayload))
            throw cRuntimeError("Configure a valid batch limit on a separate observation port");
        maxBatchItems = itemLimit;
        surveyRecords = par("surveyRecords");
        if (surveyRecords && (maxBatchItems || numericPayload || maxPayloadBytes < 42))
            throw cRuntimeError("Survey records need a dedicated port and at least 42 payload bytes");
        if (maxBatchItems > 0) {
            auto outerLimit = par("maxOuterRecords").intValue();
            auto historyLimit = par("maxBatchItemHistory").intValue();
            maxItemAge = par("maxItemAge");
            if (outerLimit <= 0 || historyLimit <= 0 || maxItemAge <= SIMTIME_ZERO ||
                maxPayloadBytes < MarineObservationBatch::PREFIX_BYTES + MarineObservationBatch::ITEM_BYTES)
                throw cRuntimeError("Invalid batch history limits, age limit or payload cap");
            maxOuterRecords = outerLimit;
            maxBatchItemHistory = historyLimit;
        }
    }
}

void MarineObservationSink::handleStartOperation(LifecycleOperation *)
{
    const char *address = par("localAddress");
    auto port = par("localPort").intValue();
    auto localAddress = *address ? L3AddressResolver().resolve(address) : L3Address();
    if ((*address && (localAddress.getType() != L3Address::IPv4 || localAddress.isUnspecified())) ||
        port <= 0 || port > 65535)
        throw cRuntimeError("Invalid observation sink IPv4 socket binding");
    socket.setOutputGate(gate("socketOut"));
    socket.setCallback(this);
    socket.bind(localAddress, port);
    accepting = true;
}

void MarineObservationSink::handleMessageWhenUp(cMessage *message)
{
    socket.processMessage(message);
}

void MarineObservationSink::handleStopOperation(LifecycleOperation *)
{
    accepting = false;
    socket.close();
    delayActiveOperationFinish(par("stopOperationTimeout"));
}

void MarineObservationSink::handleCrashOperation(LifecycleOperation *operation)
{
    accepting = false;
    if (operation->getRootModule() != getContainingNode(this))
        socket.destroy();
}

void MarineObservationSink::socketDataArrived(UdpSocket *, Packet *packet)
{
    acceptObservation(packet);
}

bool MarineObservationSink::acceptSurvey(const BytesChunk& wire)
{
    std::vector<survey::Reading> items;
    try {
        items = marineobservation::surveyItems(wire.getBytes());
    }
    catch (const std::invalid_argument&) {
        malformed++;
        emit(malformedSignal, 1L);
        return false;
    }
    // Validate the entire batch before committing even one new observation.
    for (const auto& r : items) {
        auto timestamp = MarineObservationCodec::decodeTimestamp(r.stampNs);
        if (!timestamp || *timestamp > simTime()) {
            malformed++;
            emit(malformedSignal, 1L);
            return false;
        }
        auto prior = surveyLedger.accepted.find(r.key());
        if (prior != surveyLedger.accepted.end() && prior->second != r.encode()) {
            conflicts++;
            emit(conflictsSignal, 1L);
            return false;
        }
    }
    for (const auto& r : items) {
        received++;
        auto record = r.encode();
        if (surveyLedger.receive(record) == survey::Receipt::New) {
            unique++;
            uniquePayloadBytes += record.size();
            emit(uniqueSignal, 1L);
            emit(uniquePayloadBytesSignal, static_cast<intval_t>(record.size()));
            emit(observationDelaySignal, simTime() - *MarineObservationCodec::decodeTimestamp(r.stampNs));
        }
        else {
            duplicates++;
            emit(duplicatesSignal, 1L);
        }
    }
    return true;
}

void MarineObservationSink::acceptObservation(Packet *packet)
{
    std::unique_ptr<Packet> owned(packet);
    if (!accepting)
        return;
    simtime_t creationTime;
    auto header = MarineObservationCodec::readHeader(*packet, maxPayloadBytes, simTime(), creationTime);
    const auto bytes = header ? MarineObservationCodec::readBytes(*packet) : nullptr;
    if (bytes == nullptr ||
        (numericPayload && !MarineNumericReading::isValid(bytes->getBytes().data() + MarineObservationCodec::HEADER_BYTES,
                                                         header->getPayloadLength(), readingUnit))) {
        malformed++;
        if (maxBatchItems > 0)
            rejectedBatches++;
        emit(malformedSignal, 1L);
        return;
    }

    std::vector<MarineObservationBatch::Item> acceptedItems;
    if (maxBatchItems > 0 && !acceptBatch(*header, bytes, creationTime, acceptedItems))
        return;
    bool confirmed;
    if (surveyRecords)
        confirmed = acceptSurvey(*bytes);
    else {
        received++;
        auto identity = std::make_pair(header->getSourceId(), header->getSequence());
        auto [first, inserted] = firstRecords.try_emplace(identity, bytes);
        confirmed = inserted || bytes->getBytes() == first->second->getBytes();
        if (inserted) {
            unique++;
            auto payloadBytes = header->getPayloadLength();
            uniquePayloadBytes += payloadBytes;
            emit(uniqueSignal, 1L);
            emit(uniquePayloadBytesSignal, static_cast<intval_t>(payloadBytes));
            emit(observationDelaySignal, simTime() - creationTime);
        }
        else {
            duplicates++;
            if (!confirmed)
                conflicts++;
            emit(duplicatesSignal, 1L);
            if (!confirmed)
                emit(conflictsSignal, 1L);
        }
    }
    if (confirmed && hasListeners(observationConfirmedSignal))
        emit(observationConfirmedSignal, packet);
    if (confirmed && par("acknowledgeObservations").boolValue()) {
        auto address = packet->findTag<L3AddressInd>();
        auto port = packet->findTag<L4PortInd>();
        if (address && port && socket.isOpen() && port->getSrcPort() > 0) {
            auto ack = new Packet("observationAck", makeShared<BytesChunk>(marineobservation::acknowledgment(*bytes, surveyRecords)));
            socket.sendTo(ack, address->getSrcAddress(), port->getSrcPort());
        }
    }
    emit(packetReceivedSignal, packet);
    for (const auto& item : acceptedItems)
        emitBatchItem(header->getSourceId(), item);
}

void MarineObservationSink::expireBatchHistory(simtime_t now)
{
    for (auto it = batchExpiry.begin(); it != batchExpiry.end();) {
        if (it->second <= now) {
            firstRecords.erase(it->first);
            it = batchExpiry.erase(it);
        }
        else
            ++it;
    }
    for (auto it = batchItems.begin(); it != batchItems.end();) {
        if (it->second.expiry <= now)
            it = batchItems.erase(it);
        else
            ++it;
    }
}

bool MarineObservationSink::acceptBatch(const MarineObservationHeader& header, const Ptr<const BytesChunk>& bytes,
                                       simtime_t creationTime, std::vector<MarineObservationBatch::Item>& acceptedItems)
{
    auto reject = [&]() {
        rejectedBatches++;
        return false;
    };
    auto conflict = [&]() {
        conflicts++;
        emit(conflictsSignal, 1L);
        return reject();
    };
    auto items = MarineObservationBatch::decode(bytes->getBytes().data() + MarineObservationCodec::HEADER_BYTES,
                                               header.getPayloadLength(), header.getCreationTimeNs(),
                                               maxBatchItems, maxPayloadBytes);
    if (!items) {
        malformed++;
        emit(malformedSignal, 1L);
        return reject();
    }
    simtime_t now = simTime();
    expireBatchHistory(now);
    Identity identity{header.getSourceId(), header.getSequence()};
    auto retained = firstRecords.find(identity);
    if (retained != firstRecords.end())
        return retained->second->getBytes() == bytes->getBytes() || conflict();
    if (firstRecords.size() == maxOuterRecords || maxItemAge > SimTime::getMaxTime() - creationTime)
        return reject();

    std::vector<RetainedItem> newItems;
    for (const auto& item : *items) {
        simtime_t generated = *MarineObservationCodec::decodeTimestamp(item.generationNs);
        // Batch decoding guarantees generated <= creationTime, whose deadline fits above.
        if (now - generated >= maxItemAge)
            return reject();
        auto previous = batchItems.find({header.getSourceId(), item.sampleSequence});
        if (previous == batchItems.end())
            newItems.push_back({item, generated + maxItemAge});
        else if (previous->second.item.generationNs != item.generationNs || previous->second.item.reading != item.reading)
            return conflict();
    }
    if (newItems.size() > maxBatchItemHistory - batchItems.size())
        return reject();

    batchExpiry.emplace(identity, creationTime + maxItemAge);
    for (const auto& entry : newItems)
        batchItems.emplace(Identity{header.getSourceId(), entry.item.sampleSequence}, entry);
    uniqueBatchItems += newItems.size();
    duplicateBatchItems += items->size() - newItems.size();
    for (const auto& entry : newItems)
        acceptedItems.push_back(entry.item);
    return true;
}

void MarineObservationSink::emitBatchItem(uint32_t sourceId, const MarineObservationBatch::Item& item)
{
    auto header = makeShared<MarineObservationHeader>();
    header->setSourceId(sourceId);
    header->setSequence(item.sampleSequence);
    header->setCreationTimeNs(item.generationNs);
    header->setPayloadLength(item.reading.size());
    Packet packet("observation batch item", header);
    packet.insertAtBack(makeShared<BytesChunk>(std::vector<uint8_t>(item.reading.begin(), item.reading.end())));
    emit(batchItemReceivedSignal, &packet);
}

void MarineObservationSink::socketErrorArrived(UdpSocket *, Indication *indication)
{
    delete indication;
}

void MarineObservationSink::socketClosed(UdpSocket *)
{
    if (operationalState == State::STOPPING_OPERATION)
        finishActiveOperation();
}

void MarineObservationSink::finish()
{
    ApplicationBase::finish();
    recordScalar("received", received);
    recordScalar("unique", unique);
    recordScalar("duplicates", duplicates);
    recordScalar("conflicts", conflicts);
    recordScalar("malformed", malformed);
    recordScalar("uniquePayloadBytes", uniquePayloadBytes);
    ASSERT(received == unique + duplicates);
    if (maxBatchItems > 0) {
        recordScalar("uniqueBatchItems", uniqueBatchItems);
        recordScalar("duplicateBatchItems", duplicateBatchItems);
        recordScalar("rejectedBatches", rejectedBatches);
    }
}

/**
 * @ingroup maritime_observations
 *
 * Collects confirmations at the receiving host only. The gateway learns
 * about delivery through a datagram traversing the simulated return path.
 */
class MarineReceiptSender : public ApplicationBase, public cListener, public UdpSocket::ICallback
{
  private:
    UdpSocket socket;
    L3Address destination;
    std::vector<marineobservation::AvailabilityInterval> availability;
    using cListener::finish;
    std::set<Packet *> pending;
    int64_t sent = 0;
    int64_t unavailable = 0;
    int64_t errors = 0;

  protected:
    void clearPending()
    {
        for (auto *packet : pending)
            cancelAndDelete(packet);
        pending.clear();
    }

    void submit(Packet *ack)
    {
        if (marineobservation::getNextServiceTime(simTime(), simTime(), availability) != simTime()) {
            unavailable++;
            delete ack;
            return;
        }
        socket.sendTo(ack, destination, par("destPort").intValue());
        sent++;
    }

    ~MarineReceiptSender() override { clearPending(); }

    virtual int numInitStages() const override { return NUM_INIT_STAGES; }

    virtual void initialize(int stage) override
    {
        ApplicationBase::initialize(stage);
        if (stage == INITSTAGE_LOCAL) {
            if (simtime_t(par("receiptDelay")) < SIMTIME_ZERO || simtime_t(par("replayDelay")) < SIMTIME_ZERO)
                throw cRuntimeError("Receipt delays cannot be negative");
            availability = marineobservation::readAvailability(par("availability"));
            for (auto name : {"localPort", "destPort"})
                if (par(name).intValue() <= 0 || par(name).intValue() > 65535)
                    throw cRuntimeError("Invalid receipt port %s", name);
            cStringTokenizer paths(par("sinkModules").stringValue());
            if (!paths.hasMoreTokens())
                throw cRuntimeError("Specify at least one local observation sink");
            while (paths.hasMoreTokens()) {
                auto sink = dynamic_cast<MarineObservationSink *>(getModuleByPath(paths.nextToken()));
                if (!sink || getContainingNode(sink) != getContainingNode(this))
                    throw cRuntimeError("Receipt sender requires observation sinks on its own host");
                sink->subscribe(observationConfirmedSignal, this);
            }
        }
    }

    virtual void handleStartOperation(LifecycleOperation *) override
    {
        auto local = L3AddressResolver().resolve(par("localAddress"));
        destination = L3AddressResolver().resolve(par("destAddress"));
        if (local.isUnspecified() || destination.isUnspecified() ||
            local.getType() != L3Address::IPv4 || destination.getType() != L3Address::IPv4)
            throw cRuntimeError("Receipt sender requires IPv4 endpoints");
        socket.setCallback(this);
        socket.setOutputGate(gate("socketOut"));
        socket.bind(local, par("localPort").intValue());
    }

    virtual void receiveSignal(cComponent *source, simsignal_t, cObject *value, cObject *) override
    {
        Enter_Method_Silent();
        if (operationalState != State::OPERATING || !socket.isOpen() ||
            marineobservation::getNextServiceTime(simTime(), simTime(), availability) != simTime()) {
            unavailable++;
            return;
        }
        auto data = check_and_cast<Packet *>(value)->peekDataAsBytes();
        auto bytes = marineobservation::acknowledgment(*data, source->par("surveyRecords").boolValue());
        auto ack = new Packet("observationReceipt", makeShared<BytesChunk>(bytes));
        simtime_t delay = par("receiptDelay");
        simtime_t replay = par("replayDelay");
        if (replay > SIMTIME_ZERO) {
            auto copy = ack->dup();
            pending.insert(copy);
            scheduleAfter(delay + replay, copy);
        }
        if (delay > SIMTIME_ZERO) {
            pending.insert(ack);
            scheduleAfter(delay, ack);
        }
        else
            submit(ack);
    }

    virtual void handleMessageWhenUp(cMessage *msg) override
    {
        if (msg->isSelfMessage()) {
            auto packet = check_and_cast<Packet *>(msg);
            pending.erase(packet);
            submit(packet);
        }
        else
            socket.processMessage(msg);
    }
    virtual void socketDataArrived(UdpSocket *, Packet *packet) override { delete packet; }
    virtual void socketErrorArrived(UdpSocket *, Indication *error) override { errors++; delete error; }
    virtual void socketClosed(UdpSocket *) override
    {
        if (operationalState == State::STOPPING_OPERATION)
            finishActiveOperation();
    }

    virtual void handleStopOperation(LifecycleOperation *) override
    {
        clearPending();
        socket.close();
        delayActiveOperationFinish(par("stopOperationTimeout"));
    }

    virtual void handleCrashOperation(LifecycleOperation *operation) override
    {
        clearPending();
        if (operation->getRootModule() != getContainingNode(this))
            socket.destroy();
    }

    virtual void finish() override
    {
        ApplicationBase::finish();
        recordScalar("receiptsSent", sent);
        recordScalar("receiptsUnavailable", unavailable);
        recordScalar("receiptErrors", errors);
    }
};

Define_Module(MarineReceiptSender);

} // namespace inet

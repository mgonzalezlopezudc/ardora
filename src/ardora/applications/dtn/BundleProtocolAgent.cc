//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#include "ardora/applications/dtn/BundleProtocolAgent.h"
#include "ardora/applications/dtn/BundleUdpCla.h"
#include "ardora/applications/dtn/BundleContactRouting.h"
#include "ardora/applications/dtn/IBundleSecurity.h"

#include <algorithm>
#include <cstdio>
#include <fstream>
#include <limits>
#include <memory>
#include <set>
#include <stdexcept>

#include "inet/common/packet/Packet.h"
#include "inet/common/packet/chunk/BytesChunk.h"

namespace inet::dtn {

Define_Module(BundleProtocolAgent);

static const simsignal_t receptionStartedSignal = cComponent::registerSignal("bundleReceptionStarted");

BundleProtocolAgent::Reception::Reception(BundleProtocolAgent& agent) :
    agent(agent), previous(agent.reception)
{
    agent.reception = this;
}

BundleProtocolAgent::Reception::~Reception()
{
    agent.reception = previous;
}

void BundleProtocolAgent::Reception::identify(const BundleDecodeResult& decoded)
{
    if (decoded.primaryEnd) {
        identity = BundleIdentity::fromDecoded(decoded);
        agent.announceDispatchPending(*identity);
    }
}

bool BundleProtocolAgent::Reception::matches(const BundleIdentity& subject) const
{
    return identity && !(*identity < subject) && !(subject < *identity);
}

BundleProtocolAgent::~BundleProtocolAgent()
{
    cancelAndDelete(expiryTimer);
}

void BundleProtocolAgent::initialize(int stage)
{
    ApplicationBase::initialize(stage);
    if (stage == INITSTAGE_LOCAL) {
        const auto configuredSource = BundleEncoding::normalizeEndpoint(par("sourceEid").stringValue(), true);
        const auto offset = par("epochOffsetMs").intValue();
        const auto maxRecords = par("maxRecords").intValue();
        const auto maxTombstones = par("maxTombstones").intValue();
        const auto maxStoredBytes = par("maxStoredBytes").intValue();
        const auto reassemblyBudget = par("maxReassemblyBytes").intValue();
        const auto reassemblyLimit = par("maxReassemblies").intValue();
        const auto reassemblyReportLimit = par("maxReassemblyReportSubjects").intValue();
        const auto hopLimitReportLimit = par("maxHopLimitReportSubjects").intValue();
        const auto fragmentPayload = par("fragmentPayloadBytes").intValue();
        const auto refragmentPayload = par("refragmentPayloadBytes").intValue();
        if (!configuredSource || offset <= 0 ||
            maxRecords <= 0 || maxTombstones <= 0 || maxStoredBytes <= 0 || reassemblyBudget < 0 ||
            (reassemblyBudget > 0 && reassemblyLimit <= 0) || reassemblyReportLimit < 0 || hopLimitReportLimit < 0 || fragmentPayload < 0 ||
            fragmentPayload > static_cast<int64_t>(BundleEncoding::MAX_BUNDLE_BYTES) || refragmentPayload < 0 ||
            refragmentPayload > static_cast<int64_t>(BundleEncoding::MAX_BUNDLE_BYTES))
            throw cRuntimeError("Invalid bundle agent configuration");
        maxReassemblyBytes = reassemblyBudget;
        maxReassemblyReportSubjects = reassemblyReportLimit;
        maxHopLimitReportSubjects = hopLimitReportLimit;
        if (maxReassemblyBytes)
            maxReassemblies = reassemblyLimit;
        fragmentPayloadBytes = fragmentPayload;
        forwardFragments = par("forwardFragments");
        forwardHopCount = par("forwardHopCount");
        attachPreviousNode = par("attachPreviousNode");
        refragmentPayloadBytes = refragmentPayload;
        if (refragmentPayloadBytes && !forwardFragments)
            throw cRuntimeError("Refragmentation requires fragment forwarding");
        sourceEid = *configuredSource;
        const char *securityPath = par("securityModule").stringValue();
        if (*securityPath)
            security = check_and_cast<IBundleSecurity *>(getModuleByPath(securityPath));
        enableDeliveryReports = par("enableDeliveryReports");
        retireOnTcpNotAcceptable = par("retireOnTcpNotAcceptable");
        retireDeliveredBundles = par("retireDeliveredBundles");
        if (retireDeliveredBundles && !enableDeliveryReports)
            throw cRuntimeError("Retiring delivered bundles requires delivery reports");
        enableReceptionReports = par("enableReceptionReports");
        enableForwardingReports = par("enableForwardingReports");
        enableDeletionReports = par("enableDeletionReports");
        const auto reportLifetime = par("deliveryReportLifetimeMs").intValue();
        if (statusReportsEnabled() && (reportLifetime < 1 || !BundleEncoding::normalizeAdministrativeEndpoint(sourceEid)))
            throw cRuntimeError("Status reports require an administrative endpoint and a positive lifetime");
        deliveryReportLifetimeMs = statusReportsEnabled() ? reportLifetime : 0;
        if (SimTime::getScaleExp() > -3)
            throw cRuntimeError("Simulation resolution cannot represent one millisecond");
        epochOffsetMs = offset;
        ticksPerMs = SimTime(1, SIMTIME_MS).raw();
        store.emplace(maxRecords, maxTombstones, maxStoredBytes);
        persistentStore = par("persistentStore");
        bool exporting = *par("exportQueueFile").stringValue();
        bool importing = *par("importQueueFile").stringValue();
        if ((exporting || importing) && (!persistentStore || exporting == importing))
            throw cRuntimeError("Queue transfer requires persistentStore and exactly one import or export file");
        udpCla = getConfiguredUdpCla();
        if (udpCla) {
            const auto copies = udpCla->getConfiguredSprayCopies();
            if (copies < 0 || copies > UINT16_MAX || (copies != 0 && SimTime::getScaleExp() != -9))
                throw cRuntimeError("Spray-and-Wait requires a 16-bit credit budget and nanosecond simulation ticks");
            initialCredits = copies;
            if (initialCredits && (fragmentPayloadBytes || forwardFragments || statusReportsEnabled()))
                throw cRuntimeError("Spray-and-Wait requires whole bundles without status reports");
        }
        localClock = par("accurateClock").boolValue() ? BundleClock::ACCURATE : BundleClock::UNCERTAIN;
        zeroCreationTime = localClock == BundleClock::UNCERTAIN || par("zeroCreationTime").boolValue();
        if (zeroCreationTime && (security || fragmentPayloadBytes || statusReportsEnabled() || exporting || importing ||
                                 initialCredits || (udpCla && (udpCla->isBlindReplicationConfigured() || udpCla->isScheduledRoutingConfigured()))))
            throw cRuntimeError("Zero creation time requires plain whole data without reports, queue transfers or replication");
        if (persistentStore && initialCredits)
            throw cRuntimeError("Persistent bundle storage cannot restore volatile Spray-and-Wait credits");
        if (forwardHopCount && (security || initialCredits || (udpCla && udpCla->isBlindReplicationConfigured())))
            throw cRuntimeError("Hop Count forwarding requires unprotected bundles and static routes");
        if (attachPreviousNode && (security || initialCredits || (udpCla && udpCla->isBlindReplicationConfigured()) ||
                                   !BundleEncoding::normalizeAdministrativeEndpoint(sourceEid)))
            throw cRuntimeError("Previous Node attachment requires a node ID, unprotected bundles and static routes");
        bpsecWaypoint = par("bpsecWaypoint");
        acceptBpsecWaypointHopCount = par("acceptBpsecWaypointHopCount");
        const auto residenceLimit = par("maxDataBundleResidence").intValue();
        if (residenceLimit < 0 ||
            (residenceLimit && (security || bpsecWaypoint || acceptBpsecWaypointHopCount || initialCredits ||
                                fragmentPayloadBytes || forwardFragments || maxReassemblyBytes)))
            throw cRuntimeError("A data bundle residence cap requires unprotected whole bundles without credit transfers");
        maxDataBundleResidenceMs = residenceLimit;
        deleteOnNoKnownRoute = par("deleteOnNoKnownRoute");
        deleteOnNoTimelyContact = par("deleteOnNoTimelyContact");
        if ((deleteOnNoKnownRoute || deleteOnNoTimelyContact) &&
            (!udpCla || gate("bundleIn")->getPathStartGate() != udpCla->gate("bundleOut") ||
             security || bpsecWaypoint || acceptBpsecWaypointHopCount || initialCredits ||
             udpCla->isBlindReplicationConfigured() || fragmentPayloadBytes || forwardFragments || maxReassemblyBytes))
            throw cRuntimeError("Routing deletion requires the owning static UDP layer and unprotected whole bundles");
        if ((bpsecWaypoint || acceptBpsecWaypointHopCount) &&
            (!udpCla || gate("bundleIn")->getPathStartGate() != udpCla->gate("bundleOut") ||
             initialCredits || udpCla->isBlindReplicationConfigured()))
            throw cRuntimeError("The BPSec waypoint profile requires the owning static UDP convergence layer");
        if (localClock == BundleClock::UNCERTAIN && (bpsecWaypoint || acceptBpsecWaypointHopCount))
            throw cRuntimeError("The protected waypoint profile requires an accurate local clock");
        if (bpsecWaypoint) {
            const auto source = BundleEncoding::normalizeAdministrativeEndpoint(par("bpsecWaypointSource").stringValue());
            const auto destination = BundleEncoding::normalizeEndpoint(par("bpsecWaypointDestination").stringValue(), false);
            const auto residence = par("bpsecWaypointMaxResidence").intValue();
            if (acceptBpsecWaypointHopCount || security || statusReportsEnabled() || attachPreviousNode ||
                fragmentPayloadBytes || forwardFragments || maxReassemblyBytes || !source || !destination ||
                !BundleEncoding::normalizeAdministrativeEndpoint(sourceEid) ||
                BundleEncoding::isSameNode(*source, sourceEid) || BundleEncoding::isSameNode(*destination, sourceEid) ||
                BundleEncoding::isSameNode(*source, *destination) || residence <= 0 ||
                gateSize("producerIn") || gateSize("registrationIn"))
                throw cRuntimeError("Invalid dedicated BPSec waypoint configuration");
            bpsecWaypointSource = *source;
            bpsecWaypointDestination = *destination;
            bpsecWaypointMaxResidence = residence;
        }
        expiryTimer = new cMessage("bundle expiry");
        expiryTimer->setSchedulingPriority(1);

        producerIds = cStringTokenizer(par("producerIds").stringValue()).asVector();
        const auto serviceEids = cStringTokenizer(par("localServiceEids").stringValue()).asVector();
        if (gateSize("producerIn") != gateSize("producerOut") || gateSize("registrationIn") != gateSize("consumerOut") ||
            producerIds.size() != static_cast<size_t>(gateSize("producerIn")) ||
            serviceEids.size() != static_cast<size_t>(gateSize("registrationIn")))
            throw cRuntimeError("Bundle agent gate arrays do not match configured producers and services");
        if (std::set<std::string>(producerIds.begin(), producerIds.end()).size() != producerIds.size())
            throw cRuntimeError("Duplicate bundle producer ID");
        for (size_t i = 0; i < serviceEids.size(); ++i) {
            const auto eid = BundleEncoding::normalizeEndpoint(serviceEids[i], false);
            if (!eid || !BundleEncoding::isSameNode(*eid, sourceEid) ||
                !services.emplace(*eid, Service{static_cast<int>(i)}).second)
                throw cRuntimeError("Invalid or duplicate local service EID: %s", serviceEids[i].c_str());
        }
        for (const auto& name : cStringTokenizer(par("abandonOnFailureEids").stringValue()).asVector()) {
            const auto eid = BundleEncoding::normalizeEndpoint(name, false);
            auto service = eid ? services.find(*eid) : services.end();
            if (service == services.end() || service->second.abandonOnFailure)
                throw cRuntimeError("Unknown or duplicate abandonment service EID: %s", name.c_str());
            service->second.abandonOnFailure = true;
        }
    }
}

uint64_t BundleProtocolAgent::getCurrentDtnTime() const
{
    return epochOffsetMs + simTime().raw() / ticksPerMs;
}

bool BundleProtocolAgent::isRepresentableExpiry(uint64_t expiryMs) const
{
    return expiryMs >= epochOffsetMs && expiryMs - epochOffsetMs <= SimTime::getMaxTime().raw() / ticksPerMs;
}

BundleUdpCla *BundleProtocolAgent::getConfiguredUdpCla() const
{
    const char *path = par("udpClaModule").stringValue();
    return *path ? check_and_cast<BundleUdpCla *>(getModuleByPath(path)) : nullptr;
}

bool BundleProtocolAgent::isScheduledUdpRoutingConfigured() const
{
    const auto adapter = getConfiguredUdpCla();
    return adapter && adapter->isScheduledRoutingConfigured();
}

bool BundleProtocolAgent::supportsScheduledUdpRouting() const
{
    return !deleteOnNoKnownRoute && !deleteOnNoTimelyContact && !maxDataBundleResidenceMs &&
           !attachPreviousNode && !forwardHopCount && !forwardFragments && !bpsecWaypoint &&
           !acceptBpsecWaypointHopCount && !security && !fragmentPayloadBytes &&
           !refragmentPayloadBytes && !maxReassemblyBytes;
}

std::optional<BundleProtocolAgent::ScheduledSnapshot> BundleProtocolAgent::getScheduledSnapshot(const BundleIdentity& identity, bool recovery) const
{
    Enter_Method_Silent();
    if (!store || storeOffline)
        return std::nullopt;
    const auto record = forwardingRecords.find(identity);
    if (record == forwardingRecords.end() || record->second.udpAttempted != recovery ||
        (recovery && record->second.onwardContacts.empty()))
        return std::nullopt;
    const auto entry = store->entries.find(identity);
    if (entry == store->entries.end() || !entry->second.wire || entry->second.expiryMs <= getCurrentDtnTime())
        return std::nullopt;
    const auto decoded = BundleEncoding::decodeEnvelope(*entry->second.wire, getCurrentDtnTime());
    if (!BundleContactRouting::eligible(decoded, record->second.ageBlock || record->second.hopCountBlock ||
                                                record->second.previousNodeRewrite))
        return std::nullopt;
    const auto expiry = BundleContactRouting::deadline(entry->second.expiryMs, epochOffsetMs, ticksPerMs);
    const auto destination = BundleContactRouting::nodeForEndpoint(decoded.primary.destination);
    if (!expiry || !destination)
        return std::nullopt;
    return ScheduledSnapshot{entry->second.wire->size(), *destination, *expiry};
}

bool BundleProtocolAgent::isUnknownLocalService(const std::string& destination) const
{
    return BundleEncoding::isSameNode(destination, sourceEid) && services.find(destination) == services.end();
}

bool BundleProtocolAgent::supportsHopCount(const BundleDecodeResult& decoded) const
{
    if (!decoded.hopCountBlock)
        return true;
    const auto& hop = *decoded.hopCountBlock;
    if (services.count(decoded.primary.destination))
        return hop.count <= hop.limit;
    return forwardHopCount && !decoded.primary.administrative && hop.count < hop.limit;
}

bool BundleProtocolAgent::acceptsDestination(const BundleDecodeResult& decoded) const
{
    const auto& primary = decoded.primary;
    if (primary.administrative && BundleEncoding::isSameNode(primary.destination, sourceEid))
        return primary.destination == sourceEid;
    return !isUnknownLocalService(primary.destination);
}

bool BundleProtocolAgent::statusReportsEnabled() const
{
    return enableDeliveryReports || enableReceptionReports || enableForwardingReports || enableDeletionReports;
}

bool BundleProtocolAgent::reportEnabled(BundleStatusAssertion assertion) const
{
    switch (assertion) {
        case BundleStatusAssertion::RECEPTION: return enableReceptionReports;
        case BundleStatusAssertion::FORWARDING: return enableForwardingReports;
        case BundleStatusAssertion::DELIVERY: return enableDeliveryReports;
        case BundleStatusAssertion::DELETION: return enableDeletionReports;
    }
    return false;
}

void BundleProtocolAgent::purgeExpired(uint64_t nowMs, bool reportDeletions)
{
    for (auto entry = hopLimitReportSubjects.begin(); entry != hopLimitReportSubjects.end();) {
        if (entry->second <= nowMs)
            entry = hopLimitReportSubjects.erase(entry);
        else
            ++entry;
    }
    std::vector<BundleStore::ExpiredReportSubject> reportSubjects;
    bool pruned = false;
    for (auto entry = reassemblies.begin(); entry != reassemblies.end();) {
        if (entry->second.expiry <= nowMs) {
            reassemblyBytes -= entry->second.retainedBytes();
            reassemblyReportSubjects -= entry->second.expiryReports.size();
            if (reportDeletions)
                for (auto& subject : entry->second.expiryReports)
                    reportSubjects.push_back(std::move(subject));
            entry = reassemblies.erase(entry);
            pruned = true;
        }
        else
            ++entry;
    }
    if (auto next = store->getNextExpiry(); next && *next <= nowMs) {
        const auto bytesBefore = store->getByteCount();
        expired += store->expire(nowMs, enableDeletionReports && reportDeletions ? &reportSubjects : nullptr);
        expiredBytes += bytesBefore - store->getByteCount();
        pruned = true;
        for (auto entry = forwardingRecords.begin(); entry != forwardingRecords.end();) {
            if (!store->containsRecord(entry->first))
                entry = forwardingRecords.erase(entry);
            else
                ++entry;
        }
    }
    if (pruned)
        for (auto& [eid, service] : services)
            service.pending.remove_if([this](const PendingDelivery& entry) {
                return entry.reassembled ? !reassemblies.count(entry.identity) : !store->containsRecord(entry.identity);
            });
    for (const auto& subject : reportSubjects)
        generateStatusReport(subject.primary, BundleStatusAssertion::DELETION, nowMs, subject.fragmentExtent, subject.reason);
}

void BundleProtocolAgent::scheduleExpiry()
{
    auto next = store->getNextExpiry();
    for (const auto& entry : reassemblies)
        if (!next || entry.second.expiry < *next)
            next = entry.second.expiry;
    for (const auto& entry : hopLimitReportSubjects)
        if (!next || entry.second < *next)
            next = entry.second;
    if (!next) {
        cancelEvent(expiryTimer);
        return;
    }
    const auto expiryValue = BundleContactRouting::deadline(*next, epochOffsetMs, ticksPerMs);
    if (!expiryValue)
        throw cRuntimeError("Bundle expiry is outside the simulation time domain");
    const auto expiry = *expiryValue;
    if (!expiryTimer->isScheduled() || expiryTimer->getArrivalTime() != expiry)
        rescheduleAt(expiry, expiryTimer);
}

void BundleProtocolAgent::exportQueue(const char *path) const
{
    // A retained copy can already be in flight or confirmed by a peer.
    if (udpSubmitted || ltpSubmitted)
        throw cRuntimeError("Queue export requires unsent locally originated whole bundles");
    if (store->entries.size() != forwardingRecords.size() || !reassemblies.empty() || !hopLimitReportSubjects.empty())
        throw cRuntimeError("Queue export cannot discard local delivery, reassembly or duplicate history");
    for (const auto& [identity, record] : forwardingRecords)
        if (identity.source != sourceEid || identity.fragmentExtent || record.udpAttempted || record.forwardingReported ||
            record.ageBlock || record.hopCountBlock || record.previousNodeRewrite || record.routingDeletionExpiry ||
            identity.creationMs != epochOffsetMs + record.admissionTime.raw() / ticksPerMs)
            throw cRuntimeError("Queue export requires unsent locally originated whole bundles");

    std::string temporary = std::string(path) + ".tmp";
    std::ofstream output(temporary, std::ios::binary);
    output << "INET-BP7-1 " << sourceEid << ' ' << epochOffsetMs << ' ' << ticksPerMs << ' '
           << maxDataBundleResidenceMs << ' ' << simTime().raw() << ' ' << forwardingRecords.size() << '\n';
    for (const auto& [identity, record] : forwardingRecords) {
        const auto& wire = *store->entries.at(identity).wire;
        output << record.admissionTime.raw() << ' ' << wire.size() << '\n';
        output.write(reinterpret_cast<const char *>(wire.data()), wire.size());
    }
    output.close();
    if (!output || std::rename(temporary.c_str(), path))
        throw cRuntimeError("Cannot publish bundle queue '%s'", path);
}

void BundleProtocolAgent::importQueue(const char *path)
{
    if (accepted || lastCreationMs || !store->entries.empty() || !reassemblies.empty() || !hopLimitReportSubjects.empty())
        throw cRuntimeError("Queue import requires an unused agent");
    std::ifstream input(path, std::ios::binary);
    std::string version, source;
    uint64_t epoch, scale, residence;
    int64_t saved;
    size_t count;
    if (!(input >> version >> source >> epoch >> scale >> residence >> saved >> count) || input.get() != '\n' ||
        version != "INET-BP7-1" || source != sourceEid || epoch != epochOffsetMs || scale != ticksPerMs ||
        residence != maxDataBundleResidenceMs || saved < 0 || saved / ticksPerMs >= simTime().raw() / ticksPerMs ||
        count > store->maxRecords)
        throw cRuntimeError("Missing or incompatible bundle queue '%s'", path);
    // Validate the entire file before exposing records to a contact. Replaying admission
    // at its original time preserves both the residence cap and the absolute lifetime.
    BundleStore staged(store->maxRecords, store->maxTombstones, store->maxBytes);
    std::map<BundleIdentity, ForwardingRecord> records;
    for (size_t i = 0; i < count; ++i) {
        int64_t admission;
        size_t length;
        if (!(input >> admission >> length) || input.get() != '\n' || admission < 0 || admission > saved ||
            !length || length > BundleEncoding::MAX_BUNDLE_BYTES || !staged.hasCapacity(length))
            throw cRuntimeError("Invalid bundle queue entry %zu", i);
        std::vector<uint8_t> wire(length);
        if (!input.read(reinterpret_cast<char *>(wire.data()), length))
            throw cRuntimeError("Truncated bundle queue entry %zu", i);
        auto nowMs = epochOffsetMs + admission / ticksPerMs;
        auto decoded = BundleEncoding::decode(wire, nowMs);
        if (decoded.status != BundleDecodeStatus::ACCEPTED || decoded.primary.source != sourceEid ||
            decoded.primary.creationMs != nowMs || decoded.primary.administrative || decoded.primary.requestsStatusReport() ||
            decoded.ageBlock || decoded.hopCountBlock || decoded.previousNodeBlock || !isRepresentableExpiry(decoded.expiryMs) ||
            BundleEncoding::isSameNode(decoded.primary.destination, sourceEid))
            throw cRuntimeError("Invalid queued bundle %zu", i);
        auto expiry = maxDataBundleResidenceMs ? nowMs + std::min(maxDataBundleResidenceMs, decoded.expiryMs - nowMs) : decoded.expiryMs;
        auto result = staged.admitDecoded(std::move(wire), decoded, nowMs, expiry, maxDataBundleResidenceMs != 0);
        if (!result.acceptedIdentity || expiry <= epochOffsetMs + saved / ticksPerMs)
            throw cRuntimeError("Duplicate or stale bundle queue entry %zu", i);
        auto& record = records.emplace(*result.acceptedIdentity, ForwardingRecord{decoded.primary.destination, SimTime::fromRaw(admission)}).first->second;
        record.originatedHere = true;
        staged.setConstraint(*result.acceptedIdentity, BundleStore::Constraint::FORWARD_PENDING, true);
    }
    if (input.peek() != std::char_traits<char>::eof() || input.bad())
        throw cRuntimeError("Invalid bundle queue trailer");
    store = std::move(staged);
    forwardingRecords = std::move(records);
    accepted += count;
    peakStoredBytes = store->getByteCount();
}

void BundleProtocolAgent::clearVolatileState()
{
    purgeExpired(getCurrentDtnTime(), false);
    if (!storeRestarts && *par("exportQueueFile").stringValue())
        exportQueue(par("exportQueueFile").stringValue());
    // Keep absolute deadlines, admission times and forwarding history together.
    // The local service registrations and expiry event are always volatile.
    if (persistentStore)
        storeOffline = true;
    else {
        stoppedDiscards += store->getRecordCount();
        store->clear();
        for (auto& [eid, service] : services)
            service.pending.clear();
        forwardingRecords.clear();
        reassemblies.clear();
        hopLimitReportSubjects.clear();
        reassemblyBytes = 0;
        reassemblyReportSubjects = 0;
    }
    for (auto& service : services)
        service.second.active = false;
    cancelEvent(expiryTimer);
    notifyForwardingChange();
}

void BundleProtocolAgent::notifyForwardingChange()
{
    if (udpCla)
        udpCla->forwardingRecordsChanged();
}

void BundleProtocolAgent::announceDispatchPending(const BundleIdentity& identity)
{
    DispatchPendingEvent event(identity);
    emit(registerSignal("bundleDispatchPending"), &event);
}

void BundleProtocolAgent::startStoredDispatch(const BundleIdentity& identity)
{
    store->setConstraint(identity, BundleStore::Constraint::DISPATCH_PENDING, true);
    if (reception && reception->matches(identity))
        reception->identity.reset();
    else
        announceDispatchPending(identity);
}

const std::map<BundleIdentity, BundleProtocolAgent::ForwardingRecord>& BundleProtocolAgent::getForwardingRecords()
{
    Enter_Method_Silent();
    if (storeOffline) {
        static const std::map<BundleIdentity, ForwardingRecord> empty;
        return empty;
    }
    if (isUp()) {
        purgeExpired(getCurrentDtnTime());
        scheduleExpiry();
    }
    return forwardingRecords;
}

std::optional<simtime_t> BundleProtocolAgent::getForwardingExpiry(const BundleIdentity& identity) const
{
    Enter_Method_Silent();
    if (!store || storeOffline)
        return std::nullopt;
    const auto entry = store->entries.find(identity);
    if (entry == store->entries.end() || !entry->second.wire)
        return std::nullopt;
    return BundleContactRouting::deadline(entry->second.expiryMs, epochOffsetMs, ticksPerMs);
}

bool BundleProtocolAgent::deletesOnRoutingFailure(BundleStatusReason reason) const
{
    return (reason == BundleStatusReason::NO_KNOWN_ROUTE && deleteOnNoKnownRoute) ||
           (reason == BundleStatusReason::NO_TIMELY_CONTACT && deleteOnNoTimelyContact);
}

void BundleProtocolAgent::deleteRoutingFailure(const BundleIdentity& identity, BundleStatusReason reason)
{
    Enter_Method_Silent();
    const auto record = forwardingRecords.find(identity);
    if (!deletesOnRoutingFailure(reason) || record == forwardingRecords.end() || !record->second.routingDeletionExpiry)
        throw cRuntimeError("Invalid terminal bundle routing disposition");
    const auto nowMs = getCurrentDtnTime();
    const auto wire = store->release(identity, nowMs, BundleStore::ReleaseDisposition::ROUTING_DELETED);
    if (!wire)
        throw cRuntimeError("A terminal bundle is missing from the store");
    forwardingRecords.erase(record);
    ++(reason == BundleStatusReason::NO_KNOWN_ROUTE ? deletedNoKnownRoute : deletedNoTimelyContact);
    if (enableDeletionReports) {
        const auto subject = BundleEncoding::decode(*wire, nowMs);
        ASSERT(subject.status == BundleDecodeStatus::ACCEPTED && !subject.primary.administrative);
        if (subject.primary.requestDeletionReport)
            generateStatusReport(subject.primary, BundleStatusAssertion::DELETION, nowMs, std::nullopt, reason);
    }
    scheduleExpiry();
}

Ptr<const BytesChunk> BundleProtocolAgent::prepareForwardingData(const BundleIdentity& identity) const
{
    Enter_Method_Silent();
    if (storeOffline)
        return nullptr;
    const auto wire = store->findWire(identity);
    if (!wire)
        throw cRuntimeError("A forwarding bundle is missing from the store");
    if (security) {
        const auto protectedWire = BundleEncoding::protect(*wire, getCurrentDtnTime(), *security);
        return protectedWire ? makeShared<BytesChunk>(*protectedWire) : nullptr;
    }
    const auto& record = forwardingRecords.at(identity);
    if (!record.ageBlock && !record.hopCountBlock && !record.previousNodeRewrite)
        return makeShared<BytesChunk>(*wire);
    const auto admittedAt = epochOffsetMs + record.admissionTime.raw() / ticksPerMs;
    const auto updated = BundleEncoding::advanceForwardingExtensions(
        *wire, record.ageBlock, getCurrentDtnTime() - admittedAt, record.hopCountBlock, record.previousNodeRewrite);
    return updated ? makeShared<BytesChunk>(*updated) : nullptr;
}

void BundleProtocolAgent::markUdpAttempt(const BundleIdentity& identity, const std::string& firstRelay,
                                         const std::vector<std::string>& onwardContacts)
{
    Enter_Method_Silent();
    auto& record = forwardingRecords.at(identity);
    if (record.udpAttempted) {
        // A second submission consumes the only fallback, even if it is lost.
        record.firstRelay.clear();
        record.onwardContacts.clear();
    }
    else if (record.originatedHere && !onwardContacts.empty()) {
        record.firstRelay = firstRelay;
        record.onwardContacts = onwardContacts;
    }
    record.udpAttempted = true;
}

size_t BundleProtocolAgent::countUdpAttemptedRecords() const
{
    Enter_Method_Silent();
    // At finish, count retained markers even offline. getForwardingRecords() can hide or expire them.
    return std::count_if(forwardingRecords.begin(), forwardingRecords.end(), [](const auto& entry) {
        return entry.second.udpAttempted;
    });
}

void BundleProtocolAgent::recordUdpDisposition(const BundleIdentity& identity, bool submitted)
{
    Enter_Method_Silent();
    if (submitted) {
        forwardingRecords.at(identity).cancelingProducerGate.reset();
        ++udpSubmitted;
    }
    else
        ++udpRefused;
}

void BundleProtocolAgent::recordLtpSubmission(const BundleIdentity& identity)
{
    Enter_Method_Silent();
    forwardingRecords.at(identity).cancelingProducerGate.reset();
    ltpSubmitted = true;
}

void BundleProtocolAgent::sendResult(const BundleRequest& request, BundleRequestOutcome outcome, const BundleIdentity *identity)
{
    auto result = new BundleRequestResult("bundle request result");
    result->setRequestId(request.getRequestId());
    result->setOutcome(outcome);
    if (identity) {
        result->setSource(identity->source.c_str());
        result->setCreationMs(identity->creationMs);
        result->setSequence(identity->sequence);
    }
    else
        ++refused;
    send(result, "producerOut", request.getArrivalGate()->getIndex());
}

void BundleProtocolAgent::handleCancellation(const BundleCancellation& request, std::optional<uint64_t> nowMs)
{
    const int index = request.getArrivalGate()->getIndex();
    const BundleIdentity identity{request.getSource(), request.getCreationMs(), request.getSequence()};
    const auto record = forwardingRecords.find(identity);
    const bool cancel = nowMs && producerIds.at(index) == request.getProducerId() &&
        record != forwardingRecords.end() && record->second.cancelingProducerGate == index;
    constexpr auto reason = BundleStatusReason::TRANSMISSION_CANCELED;
    if (cancel) {
        // RFC 9171 §§5.12 and 5.10. Only uncommitted outbound whole bundles
        // have a producer gate. Their sole remaining hold is Forward pending.
        store->setConstraint(identity, BundleStore::Constraint::FORWARD_PENDING, false);
        const auto wire = store->release(identity, *nowMs);
        if (!wire)
            throw cRuntimeError("Cannot discard a canceled originating bundle");
        forwardingRecords.erase(record);
        ++canceledTransmissions;
        if (enableDeletionReports) {
            const auto subject = BundleEncoding::decode(*wire, *nowMs);
            if (subject.primary.requestDeletionReport)
                generateStatusReport(subject.primary, BundleStatusAssertion::DELETION, *nowMs, std::nullopt, reason);
        }
    }
    auto result = new BundleCancellationResult("bundle cancellation result");
    result->setRequestId(request.getRequestId());
    result->setCanceled(cancel);
    result->setReasonCode(cancel ? static_cast<uint8_t>(reason) : 0);
    send(result, "producerOut", index);
}

void BundleProtocolAgent::handleRequest(const BundleRequest& request, uint64_t nowMs)
{
    const auto index = request.getArrivalGate()->getIndex();
    if (producerIds.at(index) != request.getProducerId()) {
        sendResult(request, BUNDLE_INVALID);
        return;
    }
    const uint64_t creation = zeroCreationTime ? 0 : nowMs;
    const BundleOriginOptions options{request.getUseCrc16(), zeroCreationTime || request.getIncludeBundleAge(), request.getHopLimit()};
    if ((options.hopLimit != -1 && (options.hopLimit < 1 || options.hopLimit > 255)) ||
        (lastCreationMs == creation && lastSequence == std::numeric_limits<uint64_t>::max())) {
        sendResult(request, BUNDLE_INVALID);
        return;
    }
    if ((options.useCrc16 || options.includeAge || options.hopLimit != -1) &&
        (security || initialCredits || (udpCla && (udpCla->isBlindReplicationConfigured() || udpCla->isScheduledRoutingConfigured())) ||
         *par("exportQueueFile").stringValue() || (fragmentPayloadBytes && request.getAduArraySize() > fragmentPayloadBytes))) {
        sendResult(request, BUNDLE_UNSUPPORTED);
        return;
    }
    const uint64_t sequence = lastCreationMs == creation ? lastSequence + 1 : 0;
    const auto destination = BundleEncoding::normalizeEndpoint(request.getDestination(), false);
    if (!destination || isUnknownLocalService(*destination)) {
        sendResult(request, BUNDLE_INVALID);
        return;
    }
    BundlePrimaryBlock primary{*destination, sourceEid, creation, sequence, request.getLifetimeMs()};
    primary.requestDeliveryReport = request.getRequestDeliveryReport() || retireDeliveredBundles;
    primary.requestReceptionReport = request.getRequestReceptionReport();
    primary.requestForwardingReport = request.getRequestForwardingReport();
    primary.requestDeletionReport = request.getRequestDeletionReport();
    if (security && (!BundleEncoding::isSameNode(primary.destination, security->getPeerNode()) ||
        primary.requestsStatusReport() || request.getReportStatusTime())) {
        sendResult(request, BUNDLE_UNSUPPORTED);
        return;
    }
    if (primary.requestsStatusReport()) {
        if ((primary.requestDeliveryReport && !enableDeliveryReports) ||
            (primary.requestReceptionReport && !enableReceptionReports) ||
            (primary.requestForwardingReport && !enableForwardingReports) ||
            (primary.requestDeletionReport && !enableDeletionReports)) {
            sendResult(request, BUNDLE_UNSUPPORTED);
            return;
        }
        primary.reportTo = sourceEid;
        primary.reportStatusTime = request.getReportStatusTime();
    }
    else if (request.getReportStatusTime()) {
        sendResult(request, BUNDLE_INVALID);
        return;
    }
    if (primary.lifetimeMs >= UINT64_MAX - nowMs ||
        !isRepresentableExpiry(nowMs + primary.lifetimeMs + 1)) {
        sendResult(request, BUNDLE_INVALID);
        return;
    }
    const size_t length = request.getAduArraySize();
    if (fragmentPayloadBytes && length > fragmentPayloadBytes && !services.count(primary.destination)) {
        if (primary.requestDeliveryReport)
            sendResult(request, BUNDLE_UNSUPPORTED);
        else
            originateFragments(request, primary, nowMs);
        return;
    }
    size_t wireBytes;
    try {
        wireBytes = BundleEncoding::getEncodedSize(primary, length, std::nullopt, options);
    }
    catch (const std::length_error&) {
        sendResult(request, BUNDLE_UNSUPPORTED);
        return;
    }
    if (!store->hasCapacity(wireBytes)) {
        sendResult(request, BUNDLE_FULL);
        return;
    }
    std::vector<uint8_t> adu(length);
    for (size_t i = 0; i < length; ++i)
        adu[i] = request.getAdu(i);
    auto wire = BundleEncoding::encode(primary, adu, std::nullopt, options);
    const auto decoded = BundleEncoding::decode(wire, nowMs);
    const auto result = maxDataBundleResidenceMs ?
        admitWithResidenceLimit(std::move(wire), decoded, nowMs) :
        store->admitDecoded(std::move(wire), decoded, nowMs, std::nullopt);
    if (!result.acceptedIdentity) {
        sendResult(request, result.outcome == BundleStore::Admission::FULL ? BUNDLE_FULL : BUNDLE_INVALID);
        return;
    }
    lastCreationMs = creation;
    lastSequence = sequence;
    startStoredDispatch(*result.acceptedIdentity);
    sendResult(request, BUNDLE_ACCEPTED, &*result.acceptedIdentity);
    const auto creditExpiry = initialCredits ?
        SimTime::fromRaw((primary.creationMs + primary.lifetimeMs + 1 - epochOffsetMs) * ticksPerMs) : SIMTIME_ZERO;
    handleAccepted(*result.acceptedIdentity, primary.destination, nowMs, decoded.ageBlock, initialCredits, creditExpiry, decoded.hopCountBlock);
    if (auto record = forwardingRecords.find(*result.acceptedIdentity); record != forwardingRecords.end()) {
        record->second.originatedHere = true;
        // Queue export preserves unsent records only. A successful cancellation
        // would leave duplicate history that this file format cannot transfer.
        if (!*par("exportQueueFile").stringValue())
            record->second.cancelingProducerGate = index;
    }
}

void BundleProtocolAgent::originateFragments(const BundleRequest& request, const BundlePrimaryBlock& primary, uint64_t nowMs)
{
    const size_t total = request.getAduArraySize();
    const size_t count = (total - 1) / fragmentPayloadBytes + 1;
    if (!store->hasCapacity(total, count)) {
        sendResult(request, BUNDLE_FULL);
        return;
    }
    size_t wireBytes = 0;
    try {
        for (size_t offset = 0; offset < total;) {
            const auto length = std::min(fragmentPayloadBytes, total - offset);
            const auto size = BundleEncoding::getEncodedSize(primary, length, BundleDecodeResult::Fragment{offset, total});
            if (size > SIZE_MAX - wireBytes || !store->hasCapacity(wireBytes + size, count)) {
                sendResult(request, BUNDLE_FULL);
                return;
            }
            wireBytes += size;
            offset += length;
        }
    }
    catch (const std::length_error&) {
        sendResult(request, BUNDLE_UNSUPPORTED);
        return;
    }
    std::vector<std::vector<uint8_t>> wires;
    wires.reserve(count);
    for (size_t offset = 0; offset < total;) {
        std::vector<uint8_t> payload(std::min(fragmentPayloadBytes, total - offset));
        for (size_t i = 0; i < payload.size(); ++i)
            payload[i] = request.getAdu(offset + i);
        wires.push_back(BundleEncoding::encode(primary, payload, BundleDecodeResult::Fragment{offset, total}));
        offset += payload.size();
    }
    std::vector<BundleIdentity> identities;
    const auto admission = store->admitFragmentSet(std::move(wires), nowMs, identities);
    if (admission != BundleStore::Admission::ACCEPTED) {
        sendResult(request, admission == BundleStore::Admission::FULL ? BUNDLE_FULL : BUNDLE_INVALID);
        return;
    }
    lastCreationMs = primary.creationMs;
    lastSequence = primary.sequence;
    for (const auto& fragment : identities)
        startStoredDispatch(fragment);
    const BundleIdentity identity{primary.source, primary.creationMs, primary.sequence};
    sendResult(request, BUNDLE_ACCEPTED, &identity);
    for (const auto& fragment : identities)
        handleAccepted(fragment, primary.destination, nowMs);
}

void BundleProtocolAgent::handleRegistration(const BundleRegistration& registration, uint64_t nowMs)
{
    const auto index = registration.getArrivalGate()->getIndex();
    const auto endpoint = BundleEncoding::normalizeEndpoint(registration.getEndpoint(), false);
    auto service = endpoint ? services.find(*endpoint) : services.end();
    const bool ok = service != services.end() && service->second.gateIndex == index &&
                    service->second.active != registration.getActive();
    auto result = new BundleRegistrationResult("bundle registration result");
    result->setEndpoint(registration.getEndpoint());
    result->setAccepted(ok);
    send(result, "consumerOut", index);
    if (!ok)
        return;
    service->second.active = registration.getActive();
    if (service->second.active)
        dispatchLocal(service->second, nowMs);
}

void BundleProtocolAgent::handleIncoming(Packet& packet, uint64_t nowMs)
{
    if (initialCredits || packet.hasBitError() || packet.getDataLength().get<b>() % 8 != 0 ||
        packet.getByteLength() > BundleEncoding::MAX_BUNDLE_BYTES) {
        ++refused;
        return;
    }
    Ptr<const BytesChunk> bytes;
    try {
        bytes = packet.peekDataAsBytes();
    }
    catch (const cRuntimeError&) {
        ++refused;
        return;
    }
    auto wire = std::vector<uint8_t>(bytes->getBytes());
    if (bpsecWaypoint)
        admitWaypointBundle(std::move(wire), nowMs);
    else
        admitIncomingWire(std::move(wire), nowMs, true);
}

void BundleProtocolAgent::admitWaypointBundle(std::vector<uint8_t>&& wire, uint64_t nowMs)
{
    Reception pending(*this);
    emit(receptionStartedSignal, intval_t(wire.size()));
    const auto decoded = BundleEncoding::decodeProtectedWaypoint(wire, nowMs);
    pending.identify(decoded);
    if (decoded.status != BundleDecodeStatus::ACCEPTED || !decoded.hopCountBlock ||
        decoded.hopCountBlock->count >= decoded.hopCountBlock->limit ||
        decoded.primary.source != bpsecWaypointSource || decoded.primary.destination != bpsecWaypointDestination) {
        ++refused;
        return;
    }
    const auto expiry = nowMs + std::min(bpsecWaypointMaxResidence, decoded.expiryMs - nowMs);
    if (!isRepresentableExpiry(expiry)) {
        ++refused;
        return;
    }
    const auto result = store->admitDecoded(std::move(wire), decoded, nowMs, expiry);
    if (result.outcome == BundleStore::Admission::DUPLICATE)
        ++duplicates;
    else if (result.outcome == BundleStore::Admission::CONFLICT)
        ++conflicts;
    else if (result.acceptedIdentity)
        handleAccepted(*result.acceptedIdentity, decoded.primary.destination, nowMs, std::nullopt, 0,
                       SIMTIME_ZERO, decoded.hopCountBlock);
    else
        ++refused;
}

BundleStore::Admission BundleProtocolAgent::admitIncomingWire(std::vector<uint8_t>&& wire, uint64_t nowMs, bool allowFragments)
{
    Reception pending(*this);
    emit(receptionStartedSignal, intval_t(wire.size()));
    auto incoming = security ? BundleEncoding::openProtected(wire, nowMs, *security, acceptBpsecWaypointHopCount)
                             : std::optional(std::move(wire));
    if (!incoming) {
        ++refused;
        return BundleStore::Admission::INVALID;
    }
    const bool supportFragments = allowFragments && (maxReassemblyBytes || forwardFragments);
    const auto decoded = BundleEncoding::decodeReceived(*incoming, nowMs, supportFragments, localClock);
    pending.identify(decoded);
    const auto extent = decoded.fragment ?
        std::optional(BundleFragmentExtent{decoded.fragment->offset, decoded.payloadLength}) : std::nullopt;
    if ((decoded.status == BundleDecodeStatus::BAD_CRC || decoded.status == BundleDecodeStatus::MALFORMED) &&
        decoded.primaryEnd && enableDeletionReports &&
        decoded.primary.requestDeletionReport)
        generateStatusReport(decoded.primary, BundleStatusAssertion::DELETION, nowMs, std::nullopt,
                             BundleStatusReason::BLOCK_UNINTELLIGIBLE);
    if (enableReceptionReports && decoded.primary.reportTo != "dtn:none" &&
        (decoded.status == BundleDecodeStatus::ACCEPTED || decoded.status == BundleDecodeStatus::DELETE_UNSUPPORTED_BLOCK)) {
        for (size_t i = 0; i < decoded.unsupportedBlockReportRequests; ++i)
            generateStatusReport(decoded.primary, BundleStatusAssertion::RECEPTION, nowMs, extent, BundleStatusReason::BLOCK_UNSUPPORTED);
    }
    if (decoded.status == BundleDecodeStatus::DELETE_UNSUPPORTED_BLOCK) {
        ++refused;
        ++deletedUnsupportedBlock;
        if (enableDeletionReports && decoded.primary.requestDeletionReport)
            generateStatusReport(decoded.primary, BundleStatusAssertion::DELETION, nowMs, extent,
                                 BundleStatusReason::BLOCK_UNSUPPORTED);
        return BundleStore::Admission::INVALID;
    }
    if (decoded.status != BundleDecodeStatus::ACCEPTED || !isRepresentableExpiry(decoded.expiryMs) ||
        !acceptsDestination(decoded) ||
        (decoded.previousNodeBlock && !services.count(decoded.primary.destination) &&
         udpCla && udpCla->isBlindReplicationConfigured())) {
        ++refused;
        return BundleStore::Admission::INVALID;
    }
    if (!supportsHopCount(decoded)) {
        ++refused;
        const auto& hop = *decoded.hopCountBlock;
        if (hop.count > hop.limit && !decoded.primary.administrative &&
            (forwardHopCount || services.count(decoded.primary.destination)))
            reportHopLimitExceeded(decoded, nowMs);
        return BundleStore::Admission::INVALID;
    }
    const bool local = services.count(decoded.primary.destination);
    const bool splitForForwarding = !local && supportFragments && forwardFragments && refragmentPayloadBytes &&
        decoded.payloadLength > refragmentPayloadBytes;
    if (!decoded.fragment) {
        if (!splitForForwarding || security || attachPreviousNode || !BundleEncoding::canFragment(decoded))
            return storeIncomingBundle(std::move(*incoming), decoded, nowMs);
        // Resolve an already retained identity before replacing the whole bundle.
        const auto identity = BundleIdentity::fromDecoded(decoded);
        if (reassemblies.count(identity) || store->containsIdentity(identity))
            return storeIncomingBundle(std::move(*incoming), decoded, nowMs);
    }

    BundleStore::Admission admission;
    if (local)
        admission = acceptFragment(*incoming, decoded);
    else if (!forwardFragments) {
        ++refused;
        return BundleStore::Admission::INVALID;
    }
    else if (splitForForwarding)
        admission = acceptSplitBundle(*incoming, decoded, nowMs);
    else
        admission = storeIncomingBundle(std::move(*incoming), decoded, nowMs);
    if (admission == BundleStore::Admission::ACCEPTED && enableReceptionReports && decoded.primary.requestReceptionReport)
        generateStatusReport(decoded.primary, BundleStatusAssertion::RECEPTION, nowMs, extent);
    return admission;
}

BundleStore::Admission BundleProtocolAgent::storeIncomingBundle(std::vector<uint8_t>&& wire, const BundleDecodeResult& decoded,
                                                               uint64_t nowMs)
{
    const BundleIdentity identity{decoded.primary.source, decoded.primary.creationMs, decoded.primary.sequence};
    const auto assembly = reassemblies.find(identity);
    if (assembly != reassemblies.end()) {
        if (assembly->second.destination == decoded.primary.destination && assembly->second.totalLength == decoded.payloadLength &&
            assembly->second.expiry == decoded.expiryMs) {
            return mergeMaterial(identity, assembly->second, wire, decoded);
        }
        ++conflicts;
        return BundleStore::Admission::CONFLICT;
    }
    const auto result = maxDataBundleResidenceMs && !decoded.primary.administrative ?
        admitWithResidenceLimit(std::move(wire), decoded, nowMs) :
        store->admitDecoded(std::move(wire), decoded, nowMs, std::nullopt);
    if (result.outcome == BundleStore::Admission::DUPLICATE)
        ++duplicates;
    else if (result.outcome == BundleStore::Admission::ROUTING_DELETED)
        ++routingDeletionReplays;
    else if (result.outcome == BundleStore::Admission::TRAFFIC_PARED)
        ++trafficParedReplays;
    else if (result.outcome == BundleStore::Admission::CONFLICT)
        ++conflicts;
    else if (result.acceptedIdentity) {
        startStoredDispatch(*result.acceptedIdentity);
        if (decoded.primary.administrative && decoded.primary.destination == sourceEid) {
            ++accepted;
            receiveAdministrativeRecord(*result.acceptedIdentity, nowMs);
        }
        else {
            if (!decoded.fragment && enableReceptionReports && decoded.primary.requestReceptionReport)
                generateStatusReport(decoded.primary, BundleStatusAssertion::RECEPTION, nowMs);
            auto previousNodeRewrite = decoded.previousNodeBlock;
            const bool attach = attachPreviousNode && !decoded.primary.administrative && !decoded.fragment &&
                !BundleEncoding::isSameNode(decoded.primary.source, sourceEid) && !services.count(decoded.primary.destination);
            if (previousNodeRewrite)
                previousNodeRewrite->nodeEid = attach ? sourceEid : std::string{};
            else if (attach)
                previousNodeRewrite = BundleDecodeResult::PreviousNodeBlock{
                    sourceEid, decoded.firstUnusedBlockNumber, decoded.primaryEnd, decoded.primaryEnd};
            handleAccepted(*result.acceptedIdentity, decoded.primary.destination, nowMs, decoded.ageBlock,
                           0, SIMTIME_ZERO, decoded.hopCountBlock, std::move(previousNodeRewrite), decoded.primary.administrative);
        }
    }
    else
        ++refused;
    return result.outcome;
}

BundleStore::AdmissionResult BundleProtocolAgent::admitWithResidenceLimit(std::vector<uint8_t>&& wire,
                                                                        const BundleDecodeResult& decoded, uint64_t nowMs)
{
    ASSERT(decoded.status == BundleDecodeStatus::ACCEPTED && decoded.expiryMs > nowMs);
    const auto expiry = nowMs + std::min(maxDataBundleResidenceMs, decoded.expiryMs - nowMs);
    return store->admitDecoded(std::move(wire), decoded, nowMs, expiry, true);
}

BundleStore::Admission BundleProtocolAgent::admitTcpBundle(std::vector<uint8_t>&& wire, bool allowFragments)
{
    Enter_Method_Silent();
    if (!isUp() || initialCredits || bpsecWaypoint || acceptBpsecWaypointHopCount)
        return BundleStore::Admission::INVALID;
    const auto nowMs = getCurrentDtnTime();
    purgeExpired(nowMs);
    const auto admission = admitIncomingWire(std::move(wire), nowMs, allowFragments);
    scheduleExpiry();
    notifyForwardingChange();
    return admission;
}

bool BundleProtocolAgent::hasRetentionConstraint(const BundleIdentity& identity, BundleStore::Constraint constraint) const
{
    Enter_Method_Silent();
    if (constraint == BundleStore::Constraint::DISPATCH_PENDING)
        for (auto pending = reception; pending; pending = pending->previous)
            if (pending->matches(identity))
                return true;
    if (constraint == BundleStore::Constraint::REASSEMBLY_PENDING && identity.fragmentExtent) {
        auto key = identity;
        key.fragmentExtent.reset();
        const auto assembly = reassemblies.find(key);
        if (assembly != reassemblies.end()) {
            const auto& pending = assembly->second.pendingFragments;
            if (std::find(pending.begin(), pending.end(), *identity.fragmentExtent) != pending.end())
                return true;
        }
    }
    return store && store->hasConstraint(identity, constraint);
}

std::optional<std::vector<uint8_t>> BundleProtocolAgent::getReassembledPayload(BundleIdentity carrier) const
{
    Enter_Method_Silent();
    const auto extent = carrier.fragmentExtent;
    if (!extent)
        return std::nullopt;
    carrier.fragmentExtent.reset();
    const auto it = reassemblies.find(carrier);
    if (it == reassemblies.end())
        return std::nullopt;
    const auto& assembly = it->second;
    if (assembly.retired || assembly.filled != assembly.totalLength || assembly.zeroFragment != extent)
        return std::nullopt;
    return assembly.adu;
}

void BundleProtocolAgent::recordTcpProgress(const BundleIdentity& identity, TcpProgress progress)
{
    Enter_Method_Silent();
    auto it = forwardingRecords.find(identity);
    // Expiry takes precedence even when the CLA timer runs before the BPA timer.
    // A persistent store may already be offline when the CLA stops.
    if (it == forwardingRecords.end() || store->entries.at(identity).expiryMs <= getCurrentDtnTime())
        return;
    auto& record = it->second;
    if (progress == TcpProgress::STARTED) {
        record.cancelingProducerGate.reset();
        ++record.activeTcpTransfers;
        ++record.tcpTransfersWithUnsentData;
    }
    else {
        if (!record.activeTcpTransfers || (progress != TcpProgress::COMPLETED && !record.tcpTransfersWithUnsentData))
            throw cRuntimeError("TCPCL progress without a matching transfer");
        if (progress != TcpProgress::END_SENT)
            --record.activeTcpTransfers;
        if (progress != TcpProgress::COMPLETED)
            --record.tcpTransfersWithUnsentData;
    }
    // The queued hold predates START. Once TCP takes the bundle, the last
    // attempt releases it on success or terminal failure (RFC 9171 §5.4).
    store->setConstraint(identity, BundleStore::Constraint::FORWARD_PENDING, record.activeTcpTransfers != 0);
    store->setConstraint(identity, BundleStore::Constraint::TCP_SEGMENTS_PENDING, record.tcpTransfersWithUnsentData != 0);
}

void BundleProtocolAgent::recordTcpFailure(TcpDirection direction, uint64_t transferId, cModule *adapter)
{
    Enter_Method_Silent();
    // TCPCL transfer IDs are local to a direction and session. A partial
    // reception may not contain enough of the primary block to name a bundle.
    const auto signal = direction == TcpDirection::TRANSMIT ? "tcpTransmissionFailed" : "tcpReceptionFailed";
    emit(registerSignal(signal), static_cast<uintval_t>(transferId), adapter);
}

void BundleProtocolAgent::recordTcpForwarding(const BundleIdentity& identity, TcpOutcome outcome)
{
    Enter_Method_Silent();
    const bool retire = outcome == TcpOutcome::NOT_ACCEPTABLE;
    if (!isUp() || !(retire ? retireOnTcpNotAcceptable : enableForwardingReports))
        return;
    const auto nowMs = getCurrentDtnTime();
    purgeExpired(nowMs);
    const auto record = forwardingRecords.find(identity);
    if (record != forwardingRecords.end() && (!retire || !record->second.activeTcpTransfers)) {
        const bool report = enableForwardingReports && !record->second.forwardingReported;
        std::optional<std::vector<uint8_t>> retiredWire;
        if (retire) {
            // RFC 9171 §5.4 step 5. The selected path is finished. Ordinary
            // discard frees space for the report and keeps duplicate history.
            retiredWire = store->release(identity, nowMs);
            if (!retiredWire)
                throw cRuntimeError("Terminal TCPCL refusal with outstanding retention constraints");
            forwardingRecords.erase(record);
            ++retiredNotAcceptable;
        }
        if (report) {
            const auto wire = retire ? &*retiredWire : store->findWire(identity);
            ASSERT(wire != nullptr);
            const auto decoded = BundleEncoding::decode(*wire, nowMs, BundleEncoding::MAX_BUNDLE_BYTES, identity.fragmentExtent.has_value());
            if (decoded.status == BundleDecodeStatus::ACCEPTED && decoded.primary.requestForwardingReport) {
                if (!retire)
                    record->second.forwardingReported = true;
                generateStatusReport(decoded.primary, BundleStatusAssertion::FORWARDING, nowMs, identity.fragmentExtent);
            }
        }
    }
    scheduleExpiry();
    notifyForwardingChange();
}

void BundleProtocolAgent::recordTcpInterrupted(const BundleIdentity&)
{
    Enter_Method_Silent();
    if (!isUp())
        return;
    ++tcpInterrupted;
    purgeExpired(getCurrentDtnTime());
    scheduleExpiry();
    notifyForwardingChange();
}

BundleStore::Admission BundleProtocolAgent::acceptFragment(const std::vector<uint8_t>& wire, const BundleDecodeResult& decoded)
{
    const auto& primary = decoded.primary;
    const auto total = decoded.fragment->totalAduLength;
    if (!maxReassemblyBytes) {
        ++refused;
        return BundleStore::Admission::INVALID;
    }
    if (total > maxReassemblyBytes) {
        ++refused;
        return BundleStore::Admission::FULL;
    }
    const BundleIdentity identity{primary.source, primary.creationMs, primary.sequence};
    if (store->containsIdentity(identity)) {
        ++duplicates;
        return BundleStore::Admission::DUPLICATE;
    }
    auto it = reassemblies.find(identity);
    if (it == reassemblies.end()) {
        const auto available = maxReassemblyBytes - reassemblyBytes;
        if (reassemblies.size() >= maxReassemblies || total > available || decoded.opaqueBlockBytes() > available - total) {
            ++refused;
            return BundleStore::Admission::FULL;
        }
        const auto length = static_cast<size_t>(total);
        it = reassemblies.emplace(identity, Reassembly{primary.destination, decoded.expiryMs, length, 0, false,
                                                      std::vector<uint8_t>(length), std::vector<bool>(length), {}}).first;
        reassemblyBytes += length;
    }
    auto& assembly = it->second;
    if (assembly.destination != primary.destination || assembly.expiry != decoded.expiryMs || assembly.totalLength != total) {
        ++conflicts;
        return BundleStore::Admission::CONFLICT;
    }
    const auto reportSubject = enableDeletionReports && primary.requestDeletionReport ? &primary : nullptr;
    return mergeMaterial(identity, assembly, wire, decoded, reportSubject);
}

BundleStore::Admission BundleProtocolAgent::acceptSplitBundle(const std::vector<uint8_t>& wire, const BundleDecodeResult& parent, uint64_t nowMs)
{
    const auto identity = BundleIdentity::fromDecoded(parent);
    if (store->containsIdentity(identity)) {
        ++duplicates;
        return BundleStore::Admission::DUPLICATE;
    }
    if (!BundleEncoding::canFragment(parent)) {
        ++refused;
        return BundleStore::Admission::INVALID;
    }
    std::vector<std::vector<uint8_t>> children;
    size_t wireBytes = 0;
    for (size_t position = 0; position < parent.payloadLength;) {
        const auto size = std::min(refragmentPayloadBytes, parent.payloadLength - position);
        auto child = BundleEncoding::encodeFragment(wire, parent, position, size);
        // Replication can make the aggregate much larger than the parent.
        // Bound the staging buffer even before accounting for other records.
        if (!child || child->size() > store->getMaxBytes() - wireBytes) {
            ++refused;
            return BundleStore::Admission::FULL;
        }
        wireBytes += child->size();
        children.push_back(std::move(*child));
        position += size;
    }
    std::vector<BundleIdentity> identities;
    const auto result = store->admitFragmentSet(std::move(children), nowMs, identities, &wire);
    if (result == BundleStore::Admission::CONFLICT)
        ++conflicts;
    else if (result == BundleStore::Admission::DUPLICATE)
        ++duplicates;
    else if (result != BundleStore::Admission::ACCEPTED)
        ++refused;
    else
        for (const auto& child : identities)
            handleAccepted(child, parent.primary.destination, nowMs);
    return result;
}

BundleStore::Admission BundleProtocolAgent::mergeMaterial(const BundleIdentity& identity, Reassembly& assembly,
                                                          const std::vector<uint8_t>& wire, const BundleDecodeResult& decoded,
                                                          const BundlePrimaryBlock *reportSubject)
{
    if (assembly.retired) {
        ++duplicates;
        return BundleStore::Admission::DUPLICATE;
    }
    const auto offset = decoded.fragment ? decoded.fragment->offset : 0;
    const bool firstExtent = assembly.filled == 0;
    const bool replicatedOnly = offset != 0 || !assembly.haveOffsetZero;
    if (!firstExtent && !BundleEncoding::sameOpaqueBlocks(assembly.opaqueBytes, assembly.opaqueBlocks, wire,
                                                         decoded.opaqueBlocks, replicatedOnly)) {
        ++conflicts;
        return BundleStore::Admission::CONFLICT;
    }
    if (firstExtent || (offset == 0 && !assembly.haveOffsetZero)) {
        // A suffix can establish the replicated projection first. Offset zero
        // supplies the full ordered list, with one stored copy of each block.
        const auto size = decoded.opaqueBlockBytes();
        const auto additional = size - assembly.opaqueBytes.size();
        if (additional > maxReassemblyBytes - reassemblyBytes) {
            ++refused;
            return BundleStore::Admission::FULL;
        }
        std::vector<uint8_t> bytes;
        bytes.reserve(size);
        auto blocks = decoded.opaqueBlocks;
        for (auto& block : blocks) {
            const auto start = bytes.size();
            bytes.insert(bytes.end(), wire.begin() + block.start, wire.begin() + block.end);
            block.start = start;
            block.end = bytes.size();
        }
        assembly.opaqueBytes = std::move(bytes);
        assembly.opaqueBlocks = std::move(blocks);
        assembly.haveOffsetZero = offset == 0;
        reassemblyBytes += additional;
        peakReassemblyBytes = std::max(peakReassemblyBytes, reassemblyBytes);
    }
    const auto payload = wire.data() + decoded.payloadOffset;
    const auto length = decoded.payloadLength;
    const auto filledBefore = assembly.filled;
    const bool ownsZero = offset == 0 && !assembly.present[0];
    for (size_t i = 0; i < length; ++i) {
        const size_t index = offset + i;
        // RFC 9171 material extents retain the first bytes received for each range.
        if (!assembly.present[index]) {
            assembly.adu[index] = payload[i];
            assembly.present[index] = true;
            ++assembly.filled;
        }
    }
    if (filledBefore == assembly.filled) {
        ++duplicates;
        return BundleStore::Admission::DUPLICATE;
    }
    if (ownsZero) {
        // Section 5.9 retains the byte-zero carrier. Reserve its receipt
        // order now, even when a later fragment will complete the ADU.
        services.at(assembly.destination).pending.push_back({identity, true});
        if (decoded.fragment)
            assembly.zeroFragment = BundleFragmentExtent{offset, length};
    }
    if (assembly.filled == assembly.totalLength) {
        // Section 5.9 releases every other fragment. The byte-zero carrier
        // remains held until delivery or abandonment.
        const auto carrier = assembly.zeroFragment;
        const bool carrierPending = carrier && std::find(assembly.pendingFragments.begin(),
            assembly.pendingFragments.end(), *carrier) != assembly.pendingFragments.end();
        std::vector<BundleFragmentExtent> pending;
        if (carrierPending)
            pending.push_back(*carrier);
        assembly.pendingFragments.swap(pending);
        reassemblyReportSubjects -= assembly.expiryReports.size();
        std::vector<BundleStore::ExpiredReportSubject>().swap(assembly.expiryReports);
        dispatchLocal(services.at(assembly.destination), getCurrentDtnTime());
    }
    else {
        if (decoded.fragment)
            assembly.pendingFragments.emplace_back(offset, length);
        if (reportSubject) {
            if (reassemblyReportSubjects == maxReassemblyReportSubjects)
                ++deletionReportsRefused;
            else {
                assembly.expiryReports.push_back({*reportSubject, BundleFragmentExtent{offset, length}});
                ++reassemblyReportSubjects;
            }
        }
    }
    return BundleStore::Admission::ACCEPTED;
}

void BundleProtocolAgent::retireReassembly(Reassembly& assembly)
{
    reassemblyBytes -= assembly.retainedBytes();
    assembly.retired = true;
    std::vector<BundleFragmentExtent>().swap(assembly.pendingFragments);
    assembly.zeroFragment.reset();
    std::vector<uint8_t>().swap(assembly.adu);
    std::vector<bool>().swap(assembly.present);
    std::vector<uint8_t>().swap(assembly.opaqueBytes);
    std::vector<BundleDecodeResult::OpaqueBlock>().swap(assembly.opaqueBlocks);
}

std::optional<simtime_t> BundleProtocolAgent::admitCreditOffer(const std::vector<uint8_t>& wire, uint16_t credits, simtime_t expires)
{
    Enter_Method_Silent();
    if (!isUp() || credits == 0 || credits > initialCredits || expires <= simTime() || expires.raw() % ticksPerMs != 0)
        return std::nullopt;
    const auto nowMs = getCurrentDtnTime();
    const auto decoded = BundleEncoding::decode(wire, nowMs);
    if (decoded.status != BundleDecodeStatus::ACCEPTED || decoded.ageBlock || decoded.hopCountBlock || decoded.previousNodeBlock ||
        decoded.primary.administrative || decoded.primary.requestsStatusReport() ||
        isUnknownLocalService(decoded.primary.destination) || (services.count(decoded.primary.destination) && credits != 1))
        return std::nullopt;
    const auto effectiveExpiry = std::min(decoded.expiryMs, epochOffsetMs + expires.raw() / ticksPerMs);
    purgeExpired(nowMs);
    const auto result = store->admitDecoded(std::vector<uint8_t>(wire), decoded, nowMs, effectiveExpiry);
    if (!result.acceptedIdentity) {
        scheduleExpiry();
        return std::nullopt;
    }
    const auto creditExpiry = SimTime::fromRaw((effectiveExpiry - epochOffsetMs) * ticksPerMs);
    handleAccepted(*result.acceptedIdentity, decoded.primary.destination, nowMs, std::nullopt, credits, creditExpiry);
    scheduleExpiry();
    notifyForwardingChange();
    return creditExpiry;
}

void BundleProtocolAgent::debitCredits(const BundleIdentity& identity, uint16_t credits)
{
    Enter_Method_Silent();
    auto& record = forwardingRecords.at(identity);
    if (credits == 0 || credits > record.credits)
        throw cRuntimeError("Invalid bundle credit debit");
    record.credits -= credits;
}

void BundleProtocolAgent::handleAccepted(const BundleIdentity& identity, const std::string& destination, uint64_t nowMs,
                                        std::optional<BundleDecodeResult::AgeBlock> age, uint16_t credits, simtime_t creditExpiry,
                                        std::optional<BundleDecodeResult::HopCountBlock> hopCount,
                                        std::optional<BundleDecodeResult::PreviousNodeBlock> previousNodeRewrite, bool administrative)
{
    ++accepted;
    peakStoredBytes = std::max(peakStoredBytes, store->getByteCount());
    if (!store->hasConstraint(identity, BundleStore::Constraint::DISPATCH_PENDING))
        startStoredDispatch(identity);
    const auto service = services.find(destination);
    if (service == services.end()) {
        store->setConstraint(identity, BundleStore::Constraint::FORWARD_PENDING, true);
        store->setConstraint(identity, BundleStore::Constraint::DISPATCH_PENDING, false);
        std::optional<simtime_t> routingDeletionExpiry;
        if ((deleteOnNoKnownRoute || deleteOnNoTimelyContact) && !administrative && !identity.fragmentExtent &&
            !BundleEncoding::isSameNode(destination, sourceEid))
            routingDeletionExpiry = SimTime::fromRaw((store->entries.at(identity).expiryMs - epochOffsetMs) * ticksPerMs);
        forwardingRecords.emplace(identity, ForwardingRecord{destination, simTime(), age, credits, creditExpiry, hopCount,
                                                              std::move(previousNodeRewrite), false, routingDeletionExpiry});
        return;
    }
    service->second.pending.push_back({identity, false});
    dispatchLocal(service->second, nowMs);
}

void BundleProtocolAgent::dispatchLocal(Service& service, uint64_t nowMs)
{
    const bool ready = service.active && gate("consumerOut", service.gateIndex)->isConnected();
    if (!ready && !service.abandonOnFailure)
        return;
    for (auto it = service.pending.begin(); it != service.pending.end();) {
        if (it->reassembled) {
            const auto& assembly = reassemblies.at(it->identity);
            if (assembly.filled != assembly.totalLength) {
                ++it;
                continue;
            }
        }
        finishLocalDelivery(*it, ready ? std::optional(service.gateIndex) : std::nullopt, nowMs);
        it = service.pending.erase(it);
    }
}

void BundleProtocolAgent::finishLocalDelivery(const PendingDelivery& delivery, std::optional<int> gateIndex, uint64_t nowMs)
{
    // Abandonment ends deliverability for this registration (§3.1). Retain
    // the same duplicate marker as on delivery, without a delivery report.
    const auto& identity = delivery.identity;
    if (delivery.reassembled) {
        auto& assembly = reassemblies.at(identity);
        if (gateIndex) {
            sendDelivery(identity, assembly.destination, assembly.adu.data(), assembly.adu.size(), *gateIndex);
            ++reassembledDelivered;
        }
        else
            ++abandonedReassembled;
        retireReassembly(assembly);
        return;
    }
    store->setConstraint(identity, BundleStore::Constraint::DISPATCH_PENDING, false);
    const auto wire = store->release(identity, nowMs);
    if (!wire)
        throw cRuntimeError("Pending bundle is no longer in storage");
    if (!gateIndex) {
        ++abandonedStored;
        return;
    }
    const auto decoded = BundleEncoding::decode(*wire, nowMs, BundleEncoding::MAX_BUNDLE_BYTES, false, localClock);
    if (decoded.status != BundleDecodeStatus::ACCEPTED)
        throw cRuntimeError("Pending bundle is no longer decodable");
    sendDelivery(identity, decoded.primary.destination, wire->data() + decoded.payloadOffset, decoded.payloadLength, *gateIndex);
    if (enableDeliveryReports && decoded.primary.requestDeliveryReport)
        generateStatusReport(decoded.primary, BundleStatusAssertion::DELIVERY, nowMs);
}

void BundleProtocolAgent::reportHopLimitExceeded(const BundleDecodeResult& subject, uint64_t nowMs)
{
    if (!enableDeletionReports || !subject.primary.requestDeletionReport)
        return;
    const auto identity = BundleIdentity::fromDecoded(subject);
    if (hopLimitReportSubjects.count(identity))
        return;
    if (hopLimitReportSubjects.size() >= maxHopLimitReportSubjects) {
        ++deletionReportsRefused;
        return;
    }
    // Reserve the report independently of bundle admission. A valid copy may still arrive.
    hopLimitReportSubjects.emplace(identity, subject.expiryMs);
    generateStatusReport(subject.primary, BundleStatusAssertion::DELETION, nowMs, std::nullopt,
                         BundleStatusReason::HOP_LIMIT_EXCEEDED);
}

void BundleProtocolAgent::generateStatusReport(const BundlePrimaryBlock& subject, BundleStatusAssertion assertion, uint64_t nowMs,
                                               std::optional<BundleFragmentExtent> fragmentExtent,
                                               std::optional<BundleStatusReason> reason)
{
    const auto selectCounter = [assertion](size_t& reception, size_t& forwarding, size_t& delivery, size_t& deletion) -> size_t& {
        switch (assertion) {
            case BundleStatusAssertion::RECEPTION: return reception;
            case BundleStatusAssertion::FORWARDING: return forwarding;
            case BundleStatusAssertion::DELIVERY: return delivery;
            case BundleStatusAssertion::DELETION: return deletion;
        }
        throw cRuntimeError("Invalid bundle status assertion");
    };
    auto& refusedReports = selectCounter(receptionReportsRefused, forwardingReportsRefused, deliveryReportsRefused, deletionReportsRefused);
    if ((lastCreationMs == nowMs && lastSequence == UINT64_MAX) ||
        deliveryReportLifetimeMs >= UINT64_MAX - nowMs ||
        !isRepresentableExpiry(nowMs + deliveryReportLifetimeMs + 1)) {
        ++refusedReports;
        return;
    }
    const uint64_t sequence = lastCreationMs == nowMs ? lastSequence + 1 : 0;
    BundlePrimaryBlock primary{subject.reportTo, sourceEid, nowMs, sequence, deliveryReportLifetimeMs};
    primary.administrative = true;
    BundleStatusReport report{subject.source, subject.creationMs, subject.sequence, std::nullopt, assertion, fragmentExtent, reason};
    if (subject.reportStatusTime)
        report.statusTimeMs = nowMs;
    const auto result = store->admit(BundleEncoding::encode(primary, BundleEncoding::encodeStatusReport(report)), nowMs);
    if (!result.acceptedIdentity) {
        ++refusedReports;
        return;
    }
    lastCreationMs = nowMs;
    lastSequence = sequence;
    startStoredDispatch(*result.acceptedIdentity);
    ++selectCounter(receptionReportsGenerated, forwardingReportsGenerated, deliveryReportsGenerated, deletionReportsGenerated);
    if (primary.destination == sourceEid) {
        ++accepted;
        receiveAdministrativeRecord(*result.acceptedIdentity, nowMs);
    }
    else
        handleAccepted(*result.acceptedIdentity, primary.destination, nowMs, std::nullopt, 0,
                       SIMTIME_ZERO, std::nullopt, std::nullopt, true);
}

void BundleProtocolAgent::receiveAdministrativeRecord(const BundleIdentity& identity, uint64_t nowMs)
{
    peakStoredBytes = std::max(peakStoredBytes, store->getByteCount());
    store->setConstraint(identity, BundleStore::Constraint::DISPATCH_PENDING, false);
    const auto wire = store->release(identity, nowMs);
    if (!wire)
        throw cRuntimeError("Administrative bundle missing after admission");
    ++administrativeBundlesDelivered;
    // RFC 9713 §2. The envelope was delivered, including duplicate handling.
    // Only a supported local record can now trigger status indications.
    const auto decoded = BundleEncoding::decode(*wire, nowMs, BundleEncoding::MAX_BUNDLE_BYTES, false, localClock);
    if (!decoded.statusReport || !reportEnabled(decoded.statusReport->assertion) ||
        !BundleEncoding::isSameNode(decoded.statusReport->subjectSource, sourceEid) ||
        !std::all_of(decoded.statusReport->earlierAssertions.begin(), decoded.statusReport->earlierAssertions.end(),
                     [this](const auto& entry) { return reportEnabled(entry.first); }))
        return;
    auto report = decoded.statusReport.value();
    report.earlierAssertions.clear();
    for (const auto& [kind, time] : decoded.statusReport->earlierAssertions) {
        report.assertion = kind;
        report.statusTimeMs = time;
        handleStatusAssertion(decoded, report, nowMs);
    }
    handleStatusAssertion(decoded, *decoded.statusReport, nowMs);
}

void BundleProtocolAgent::handleStatusAssertion(const BundleDecodeResult& decoded, const BundleStatusReport& report, uint64_t nowMs)
{
    auto setSubject = [&](auto *indication) {
        indication->setReporter(decoded.primary.source.c_str());
        indication->setSubjectSource(report.subjectSource.c_str());
        indication->setSubjectCreationMs(report.subjectCreationMs);
        indication->setSubjectSequence(report.subjectSequence);
    };
    auto setFragmentSubject = [&](auto *indication) {
        setSubject(indication);
        if (report.fragmentExtent) {
            indication->setSubjectIsFragment(true);
            indication->setSubjectFragmentOffset(report.fragmentExtent->first);
            indication->setSubjectFragmentLength(report.fragmentExtent->second);
        }
    };
    if (report.assertion == BundleStatusAssertion::FORWARDING || report.assertion == BundleStatusAssertion::DELETION) {
        const bool deleted = report.assertion == BundleStatusAssertion::DELETION;
        ++(deleted ? deletionReportsReceived : forwardingReportsReceived);
        if (gate("dispositionReportOut")->getPathEndGate() == gate("dispositionReportOut"))
            return;
        auto indication = new BundleDispositionReportIndication("bundle disposition status report");
        // A single record can assert forwarding and deletion with the same reason.
        indication->setKind(static_cast<short>(report.assertion));
        setFragmentSubject(indication);
        indication->setLifetimeExpired(report.reason == BundleStatusReason::LIFETIME_EXPIRED);
        indication->setReasonCode(static_cast<uint8_t>(report.reason.value()));
        indication->setHasStatusTime(report.statusTimeMs.has_value());
        indication->setStatusTimeMs(report.statusTimeMs.value_or(0));
        send(indication, "dispositionReportOut");
        return;
    }
    if (report.assertion == BundleStatusAssertion::RECEPTION) {
        ++receptionReportsReceived;
        if (gate("receptionReportOut")->getPathEndGate() == gate("receptionReportOut"))
            return;
        auto indication = new BundleReceptionReportIndication("bundle reception status report");
        indication->setReasonCode(static_cast<uint8_t>(report.reason.value_or(BundleStatusReason::NO_ADDITIONAL_INFORMATION)));
        setFragmentSubject(indication);
        indication->setHasReceptionTime(report.statusTimeMs.has_value());
        indication->setReceptionTimeMs(report.statusTimeMs.value_or(0));
        send(indication, "receptionReportOut");
        return;
    }
    ++deliveryReportsReceived;
    std::unique_ptr<Packet> deliveredObservation;
    if (retireDeliveredBundles && !report.fragmentExtent) {
        const BundleIdentity subject{report.subjectSource, report.subjectCreationMs, report.subjectSequence};
        const auto record = forwardingRecords.find(subject);
        const auto subjectWire = store->findWire(subject);
        if (record != forwardingRecords.end() && subjectWire &&
            BundleEncoding::isSameNode(decoded.primary.source, record->second.destination)) {
            const auto subjectDecoded = BundleEncoding::decode(*subjectWire, nowMs);
            if (subjectDecoded.status == BundleDecodeStatus::ACCEPTED && !subjectDecoded.primary.administrative &&
                subjectDecoded.primary.requestDeliveryReport && subjectDecoded.primary.reportTo == sourceEid) {
                deliveredObservation = std::make_unique<Packet>("deliveredBundle");
                const auto begin = subjectWire->begin() + subjectDecoded.payloadOffset;
                deliveredObservation->insertAtBack(makeShared<BytesChunk>(
                    std::vector<uint8_t>(begin, begin + subjectDecoded.payloadLength)));
                // A delivery report can precede the last TCPCL ACK. The CLA
                // owns its transfer bytes and no longer needs the store copy.
                store->setConstraint(subject, BundleStore::Constraint::TCP_SEGMENTS_PENDING, false);
                store->setConstraint(subject, BundleStore::Constraint::FORWARD_PENDING, false);
                if (!store->release(subject, nowMs))
                    throw cRuntimeError("Delivered bundle disappeared from store");
                forwardingRecords.erase(record);
                ++retiredDeliveredBundles;
                scheduleExpiry();
                notifyForwardingChange();
            }
        }
    }
    if (gate("deliveryReportOut")->getPathEndGate() != gate("deliveryReportOut")) {
        auto indication = new BundleDeliveryReportIndication("bundle delivery status report");
        setSubject(indication);
        indication->setHasDeliveryTime(report.statusTimeMs.has_value());
        indication->setDeliveryTimeMs(report.statusTimeMs.value_or(0));
        send(indication, "deliveryReportOut");
    }
    // The notification borrows an independent payload after the store, queue,
    // counters and timers are updated. Listeners may inspect or re-enter.
    if (deliveredObservation)
        emit(registerSignal("deliveredBundle"), deliveredObservation.get());
}

void BundleProtocolAgent::sendDelivery(const BundleIdentity& identity, const std::string& destination,
                                       const uint8_t *adu, size_t length, int gateIndex)
{
    auto delivery = new BundleDelivery("bundle delivery");
    delivery->setSource(identity.source.c_str());
    delivery->setDestination(destination.c_str());
    delivery->setCreationMs(identity.creationMs);
    delivery->setSequence(identity.sequence);
    delivery->setAduArraySize(length);
    for (size_t i = 0; i < length; ++i)
        delivery->setAdu(i, adu[i]);
    ++delivered;
    send(delivery, "consumerOut", gateIndex);
}

void BundleProtocolAgent::handleMessageWhenUp(cMessage *msg)
{
    const auto nowMs = getCurrentDtnTime();
    purgeExpired(nowMs);
    if (msg != expiryTimer) {
        const std::unique_ptr<cMessage> owner(msg);
        if (msg->arrivedOn("producerIn")) {
            if (auto cancellation = dynamic_cast<BundleCancellation *>(msg))
                handleCancellation(*cancellation, nowMs);
            else
                handleRequest(*check_and_cast<BundleRequest *>(msg), nowMs);
        }
        else if (msg->arrivedOn("registrationIn"))
            handleRegistration(*check_and_cast<BundleRegistration *>(msg), nowMs);
        else if (msg->arrivedOn("bundleIn"))
            handleIncoming(*check_and_cast<Packet *>(msg), nowMs);
        else
            throw cRuntimeError("Unexpected bundle agent message");
    }
    scheduleExpiry();
    notifyForwardingChange();
}

void BundleProtocolAgent::handleMessageWhenDown(cMessage *msg)
{
    if (msg->arrivedOn("producerIn")) {
        const std::unique_ptr<cMessage> owner(msg);
        if (auto cancellation = dynamic_cast<BundleCancellation *>(msg))
            handleCancellation(*cancellation, std::nullopt);
        else
            sendResult(*check_and_cast<BundleRequest *>(msg), BUNDLE_DOWN);
    }
    else if (msg->arrivedOn("bundleIn")) {
        ++refused;
        delete msg;
    }
    else
        ApplicationBase::handleMessageWhenDown(msg);
}

void BundleProtocolAgent::handleStartOperation(LifecycleOperation *)
{
    if (acceptBpsecWaypointHopCount && (!security || !security->protectsPrimary() || security->encryptsPayload() ||
                                        services.empty() || !producerIds.empty()))
        throw cRuntimeError("The BPSec waypoint destination requires a primary-and-payload integrity consumer");
    if (security && (security->getLocalNode() != sourceEid || initialCredits || fragmentPayloadBytes ||
        maxReassemblyBytes || forwardFragments || statusReportsEnabled()))
        throw cRuntimeError("Bundle security requires an end-to-end whole-bundle agent with the configured administrative endpoint");
    if (initialCredits && creditAgentStarted)
        throw cRuntimeError("Spray-and-Wait agent has volatile credits and cannot restart");
    creditAgentStarted = true;
    if ((*par("exportQueueFile").stringValue() || *par("importQueueFile").stringValue()) &&
        (security || statusReportsEnabled() || deleteOnNoKnownRoute || deleteOnNoTimelyContact || !services.empty()))
        throw cRuntimeError("Queue transfer requires a plain origin agent without reports, local services or route deletion");
    if (storeOffline) {
        if (!storeRestarts && *par("importQueueFile").stringValue())
            importQueue(par("importQueueFile").stringValue());
        // Charge downtime against the original lifetime before any contact
        // can inspect a record. Offline expiry generates no network traffic.
        auto before = expired;
        purgeExpired(getCurrentDtnTime(), false);
        expiredOffline += expired - before;
        recoveredRecords += store->getRecordCount();
        recoveredRetiredIdentities += store->getTombstoneCount() - store->getRecordCount();
        storeRestarts++;
        storeOffline = false;
        scheduleExpiry();
        notifyForwardingChange();
    }
}

void BundleProtocolAgent::handleStopOperation(LifecycleOperation *)
{
    clearVolatileState();
}

void BundleProtocolAgent::handleCrashOperation(LifecycleOperation *)
{
    clearVolatileState();
}

void BundleProtocolAgent::finish()
{
    if (persistentStore) {
        if (storeOffline) {
            auto before = expired;
            purgeExpired(getCurrentDtnTime(), false);
            expiredOffline += expired - before;
        }
        recordScalar("storeRestarts", storeRestarts);
        recordScalar("recoveredRecords", recoveredRecords);
        recordScalar("recoveredRetiredIdentities", recoveredRetiredIdentities);
        recordScalar("expiredOffline", expiredOffline);
    }
    recordScalar("accepted", accepted);
    recordScalar("refused", refused);
    recordScalar("deletedUnsupportedBlock", deletedUnsupportedBlock);
    recordScalar("duplicates", duplicates);
    recordScalar("conflicts", conflicts);
    recordScalar("delivered", delivered);
    recordScalar("abandoned", abandonedStored + abandonedReassembled);
    recordScalar("expired", expired);
    recordScalar("expiredBytes", expiredBytes);
    if (deleteOnNoKnownRoute)
        recordScalar("deletedNoKnownRoute", deletedNoKnownRoute);
    if (deleteOnNoTimelyContact)
        recordScalar("deletedNoTimelyContact", deletedNoTimelyContact);
    if (deleteOnNoKnownRoute || deleteOnNoTimelyContact)
        recordScalar("routingDeletionReplays", routingDeletionReplays);
    if (maxDataBundleResidenceMs)
        recordScalar("trafficParedReplays", trafficParedReplays);
    recordScalar("peakStoredBytes", peakStoredBytes);
    if (canceledTransmissions)
        recordScalar("canceledTransmissions", canceledTransmissions);
    recordScalar("stoppedDiscards", stoppedDiscards);
    recordScalar("storedRecords", store->getRecordCount());
    if (retireOnTcpNotAcceptable)
        recordScalar("retiredNotAcceptable", retiredNotAcceptable);
    if (retireDeliveredBundles)
        recordScalar("retiredDeliveredBundles", retiredDeliveredBundles);
    recordScalar("storedBytes", store->getByteCount());
    recordScalar("tombstones", store->getTombstoneCount());
    recordScalar("udpSubmitted", udpSubmitted);
    recordScalar("udpRefused", udpRefused);
    if (tcpInterrupted)
        recordScalar("tcpInterrupted", tcpInterrupted);
    if (maxReassemblyBytes) {
        recordScalar("reassembledDelivered", reassembledDelivered);
        recordScalar("reassemblyBytes", reassemblyBytes);
        recordScalar("peakReassemblyBytes", peakReassemblyBytes);
    }
    if (enableDeliveryReports) {
        recordScalar("deliveryReportsGenerated", deliveryReportsGenerated);
        recordScalar("deliveryReportsReceived", deliveryReportsReceived);
        recordScalar("deliveryReportsRefused", deliveryReportsRefused);
    }
    if (enableReceptionReports) {
        recordScalar("receptionReportsGenerated", receptionReportsGenerated);
        recordScalar("receptionReportsReceived", receptionReportsReceived);
        recordScalar("receptionReportsRefused", receptionReportsRefused);
    }
    if (enableForwardingReports) {
        recordScalar("forwardingReportsGenerated", forwardingReportsGenerated);
        recordScalar("forwardingReportsReceived", forwardingReportsReceived);
        recordScalar("forwardingReportsRefused", forwardingReportsRefused);
    }
    if (enableDeletionReports) {
        recordScalar("deletionReportsGenerated", deletionReportsGenerated);
        recordScalar("deletionReportsReceived", deletionReportsReceived);
        recordScalar("deletionReportsRefused", deletionReportsRefused);
    }
    recordScalar("administrativeBundlesDelivered", administrativeBundlesDelivered);
    ASSERT(accepted + reassembledDelivered == delivered + abandonedStored + administrativeBundlesDelivered +
           expired + deletedNoKnownRoute + deletedNoTimelyContact + retiredDeliveredBundles + retiredNotAcceptable +
           canceledTransmissions + stoppedDiscards + store->getRecordCount());
}

} // namespace inet::dtn

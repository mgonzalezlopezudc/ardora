//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#ifndef __INET_BUNDLEPROTOCOLAGENT_H
#define __INET_BUNDLEPROTOCOLAGENT_H

#include <list>

#include "inet/applications/base/ApplicationBase.h"
#include "ardora/applications/dtn/BundleRequest_m.h"
#include "ardora/applications/dtn/BundleStore.h"
#include "inet/common/packet/chunk/BytesChunk.h"

namespace inet {
class Packet;
}

namespace inet::dtn {

class BundleUdpCla;

/**
 * @ingroup maritime_dtn
 *
 * Owns local BPv7 admission, retention, reassembly and delivery to registered services. Application
 * acceptance can precede a forwarding opportunity or expiry in storage.
 */
class INET_API BundleProtocolAgent : public ApplicationBase
{
  public:
    /**
     * Holds per-bundle forwarding state separately from stored bytes, including admission time,
     * routing credits and pending block updates.
     */
    struct ForwardingRecord
    {
        std::string destination;
        simtime_t admissionTime;
        std::optional<BundleDecodeResult::AgeBlock> ageBlock;
        uint16_t credits = 0;
        simtime_t creditExpiry;
        std::optional<BundleDecodeResult::HopCountBlock> hopCountBlock;
        std::optional<BundleDecodeResult::PreviousNodeBlock> previousNodeRewrite;
        bool forwardingReported = false;
        std::optional<simtime_t> routingDeletionExpiry;
        bool udpAttempted = false;
        size_t activeTcpTransfers = 0;
        size_t tcpTransfersWithUnsentData = 0;
        bool originatedHere = false;
        // Kept with the retained bytes so expiry and restart cannot leave a
        // recovery opportunity attached to a different admission.
        std::string firstRelay;
        std::vector<std::string> onwardContacts;
        std::optional<int> cancelingProducerGate; // Only until a CLA takes the bundle.
    };

    /** Retained bundle properties needed to compute a scheduled UDP route. */
    struct ScheduledSnapshot
    {
        size_t wireBytes;
        std::string destination;
        simtime_t expiry;
    };

    /** Borrowed subject of the bundleDispatchPending signal. */
    struct DispatchPendingEvent : cObject
    {
        const BundleIdentity& identity;

        explicit DispatchPendingEvent(const BundleIdentity& identity) : identity(identity) {}
    };

  private:
    // The receive procedure owns a pending bundle before it can enter the
    // bounded store. The subject becomes identifiable once its envelope is read.
    struct Reception
    {
        BundleProtocolAgent& agent;
        Reception *previous;
        std::optional<BundleIdentity> identity;

        explicit Reception(BundleProtocolAgent& agent);
        ~Reception();
        void identify(const BundleDecodeResult& decoded);
        bool matches(const BundleIdentity& subject) const;
    };

    struct PendingDelivery
    {
        BundleIdentity identity;
        bool reassembled;
    };

    struct Service
    {
        int gateIndex;
        bool active = false;
        bool abandonOnFailure = false;
        std::list<PendingDelivery> pending;
    };

    struct Reassembly
    {
        std::string destination;
        uint64_t expiry;
        size_t totalLength;
        size_t filled = 0;
        bool retired = false;
        std::vector<uint8_t> adu;
        std::vector<bool> present;
        std::vector<BundleStore::ExpiredReportSubject> expiryReports;
        std::vector<uint8_t> opaqueBytes;
        std::vector<BundleDecodeResult::OpaqueBlock> opaqueBlocks;
        bool haveOffsetZero = false;
        // Each pending fragment contributed at least one new byte, so this
        // metadata has at most totalLength entries.
        std::vector<BundleFragmentExtent> pendingFragments;
        std::optional<BundleFragmentExtent> zeroFragment;

        size_t retainedBytes() const { return adu.size() + opaqueBytes.size(); }
    };

    std::string sourceEid;
    uint64_t epochOffsetMs = 0;
    uint64_t ticksPerMs = 0;
    std::vector<std::string> producerIds;
    std::map<std::string, Service> services;
    std::optional<BundleStore> store;
    Reception *reception = nullptr;
    bool persistentStore = false;
    bool storeOffline = false;
    size_t storeRestarts = 0;
    size_t recoveredRecords = 0;
    size_t recoveredRetiredIdentities = 0;
    size_t expiredOffline = 0;
    std::map<BundleIdentity, ForwardingRecord> forwardingRecords;
    std::map<BundleIdentity, Reassembly> reassemblies;
    std::map<BundleIdentity, uint64_t> hopLimitReportSubjects;
    size_t maxReassemblyBytes = 0;
    size_t maxReassemblies = 0;
    size_t reassemblyBytes = 0;
    size_t peakReassemblyBytes = 0;
    size_t maxReassemblyReportSubjects = 0;
    size_t reassemblyReportSubjects = 0;
    size_t maxHopLimitReportSubjects = 0;
    size_t reassembledDelivered = 0;
    size_t fragmentPayloadBytes = 0;
    size_t refragmentPayloadBytes = 0;
    bool forwardFragments = false;
    bool forwardHopCount = false;
    BundleClock localClock = BundleClock::ACCURATE;
    bool zeroCreationTime = false;
    bool attachPreviousNode = false;
    bool bpsecWaypoint = false;
    bool acceptBpsecWaypointHopCount = false;
    std::string bpsecWaypointSource;
    std::string bpsecWaypointDestination;
    uint64_t bpsecWaypointMaxResidence = 0;
    bool enableDeliveryReports = false;
    bool retireDeliveredBundles = false;
    size_t retiredDeliveredBundles = 0;
    bool retireOnTcpNotAcceptable = false;
    size_t retiredNotAcceptable = 0;
    bool enableReceptionReports = false;
    bool enableForwardingReports = false;
    bool enableDeletionReports = false;
    uint64_t maxDataBundleResidenceMs = 0;
    bool deleteOnNoKnownRoute = false;
    bool deleteOnNoTimelyContact = false;
    uint64_t deliveryReportLifetimeMs = 0;
    size_t deliveryReportsGenerated = 0;
    size_t administrativeBundlesDelivered = 0; // Includes bundles whose record was ignored.
    size_t deliveryReportsReceived = 0;
    size_t deliveryReportsRefused = 0;
    size_t receptionReportsGenerated = 0;
    size_t receptionReportsReceived = 0;
    size_t receptionReportsRefused = 0;
    size_t forwardingReportsGenerated = 0, forwardingReportsReceived = 0, forwardingReportsRefused = 0;
    size_t deletedUnsupportedBlock = 0;
    size_t deletionReportsGenerated = 0, deletionReportsReceived = 0, deletionReportsRefused = 0;
    BundleUdpCla *udpCla = nullptr;
    IBundleSecurity *security = nullptr;
    uint16_t initialCredits = 0;
    bool creditAgentStarted = false;
    cMessage *expiryTimer = nullptr;

    std::optional<uint64_t> lastCreationMs;
    uint64_t lastSequence = 0;
    size_t accepted = 0;
    size_t refused = 0;
    size_t duplicates = 0;
    size_t conflicts = 0;
    size_t delivered = 0;
    size_t abandonedStored = 0;
    size_t abandonedReassembled = 0;
    size_t expired = 0;
    size_t expiredBytes = 0;
    size_t deletedNoKnownRoute = 0;
    size_t deletedNoTimelyContact = 0;
    size_t routingDeletionReplays = 0;
    size_t trafficParedReplays = 0;
    size_t peakStoredBytes = 0;
    size_t canceledTransmissions = 0;
    size_t stoppedDiscards = 0;
    size_t udpSubmitted = 0;
    size_t udpRefused = 0;
    bool ltpSubmitted = false;
    size_t tcpInterrupted = 0;

    BundleUdpCla *getConfiguredUdpCla() const;
    uint64_t getCurrentDtnTime() const;
    bool isRepresentableExpiry(uint64_t expiryMs) const;
    BundleStore::AdmissionResult admitWithResidenceLimit(std::vector<uint8_t>&& wire, const BundleDecodeResult& decoded,
                                                        uint64_t nowMs);
    bool isUnknownLocalService(const std::string& destination) const;
    bool supportsHopCount(const BundleDecodeResult& decoded) const;
    bool acceptsDestination(const BundleDecodeResult& decoded) const;
    void purgeExpired(uint64_t nowMs, bool reportDeletions = true);
    bool statusReportsEnabled() const;
    bool reportEnabled(BundleStatusAssertion assertion) const;
    void scheduleExpiry();
    void clearVolatileState();
    void exportQueue(const char *path) const;
    void importQueue(const char *path);
    void notifyForwardingChange();
    void announceDispatchPending(const BundleIdentity& identity);
    void startStoredDispatch(const BundleIdentity& identity);
    void sendResult(const BundleRequest& request, BundleRequestOutcome outcome, const BundleIdentity *identity = nullptr);
    void handleRequest(const BundleRequest& request, uint64_t nowMs);
    void handleCancellation(const BundleCancellation& request, std::optional<uint64_t> nowMs);
    void originateFragments(const BundleRequest& request, const BundlePrimaryBlock& primary, uint64_t nowMs);
    void handleRegistration(const BundleRegistration& registration, uint64_t nowMs);
    void handleIncoming(Packet& packet, uint64_t nowMs);
    void admitWaypointBundle(std::vector<uint8_t>&& wire, uint64_t nowMs);
    BundleStore::Admission admitIncomingWire(std::vector<uint8_t>&& wire, uint64_t nowMs, bool allowFragments);
    BundleStore::Admission storeIncomingBundle(std::vector<uint8_t>&& wire, const BundleDecodeResult& decoded,
                                               uint64_t nowMs);
    BundleStore::Admission acceptFragment(const std::vector<uint8_t>& wire, const BundleDecodeResult& decoded);
    BundleStore::Admission acceptSplitBundle(const std::vector<uint8_t>& wire, const BundleDecodeResult& parent, uint64_t nowMs);
    BundleStore::Admission mergeMaterial(const BundleIdentity& identity, Reassembly& assembly, const std::vector<uint8_t>& wire,
                                         const BundleDecodeResult& decoded, const BundlePrimaryBlock *reportSubject = nullptr);
    void retireReassembly(Reassembly& assembly);
    void handleAccepted(const BundleIdentity& identity, const std::string& destination, uint64_t nowMs,
                        std::optional<BundleDecodeResult::AgeBlock> age = std::nullopt,
                        uint16_t credits = 0, simtime_t creditExpiry = SIMTIME_ZERO,
                        std::optional<BundleDecodeResult::HopCountBlock> hopCount = std::nullopt,
                        std::optional<BundleDecodeResult::PreviousNodeBlock> previousNodeRewrite = std::nullopt,
                        bool administrative = false);
    void dispatchLocal(Service& service, uint64_t nowMs);
    void finishLocalDelivery(const PendingDelivery& delivery, std::optional<int> gateIndex, uint64_t nowMs);
    void reportHopLimitExceeded(const BundleDecodeResult& subject, uint64_t nowMs);
    void generateStatusReport(const BundlePrimaryBlock& subject, BundleStatusAssertion assertion, uint64_t nowMs,
                              std::optional<BundleFragmentExtent> fragmentExtent = std::nullopt,
                              std::optional<BundleStatusReason> reason = std::nullopt);
    void handleStatusAssertion(const BundleDecodeResult& decoded, const BundleStatusReport& report, uint64_t nowMs);
    void receiveAdministrativeRecord(const BundleIdentity& identity, uint64_t nowMs);
    void sendDelivery(const BundleIdentity& identity, const std::string& destination,
                      const uint8_t *adu, size_t length, int gateIndex);

  protected:
    void initialize(int stage) override;
    void handleMessageWhenUp(cMessage *msg) override;
    void handleMessageWhenDown(cMessage *msg) override;
    void handleStartOperation(LifecycleOperation *operation) override;
    void handleStopOperation(LifecycleOperation *operation) override;
    void handleCrashOperation(LifecycleOperation *operation) override;
    void finish() override;

  public:
    const std::map<BundleIdentity, ForwardingRecord>& getForwardingRecords();
    std::optional<simtime_t> getForwardingExpiry(const BundleIdentity& identity) const;
    Ptr<const BytesChunk> prepareForwardingData(const BundleIdentity& identity) const;
    bool deletesOnRoutingFailure(BundleStatusReason reason) const;
    void deleteRoutingFailure(const BundleIdentity& identity, BundleStatusReason reason);
    const std::string& getSourceEid() const { return sourceEid; }
    /** The normalized destination is empty unless this agent is a waypoint. */
    const std::string& getBpsecWaypointDestination() const { return bpsecWaypointDestination; }
    bool usesCreditTransfers() const { return initialCredits != 0; }
    /** Check the reverse binding when a UDP adapter starts or restarts. */
    bool isConfiguredUdpCla(const BundleUdpCla& adapter) const { return getConfiguredUdpCla() == &adapter; }
    /** Available during local initialization, even before this agent initializes. */
    bool isScheduledUdpRoutingConfigured() const;
    /** Check the agent's validated forwarding policies after local initialization. */
    bool supportsScheduledUdpRouting() const;
    BundleStore::Admission admitTcpBundle(std::vector<uint8_t>&& wire, bool allowFragments = false);
    std::optional<simtime_t> admitCreditOffer(const std::vector<uint8_t>& wire, uint16_t credits, simtime_t expires);
    void debitCredits(const BundleIdentity& identity, uint16_t credits);
    /** During a store outage the adapter must retain its per-contact markers. */
    bool isStoreOffline() const { return storeOffline; }
    /** A recovery snapshot requires an attempted local bundle with a retained onward path. */
    std::optional<ScheduledSnapshot> getScheduledSnapshot(const BundleIdentity& identity, bool recovery = false) const;
    void markUdpAttempt(const BundleIdentity& identity, const std::string& firstRelay = {},
                        const std::vector<std::string>& onwardContacts = {});
    size_t countUdpAttemptedRecords() const;
    void recordUdpDisposition(const BundleIdentity& identity, bool submitted);
    void recordLtpSubmission(const BundleIdentity& identity);
    bool hasRetentionConstraint(const BundleIdentity& identity, BundleStore::Constraint constraint) const;
    /** A receive procedure is active even when the primary block cannot identify its subject. */
    bool hasPendingReception() const { return reception != nullptr; }
    size_t getReassemblyBytes() const { return reassemblyBytes; }
    /** Snapshot the complete payload held for delivery under its original byte-zero fragment identity. */
    std::optional<std::vector<uint8_t>> getReassembledPayload(BundleIdentity carrier) const;
    enum class TcpProgress { STARTED, END_SENT, COMPLETED, ABORTED_BEFORE_END };
    void recordTcpProgress(const BundleIdentity& identity, TcpProgress progress);
    enum class TcpDirection { TRANSMIT, RECEIVE };
    void recordTcpFailure(TcpDirection direction, uint64_t transferId, cModule *adapter);
    enum class TcpOutcome { ACKNOWLEDGED, NOT_ACCEPTABLE };
    void recordTcpForwarding(const BundleIdentity& identity, TcpOutcome outcome = TcpOutcome::ACKNOWLEDGED);
    void recordTcpInterrupted(const BundleIdentity& identity);
    ~BundleProtocolAgent() override;
};

} // namespace inet::dtn

#endif

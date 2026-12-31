//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#ifndef __INET_BUNDLEENCODING_H
#define __INET_BUNDLEENCODING_H

#include <map>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "inet/common/INETDefs.h"

namespace inet::dtn {

class IBundleSecurity;

/// RFC 9171 §5.5 refers to the clock at the node processing the bundle.
enum class BundleClock { ACCURATE, UNCERTAIN };

/// Optional wire fields for unprotected whole data bundles. Mutable
/// extension blocks always use CRC-32C, including after a relay rewrite.
struct BundleOriginOptions
{
    bool useCrc16 = false;
    bool includeAge = false;
    int hopLimit = -1; // Omit Hop Count unless the producer selects a limit.
};

/**
 * @ingroup maritime_dtn
 *
 * Carries the endpoints, creation timestamp, lifetime and status report flags shared by the bundle
 * codec and store.
 */
struct BundlePrimaryBlock
{
    std::string destination;
    std::string source;
    uint64_t creationMs = 0;
    uint64_t sequence = 0;
    uint64_t lifetimeMs = 0;
    std::string reportTo = "dtn:none";
    bool requestDeliveryReport = false;
    bool reportStatusTime = false;
    bool administrative = false;
    bool requestReceptionReport = false;
    bool requestForwardingReport = false;
    bool requestDeletionReport = false;

    bool requestsStatusReport() const
    {
        return requestReceptionReport || requestForwardingReport || requestDeliveryReport || requestDeletionReport;
    }
};

/**
 * @ingroup maritime_dtn
 *
 * Identifies the processing event that a bundle status report describes.
 */
enum class BundleStatusAssertion { RECEPTION = 0, FORWARDING = 1, DELIVERY = 2, DELETION = 3 };

/**
 * @ingroup maritime_dtn
 *
 * Explains why the reporting node took the indicated action on the subject bundle.
 */
enum class BundleStatusReason : uint8_t {
    NO_ADDITIONAL_INFORMATION = 0,
    LIFETIME_EXPIRED = 1,
    TRANSMISSION_CANCELED = 3,
    NO_KNOWN_ROUTE = 6,
    NO_TIMELY_CONTACT = 7,
    BLOCK_UNINTELLIGIBLE = 8,
    HOP_LIMIT_EXCEEDED = 9,
    TRAFFIC_PARED = 10,
    BLOCK_UNSUPPORTED = 11
};

using BundleFragmentExtent = std::pair<uint64_t, uint64_t>;

/**
 * @ingroup maritime_dtn
 *
 * Relates a status assertion to the original bundle so the source can match a report to its
 * submission.
 */
struct BundleStatusReport
{
    std::string subjectSource;
    uint64_t subjectCreationMs;
    uint64_t subjectSequence;
    std::optional<uint64_t> statusTimeMs;
    BundleStatusAssertion assertion;
    std::optional<BundleFragmentExtent> fragmentExtent = std::nullopt;
    std::optional<BundleStatusReason> reason = std::nullopt;
    // assertion and statusTimeMs identify the last true item in wire order.
    std::map<BundleStatusAssertion, std::optional<uint64_t>> earlierAssertions = {};
};

/**
 * @ingroup maritime_dtn
 *
 * Classifies the outcome of examining a serialized bundle before admission or forwarding.
 */
enum class BundleDecodeStatus
{
    ACCEPTED,
    MALFORMED,
    BAD_CRC,
    UNSUPPORTED,
    UNSUPPORTED_UNVALIDATED,
    OVERSIZE,
    INVALID_TIME,
    EXPIRED,
    DELETE_UNSUPPORTED_BLOCK
};

/**
 * @ingroup maritime_dtn
 *
 * Describes a decoded bundle using offsets into the original wire image. Check the decode status
 * before using those offsets and keep the bytes unchanged.
 */
struct BundleDecodeResult
{
    /** Locates the payload in the original application data unit by byte offset and total length. */
    struct Fragment
    {
        uint64_t offset;
        uint64_t totalAduLength;
    };

    /** Locates the serialized age field so a relay can add residence time in milliseconds. */
    struct AgeBlock
    {
        uint64_t valueMs;
        size_t start;
        size_t dataField;
        size_t end;
    };

    /** Records the hop limit, current count and wire offsets needed to update the block. */
    struct HopCountBlock
    {
        uint64_t limit;
        uint64_t count;
        size_t start;
        size_t dataField;
        size_t end;
    };

    /**
     * Identifies the previous node and the extent of its serialized block for replacement on
     * forwarding.
     */
    struct PreviousNodeBlock
    {
        std::string nodeEid;
        uint64_t number;
        size_t start;
        size_t end;
    };

    /** Bounds of an uninterpreted canonical block retained in the wire image. */
    struct OpaqueBlock
    {
        uint64_t type;
        uint64_t number;
        bool replicated;
        size_t start;
        size_t end;
    };

    BundleDecodeStatus status = BundleDecodeStatus::MALFORMED;
    BundlePrimaryBlock primary;
    uint64_t expiryMs = 0;
    std::optional<AgeBlock> ageBlock;
    std::optional<HopCountBlock> hopCountBlock;
    std::optional<PreviousNodeBlock> previousNodeBlock;
    uint64_t firstUnusedBlockNumber = 2;
    std::optional<Fragment> fragment;
    std::optional<BundleStatusReport> statusReport;
    size_t unsupportedBlockReportRequests = 0;
    std::vector<OpaqueBlock> opaqueBlocks;
    uint64_t primaryCrcType = 0;
    uint64_t payloadCrcType = 0;
    uint64_t rawPrimaryFlags = 0;
    uint64_t rawPayloadFlags = 0;
    size_t payloadOffset = 0;
    size_t payloadLength = 0;
    size_t primaryEnd = 0;
    size_t payloadBlockStart = 0;

    size_t opaqueBlockBytes() const;
};

/**
 * @ingroup maritime_dtn
 *
 * Encodes and validates the modeled BPv7 subset. Relays can update forwarding blocks using a
 * successful decode of the same bytes. Decode the new wire image again before reusing offsets.
 */
class INET_API BundleEncoding
{
  public:
    static constexpr size_t MAX_BUNDLE_BYTES = 65507;

    static bool isSupportedSource(const std::string& eid);
    static bool isSupportedDestination(const std::string& eid);
    static std::optional<std::string> normalizeEndpoint(const std::string& eid, bool source);
    static std::optional<std::string> normalizeAdministrativeEndpoint(const std::string& eid);
    static std::vector<uint8_t> encodeStatusReport(const BundleStatusReport& report);
    static bool canFragment(const BundleDecodeResult& decoded);
    /// Encode a proper subextent of a successfully decoded whole bundle or fragment.
    static std::optional<std::vector<uint8_t>> encodeFragment(const std::vector<uint8_t>& wire, const BundleDecodeResult& decoded,
                                                               size_t position, size_t length);
    /// Compare complete block bytes in wire order, optionally projected to replicated blocks.
    static bool sameOpaqueBlocks(const std::vector<uint8_t>& firstWire, const std::vector<BundleDecodeResult::OpaqueBlock>& first,
                                 const std::vector<uint8_t>& secondWire, const std::vector<BundleDecodeResult::OpaqueBlock>& second,
                                 bool replicatedOnly);
    static bool isSameNode(const std::string& first, const std::string& second);
    static size_t getEncodedSize(const BundlePrimaryBlock& primary, size_t payloadLength,
                                 std::optional<BundleDecodeResult::Fragment> fragment = std::nullopt,
                                 BundleOriginOptions options = {});
    static std::vector<uint8_t> encode(const BundlePrimaryBlock& primary, const std::vector<uint8_t>& payload,
                                       std::optional<BundleDecodeResult::Fragment> fragment = std::nullopt,
                                       BundleOriginOptions options = {});
    /// The block offsets come from a successful decode of the same wire.
    static std::optional<std::vector<uint8_t>> advanceAge(const std::vector<uint8_t>& wire,
                                                         const BundleDecodeResult::AgeBlock& age, uint64_t residenceMs);
    static std::optional<std::vector<uint8_t>> advanceForwardingExtensions(
        const std::vector<uint8_t>& wire, const std::optional<BundleDecodeResult::AgeBlock>& age,
        uint64_t residenceMs, const std::optional<BundleDecodeResult::HopCountBlock>& hop,
        const std::optional<BundleDecodeResult::PreviousNodeBlock>& previousNode = std::nullopt);
    /// On success the payload offsets refer to wire. The caller retains those bytes unchanged for relaying.
    static BundleDecodeResult decode(const std::vector<uint8_t>& wire, uint64_t nowMs,
                                     size_t maxBytes = MAX_BUNDLE_BYTES, bool supportFragments = false,
                                     BundleClock clock = BundleClock::ACCURATE);
    /// Permit a five-field payload on plain whole data only. The primary CRC is still required.
    static BundleDecodeResult decodeWithOptionalPayloadCrc(const std::vector<uint8_t>& wire, uint64_t nowMs);
    /// Inspect a retained bundle for routing without interpreting its administrative ADU.
    static BundleDecodeResult decodeEnvelope(const std::vector<uint8_t>& wire, uint64_t nowMs, bool supportFragments = false);
    /// Validate before applying RFC 9171 §5.6 step 4. Returned offsets refer to the resulting wire image.
    /// Administrative ADUs stay opaque here. Use decode() at the destination to interpret them.
    static BundleDecodeResult decodeReceived(std::vector<uint8_t>& wire, uint64_t nowMs, bool supportFragments = false,
                                             BundleClock clock = BundleClock::ACCURATE);
    /// Checks the bounded BIB and Hop Count shape without verifying either integrity result.
    static BundleDecodeResult decodeProtectedWaypoint(const std::vector<uint8_t>& wire, uint64_t nowMs);
    /// The local security acceptor verifies protection before reconstructing a plain bundle for delivery.
    static std::optional<std::vector<uint8_t>> openProtected(const std::vector<uint8_t>& wire, uint64_t nowMs,
                                                             const IBundleSecurity& security);
    static std::optional<std::vector<uint8_t>> openProtected(const std::vector<uint8_t>& wire, uint64_t nowMs,
                                                             const IBundleSecurity& security, bool allowWaypointHopCount);
    static std::optional<std::vector<uint8_t>> protect(const std::vector<uint8_t>& wire, uint64_t nowMs,
                                                       IBundleSecurity& security);
};

} // namespace inet::dtn

#endif

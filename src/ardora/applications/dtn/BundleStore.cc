//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#include "ardora/applications/dtn/BundleStore.h"

#include <algorithm>
#include <stdexcept>

namespace inet::dtn {

static constexpr uint64_t IS_FRAGMENT = 1;

BundleIdentity BundleIdentity::fromDecoded(const BundleDecodeResult& decoded)
{
    const auto& primary = decoded.primary;
    BundleIdentity identity{primary.source, primary.creationMs, primary.sequence};
    if (decoded.fragment)
        identity.fragmentExtent.emplace(decoded.fragment->offset, decoded.payloadLength);
    return identity;
}

BundleStore::BundleStore(size_t maxRecords, size_t maxTombstones, size_t maxBytes) :
    maxRecords(maxRecords), maxTombstones(maxTombstones), maxBytes(maxBytes)
{
    if (maxRecords == 0 || maxTombstones == 0 || maxBytes == 0)
        throw std::invalid_argument("bundle store capacities must be positive");
}

void BundleStore::includeExpiry(const BundleIdentity& identity, uint64_t expiryMs)
{
    if (!expiries.empty())
        expiries.emplace(expiryMs, identity);
    else if (!earliestExpiryMs || expiryMs < *earliestExpiryMs)
        earliestExpiryMs = expiryMs;
}

bool BundleStore::hasCapacity(size_t wireBytes, size_t count) const
{
    return count <= maxRecords - recordCount && count <= maxTombstones - entries.size() &&
           wireBytes <= maxBytes - byteCount;
}

bool BundleStore::containsRecord(const BundleIdentity& identity) const
{
    return findWire(identity) != nullptr;
}

const std::vector<uint8_t> *BundleStore::findWire(const BundleIdentity& identity) const
{
    const auto entry = entries.find(identity);
    return entry != entries.end() && entry->second.wire ? &*entry->second.wire : nullptr;
}

bool BundleStore::equalExceptPreviousNode(const std::vector<uint8_t>& first, BlockRange firstNode,
                                         const std::vector<uint8_t>& second, BlockRange secondNode)
{
    if (firstNode.first > secondNode.first)
        return equalExceptPreviousNode(second, secondNode, first, firstNode);
    const auto [firstStart, firstEnd] = firstNode;
    const auto [secondStart, secondEnd] = secondNode;
    // Compare the projected wire in three slices, even when the block moved.
    const auto firstTail = firstEnd + (secondStart - firstStart);
    return firstTail <= first.size() && first.size() - firstTail == second.size() - secondEnd &&
           std::equal(first.begin(), first.begin() + firstStart, second.begin()) &&
           std::equal(first.begin() + firstEnd, first.begin() + firstTail, second.begin() + firstStart) &&
           std::equal(first.begin() + firstTail, first.end(), second.begin() + secondEnd);
}

BundleStore::AdmissionResult BundleStore::admit(std::vector<uint8_t>&& wire, uint64_t nowMs, std::optional<uint64_t> expiryCap,
                                              bool supportFragments)
{
    const auto decoded = BundleEncoding::decode(wire, nowMs, BundleEncoding::MAX_BUNDLE_BYTES, supportFragments);
    return admitDecoded(std::move(wire), decoded, nowMs, expiryCap);
}

BundleStore::AdmissionResult BundleStore::admitDecoded(std::vector<uint8_t>&& wire, const BundleDecodeResult& decoded,
                                                      uint64_t nowMs, std::optional<uint64_t> expiryCap, bool trafficParing)
{
    expire(nowMs);
    if (decoded.status != BundleDecodeStatus::ACCEPTED)
        return {Admission::INVALID, decoded.status, std::nullopt};
    const auto expires = std::min(decoded.expiryMs, expiryCap.value_or(decoded.expiryMs));
    if (expires <= nowMs)
        return {Admission::INVALID, BundleDecodeStatus::EXPIRED, std::nullopt};
    const auto identity = BundleIdentity::fromDecoded(decoded);
    const BlockRange previousNode = decoded.previousNodeBlock
        ? BlockRange{decoded.previousNodeBlock->start, decoded.previousNodeBlock->end} : BlockRange{};
    auto existing = entries.find(identity);
    if (existing != entries.end()) {
        const auto& retained = existing->second;
        if (retained.disposition == ReleaseDisposition::ROUTING_DELETED)
            return {Admission::ROUTING_DELETED, decoded.status, std::nullopt};
        if (retained.disposition == ReleaseDisposition::TRAFFIC_PARED)
            return {Admission::TRAFFIC_PARED, decoded.status, std::nullopt};
        const bool duplicate = !retained.wire || equalExceptPreviousNode(*retained.wire, retained.previousNode, wire, previousNode);
        return {duplicate ? Admission::DUPLICATE : Admission::CONFLICT, decoded.status, std::nullopt};
    }
    if (!hasCapacity(wire.size()))
        return {Admission::FULL, decoded.status, std::nullopt};

    // Both capacities share one entry. Its bytes may be released earlier than its identity.
    size_t size = wire.size();
    const auto originalExpiry = trafficParing && expires < decoded.expiryMs ? std::optional(decoded.expiryMs) : std::nullopt;
    entries.emplace(identity, Entry{expires, std::move(wire), previousNode, ReleaseDisposition::COMPLETED, originalExpiry});
    includeExpiry(identity, expires);
    recordCount++;
    byteCount += size;
    return {Admission::ACCEPTED, decoded.status, identity};
}

BundleStore::Admission BundleStore::admitFragmentSet(std::vector<std::vector<uint8_t>>&& wires, uint64_t nowMs,
                                                     std::vector<BundleIdentity>& identities, const std::vector<uint8_t> *parentWire)
{
    expire(nowMs);
    const auto parent = parentWire ? std::optional(BundleEncoding::decode(*parentWire, nowMs, BundleEncoding::MAX_BUNDLE_BYTES, true)) : std::nullopt;
    if (wires.empty() || (parent && (wires.size() < 2 || !BundleEncoding::canFragment(*parent))))
        return Admission::INVALID;
    std::optional<BundleIdentity> parentIdentity;
    if (parent) {
        parentIdentity = BundleIdentity::fromDecoded(*parent);
        if (entries.count(*parentIdentity))
            return Admission::DUPLICATE;
    }
    std::map<BundleIdentity, Entry> staged;
    std::vector<BundleIdentity> stagedIdentities;
    size_t total = 0;
    const uint64_t originalOffset = parent && parent->fragment ? parent->fragment->offset : 0;
    uint64_t nextOffset = originalOffset;
    std::optional<BundleDecodeResult> first;
    for (auto& wire : wires) {
        auto decoded = BundleEncoding::decode(wire, nowMs, BundleEncoding::MAX_BUNDLE_BYTES, true);
        if (decoded.status != BundleDecodeStatus::ACCEPTED || !decoded.fragment || decoded.fragment->offset != nextOffset)
            return Admission::INVALID;
        const auto reference = parent ? &*parent : first ? &*first : nullptr;
        if (reference) {
            const auto& original = reference->primary;
            const auto& current = decoded.primary;
            const auto& referenceWire = parentWire ? *parentWire : *staged.begin()->second.wire;
            const auto referenceLength = reference->fragment ? reference->fragment->totalAduLength : reference->payloadLength;
            if (current.source != original.source || current.destination != original.destination ||
                current.creationMs != original.creationMs || current.sequence != original.sequence ||
                current.lifetimeMs != original.lifetimeMs || current.reportTo != original.reportTo ||
                decoded.rawPrimaryFlags != (reference->rawPrimaryFlags | IS_FRAGMENT) ||
                decoded.rawPayloadFlags != reference->rawPayloadFlags ||
                decoded.fragment->totalAduLength != referenceLength ||
                !BundleEncoding::sameOpaqueBlocks(referenceWire, reference->opaqueBlocks, wire, decoded.opaqueBlocks, nextOffset != 0))
                return Admission::INVALID;
            if (parent) {
                const auto position = nextOffset - originalOffset;
                if (position > parent->payloadLength || decoded.payloadLength > parent->payloadLength - position ||
                    !std::equal(wire.begin() + decoded.payloadOffset, wire.begin() + decoded.payloadOffset + decoded.payloadLength,
                                parentWire->begin() + parent->payloadOffset + position))
                    return Admission::INVALID;
            }
        }
        else
            first = decoded;
        nextOffset += decoded.payloadLength;
        auto identity = BundleIdentity::fromDecoded(decoded);
        const auto existing = entries.find(identity);
        if (existing != entries.end()) {
            if (!parent || !existing->second.wire || *existing->second.wire != wire)
                return Admission::CONFLICT;
            continue;
        }
        if (wire.size() > maxBytes - total || !hasCapacity(total + wire.size(), stagedIdentities.size() + 1))
            return Admission::FULL;
        total += wire.size();
        staged.emplace(identity, Entry{decoded.expiryMs, std::move(wire)});
        stagedIdentities.push_back(std::move(identity));
    }
    if (nextOffset != (parent ? originalOffset + parent->payloadLength : first->fragment->totalAduLength))
        return Admission::INVALID;
    if (parentIdentity) {
        if (staged.size() >= maxTombstones - entries.size())
            return Admission::FULL;
        staged.emplace(*parentIdentity, Entry{parent->expiryMs, std::nullopt});
    }
    for (const auto& item : staged)
        includeExpiry(item.first, item.second.expiryMs);
    entries.merge(staged);
    recordCount += stagedIdentities.size();
    byteCount += total;
    identities = std::move(stagedIdentities);
    return Admission::ACCEPTED;
}

bool BundleStore::setConstraint(const BundleIdentity& identity, Constraint constraint, bool pending)
{
    auto it = entries.find(identity);
    if (it == entries.end() || !it->second.wire)
        return false;
    const auto mask = static_cast<uint8_t>(constraint);
    if (pending)
        it->second.constraints |= mask;
    else
        it->second.constraints &= ~mask;
    return true;
}

bool BundleStore::hasConstraint(const BundleIdentity& identity, Constraint constraint) const
{
    const auto it = entries.find(identity);
    return it != entries.end() && (it->second.constraints & static_cast<uint8_t>(constraint));
}

std::optional<std::vector<uint8_t>> BundleStore::release(const BundleIdentity& identity, uint64_t nowMs)
{
    return release(identity, nowMs, ReleaseDisposition::COMPLETED);
}

void BundleStore::Entry::retire(ReleaseDisposition reason)
{
    constraints = 0;
    wire.reset();
    previousNode = {};
    disposition = reason;
    if (originalExpiryMs) {
        expiryMs = *originalExpiryMs;
        originalExpiryMs.reset();
    }
}

std::optional<std::vector<uint8_t>> BundleStore::release(const BundleIdentity& identity, uint64_t nowMs, ReleaseDisposition disposition)
{
    expire(nowMs);
    auto existing = entries.find(identity);
    // RFC 9171 §§5.10–11. Only ordinary discard waits for pending work.
    // Deletion (including expiry) cancels every constraint unconditionally.
    if (existing == entries.end() || !existing->second.wire ||
        (disposition == ReleaseDisposition::COMPLETED && existing->second.constraints))
        return std::nullopt;
    byteCount -= existing->second.wire->size();
    recordCount--;
    auto result = std::move(existing->second.wire);
    // Retirement can replace the local residence limit with the longer BP lifetime.
    const auto oldExpiry = existing->second.expiryMs;
    existing->second.retire(disposition);
    if (existing->second.expiryMs != oldExpiry) {
        if (!expiries.empty()) {
            expiries.erase({oldExpiry, identity});
            expiries.emplace(existing->second.expiryMs, identity);
        }
        else if (earliestExpiryMs == oldExpiry) {
            earliestExpiryMs.reset();
            for (const auto& [id, entry] : entries)
                expiries.emplace(entry.expiryMs, id);
        }
    }
    return result;
}

size_t BundleStore::expire(uint64_t nowMs, std::vector<ExpiredReportSubject> *reportSubjects)
{
    const auto next = getNextExpiry();
    if (!next || nowMs < *next)
        return 0;

    size_t expiredRecords = 0;
    auto removeDue = [&](auto it) {
        auto& entry = it->second;
        if (entry.wire) {
            if (reportSubjects) {
                // This copy passed admission and remained valid through the preceding millisecond.
                auto decoded = BundleEncoding::decode(*entry.wire, entry.expiryMs - 1,
                                                      BundleEncoding::MAX_BUNDLE_BYTES, it->first.fragmentExtent.has_value());
                if (decoded.primary.requestDeletionReport) {
                    const auto reason = entry.originalExpiryMs ? std::optional(BundleStatusReason::TRAFFIC_PARED) : std::nullopt;
                    reportSubjects->push_back({std::move(decoded.primary), it->first.fragmentExtent, reason});
                }
            }
            byteCount -= entry.wire->size();
            recordCount--;
            expiredRecords++;
            if (entry.originalExpiryMs) {
                entry.retire(ReleaseDisposition::TRAFFIC_PARED);
                if (nowMs < entry.expiryMs) {
                    expiries.emplace(entry.expiryMs, it->first);
                    return;
                }
            }
        }
        entries.erase(it);
    };

    if (earliestExpiryMs) {
        earliestExpiryMs.reset();
        for (auto it = entries.begin(); it != entries.end();) {
            auto current = it++;
            if (current->second.expiryMs <= nowMs)
                removeDue(current);
            else
                expiries.emplace(current->second.expiryMs, current->first);
        }
    }
    else {
        std::vector<decltype(entries)::iterator> due;
        while (!expiries.empty() && expiries.begin()->first <= nowMs) {
            due.push_back(entries.find(expiries.begin()->second));
            expiries.erase(expiries.begin());
        }
        // A time jump can cross multiple deadlines. Emit reports in identity order.
        if (reportSubjects && due.size() > 1)
            std::sort(due.begin(), due.end(), [](auto a, auto b) { return a->first < b->first; });
        for (auto it : due)
            removeDue(it);
    }
    return expiredRecords;
}

std::optional<uint64_t> BundleStore::getNextExpiry() const
{
    if (!expiries.empty())
        return expiries.begin()->first;
    return earliestExpiryMs;
}

void BundleStore::clear()
{
    entries.clear();
    expiries.clear();
    earliestExpiryMs.reset();
    byteCount = recordCount = 0;
}

} // namespace inet::dtn

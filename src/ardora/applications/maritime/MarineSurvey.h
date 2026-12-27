// SPDX-License-Identifier: LGPL-3.0-or-later
#ifndef __ARDORA_MARINESURVEY_H
#define __ARDORA_MARINESURVEY_H

#include <set>
#include "ardora/applications/maritime/MarineObservationCodec.h"
#include "ardora/applications/observatoryfleet/Observation.h"

namespace inet::marineobservation {

// Keep the v1 envelope for the VDE bridges. Pack the first item's epoch
// and sequence into its 64-bit sequence field, even for one-item batches.
inline uint64_t surveySequence(const survey::Reading& r)
{
    return (uint64_t(r.epoch) << 32) | r.sequence;
}

inline uint32_t surveyAttempt(const survey::Bytes& wire)
{
    return survey::get(wire, MarineObservationCodec::HEADER_BYTES);
}

inline std::vector<survey::Reading> surveyItems(const survey::Bytes& wire)
{
    constexpr auto offset = MarineObservationCodec::HEADER_BYTES + 4;
    if (wire.size() <= offset || !surveyAttempt(wire))
        throw std::invalid_argument("Missing survey attempt");
    auto items = survey::unpack({wire.begin() + offset, wire.end()});
    const auto& first = items.front();
    if (first.source != survey::get(wire, 1) || surveySequence(first) != survey::get(wire, 5, 8) ||
        first.stampNs != survey::get(wire, 13, 8))
        throw std::invalid_argument("Survey header mismatch");
    std::set<survey::Identity> seen;
    for (const auto& r : items)
        if (!seen.insert(r.key()).second || r.stampNs < first.stampNs || r.domain != 1 || r.mapping != 1)
            throw std::invalid_argument("Duplicate survey item or unsupported time mapping");
    return items;
}

} // namespace inet::marineobservation
#endif

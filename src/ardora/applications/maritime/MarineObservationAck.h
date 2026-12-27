// SPDX-License-Identifier: LGPL-3.0-or-later

#ifndef __INET_MARINEOBSERVATIONACK_H
#define __INET_MARINEOBSERVATIONACK_H

#include "ardora/applications/maritime/MarineObservationCodec.h"
#include "inet/common/packet/chunk/BytesChunk.h"

namespace inet::marineobservation {

// Reuse the network-order source, sequence and generation time. Replace the
// observation version with a distinct type and omit length and payload.
inline std::vector<uint8_t> acknowledgment(const BytesChunk& record, bool survey = false)
{
    const auto& bytes = record.getBytes();
    ASSERT(bytes.size() >= MarineObservationCodec::HEADER_BYTES);
    if (survey) {
        // Echo the entire transaction so even a changed batch item fails
        // comparison. The reverse link pays for all bytes.
        auto result = bytes;
        result.front() = 0x82;
        return result;
    }
    std::vector<uint8_t> result(bytes.begin(), bytes.begin() + MarineObservationCodec::HEADER_BYTES - 2);
    result.front() = 0x81;
    return result;
}

} // namespace inet::marineobservation

#endif

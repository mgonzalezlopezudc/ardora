// SPDX-License-Identifier: LGPL-3.0-or-later

#ifndef __INET_JANUSINTERVALS_H
#define __INET_JANUSINTERVALS_H

#include <optional>

#include "ardora/linklayer/janus/JanusHeader_m.h"

namespace inet::janus {

// The optional application service uses Annex C index 2 (9 seconds).
inline constexpr uint64_t singleRepeatEncoding = (0x80ULL | 2) << 26;

struct JanusOccupiedInterval
{
    simtime_t begin;
    simtime_t end;
    int reductionDb = 0; // Local 013-00 policy for transmissions allowed during this interval.

    bool overlaps(simtime_t start, simtime_t finish) const { return begin < finish && start < end; }
};

/**
 * @ingroup maritime_janus
 *
 * Relates the encoded interval index to its duration and distinguishes repetition from reservation.
 */
struct JanusSchedule
{
    bool repeat;
    uint8_t index;
    simtime_t interval;

    // A repeat is relative to frame start, a reservation to frame end.
    std::optional<JanusOccupiedInterval> occupancy(simtime_t start, simtime_t end, simtime_t baseline) const
    {
        const auto origin = repeat ? start : end;
        if (interval > SimTime::getMaxTime() - origin)
            return std::nullopt;
        const auto limit = origin + interval;
        if (!repeat)
            return JanusOccupiedInterval{end, limit};
        if (baseline > SimTime::getMaxTime() - limit)
            return std::nullopt;
        return JanusOccupiedInterval{limit, limit + baseline};
    }
};

/**
 * @ingroup maritime_janus
 *
 * Return no value when the schedule flag is clear. Otherwise select the reservation or repetition
 * table using the encoded flag and index.
 */
INET_API std::optional<JanusSchedule> decodeJanusSchedule(const JanusHeader& header);

// Decode a v3 schedule only when explicitly permitted.
INET_API std::optional<JanusSchedule> decodeReceivedJanusSchedule(const JanusHeader& header, bool acceptLegacy);

} // namespace inet::janus

#endif

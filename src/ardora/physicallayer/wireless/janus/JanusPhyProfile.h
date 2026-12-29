// SPDX-License-Identifier: LGPL-3.0-or-later

#ifndef __INET_JANUSPHYPROFILE_H
#define __INET_JANUSPHYPROFILE_H

#include "inet/common/INETDefs.h"
#include "inet/common/Units.h"

namespace inet::janus {

inline constexpr int preambleChips = 32;
inline constexpr int encodedDataChips = 144;
inline constexpr int baselineChips = preambleChips + encodedDataChips;
inline constexpr int observationChips = 16;
inline constexpr int initialObservationChips = 2 * baselineChips;

// ANEP-87 A v2 §2.1.7. The multiplier does not change sensing or wake tones.
inline int checkedChipMultiplier(int64_t value)
{
    if (value <= 0 || value > INT_MAX || (value & (value - 1)))
        throw cRuntimeError("JANUS chipMultiplier must be a positive power of two within int range");
    return static_cast<int>(value);
}

/**
 * @ingroup maritime_janus
 *
 * Convert a chip count to elapsed time at the specified acoustic bandwidth.
 */
inline simtime_t janusChipDuration(units::values::Hz bandwidth, int chips)
{
    return SimTime(chips * 26.0 / bandwidth.get());
}

} // namespace inet::janus

#endif

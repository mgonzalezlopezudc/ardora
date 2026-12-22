// SPDX-License-Identifier: LGPL-3.0-or-later

#ifndef __INET_JANUSEXPERIMENT_H
#define __INET_JANUSEXPERIMENT_H

#include "ardora/linklayer/janus/JanusHeader_m.h"

namespace inet::janus::experiment {

// Private fixture identifiers. Each part uses a complete baseline with its own
// CRC and ordinary channel access. No JANUS user-class allocation is implied.
inline constexpr int userClass = 255;
inline constexpr int wake = 61;
inline constexpr int announcement = 62;
inline constexpr int cargo = 63;
// At 4160 Hz a fresh 2.2 s observation plus a 1.1 s baseline fits Annex B index 18 (3.36 s).
inline constexpr uint64_t reservation = 18ULL << 26;

inline bool isWakeMarker(const JanusHeader& header)
{
    return header.getClassUserId() == userClass && header.getApplicationType() == wake &&
           !header.getScheduleFlag() && header.getApplicationData() <= UINT16_MAX;
}

} // namespace inet::janus::experiment

#endif

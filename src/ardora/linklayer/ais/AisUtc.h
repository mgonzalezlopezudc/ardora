// SPDX-License-Identifier: LGPL-3.0-or-later

#ifndef __INET_AISUTC_H
#define __INET_AISUTC_H

#include <cmath>
#include <ctime>
#include <limits>

#include "inet/common/INETDefs.h"

namespace inet::ais {

// Use the same UTC minute in the communication state and the base report.
inline std::tm aisUtc(double seconds)
{
    // Converting time_t::max() to double may round up to the first invalid value.
    const auto limit = std::ldexp(1.0, std::numeric_limits<std::time_t>::digits);
    if (!std::isfinite(seconds) || seconds < std::numeric_limits<std::time_t>::lowest() || seconds >= limit)
        throw cRuntimeError("AIS utcEpoch plus simulation time is outside the time_t range");
    const auto time = std::time_t(std::floor(seconds));
    const auto utc = std::gmtime(&time);
    if (!utc || utc->tm_year < -1900 || utc->tm_year > 16383 - 1900)
        throw cRuntimeError("AIS utcEpoch plus simulation time is outside the 14-bit UTC year range");
    return *utc;
}

} // namespace inet::ais

#endif

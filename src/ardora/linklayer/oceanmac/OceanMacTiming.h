// SPDX-License-Identifier: LGPL-3.0-or-later
#ifndef __ARDORA_OCEANMACTIMING_H
#define __ARDORA_OCEANMACTIMING_H

#include <algorithm>
#include <cstdint>
#include <limits>
#include <optional>
#include <stdexcept>
#include <vector>

namespace inet::oceanmac {

// Integer simulation ticks and half-open intervals avoid rounding a reservation
// into a protected reception window. All values use one common time scale.
using Tick = int64_t;
struct Interval { Tick begin; Tick end; };
struct ProtectedWindow { Interval arrival; Tick propagation; };

inline Tick checked(__int128 value)
{
    if (value < std::numeric_limits<Tick>::min() || value > std::numeric_limits<Tick>::max())
        throw std::overflow_error("ocean MAC time overflow");
    return static_cast<Tick>(value);
}

// The candidate frame must arrive completely inside the destination listen
// window. Each protected window belongs to a neighbor and is expressed on
// that neighbor's timeline. Touching endpoints do not overlap. This is the
// admissibility calculation, not R-MAC's randomized choice or its whole MAC.
inline std::optional<Tick> firstAdmissible(Tick notBefore, Tick duration,
                                          Interval destinationListen, Tick destinationPropagation,
                                          const std::vector<ProtectedWindow>& protectedWindows)
{
    if (duration <= 0 || destinationPropagation < 0 || destinationListen.begin >= destinationListen.end)
        throw std::invalid_argument("invalid ocean MAC timing input");
    const auto earliest = std::max<__int128>(notBefore, (__int128)destinationListen.begin - destinationPropagation);
    const auto latest = (__int128)destinationListen.end - destinationPropagation - duration;
    if (earliest > latest)
        return std::nullopt;
    // A transmission starting at t overlaps [a,b) after propagation p iff
    // a-p-duration < t < b-p. Ticks are integral, so both bounds below are inclusive.
    std::vector<std::pair<__int128, __int128>> blocked;
    for (const auto& w : protectedWindows) {
        if (w.propagation < 0 || w.arrival.begin >= w.arrival.end)
            throw std::invalid_argument("invalid protected window");
        blocked.emplace_back((__int128)w.arrival.begin - w.propagation - duration + 1,
                             (__int128)w.arrival.end - w.propagation - 1);
    }
    std::sort(blocked.begin(), blocked.end());
    auto t = earliest;
    for (const auto& [begin, end] : blocked) {
        if (t < begin)
            break;
        if (t <= end)
            t = end + 1;
        if (t > latest)
            return std::nullopt;
    }
    return checked(t);
}

// UWAN-MAC predicts the arrival of the next transmission from the last
// reception and the advertised interval, without estimating propagation.
inline Tick nextReception(Tick lastReception, Tick advertisedPeriod)
{
    if (advertisedPeriod <= 0)
        throw std::invalid_argument("period must be positive");
    return checked((__int128)lastReception + advertisedPeriod);
}

} // namespace inet::oceanmac
#endif

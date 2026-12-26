// SPDX-License-Identifier: LGPL-3.0-or-later

#ifndef __INET_VDESSLOTCLOCK_H
#define __INET_VDESSLOTCLOCK_H

#include <cmath>
#include <optional>
#include <utility>

#include "inet/common/INETDefs.h"

namespace inet::vdes {

/**
 * @ingroup maritime_vdes
 *
 * Maps the common UTC slot grid to the simulation clock. The configured epoch
 * is the integer number of POSIX seconds at simulation time zero.
 */
class VdesSlotClock
{
  private:
    int64_t epochSeconds;

    static std::pair<int64_t, int64_t> splitSlot(int64_t slot)
    {
        // M.2092-2 A3-4.3.4. One slot is exactly 2/75 seconds.
        const auto remainder = (slot % 75 + 75) % 75;
        const auto scale = SimTime::getScale();
        const auto ticks = 2 * remainder * (scale / 75) +
                           (2 * remainder * (scale % 75) + 37) / 75;
        return {2 * (slot / 75 - (slot % 75 < 0)), ticks};
    }

  public:
    static constexpr int SLOTS_PER_MINUTE = 2250;

    explicit VdesSlotClock(int64_t epochSeconds = 0) : epochSeconds(epochSeconds) {}

    /**
     * Round the absolute slot boundary to a simulation tick without accumulating rounding error
     * over successive slots.
     */
    simtime_t atSlot(int64_t slot) const
    {
        const auto [seconds, ticks] = splitSlot(slot);
        return SimTime(seconds - epochSeconds, SIMTIME_S) + SimTime::fromRaw(ticks);
    }

    /** Return a timer boundary only if it lies in the nonnegative simulation time range. */
    std::optional<simtime_t> timerAtSlot(int64_t slot) const
    {
        auto [seconds, ticks] = splitSlot(slot);
        // A 75-slot group spans two seconds. Normalize before checking both
        // ends of the clock range, including the last fractional second.
        const auto scale = SimTime::getScale();
        seconds += ticks / scale;
        ticks %= scale;
        if (seconds < epochSeconds)
            return std::nullopt;
        const auto elapsed = uint64_t(seconds) - uint64_t(epochSeconds);
        if (elapsed > uint64_t((INT64_MAX - ticks) / scale))
            return std::nullopt;
        return SimTime::fromRaw(elapsed * scale + ticks);
    }

    /**
     * Find the slot containing time. An instant exactly on a rounded boundary belongs to the new
     * slot.
     */
    int64_t slotAt(simtime_t time) const
    {
        const auto elapsedSeconds = time.inUnit(SIMTIME_S);
        const auto seconds = epochSeconds + elapsedSeconds;
        const auto fraction = time - SimTime(elapsedSeconds, SIMTIME_S);
        auto slot = (seconds / 2) * 75 + static_cast<int64_t>(std::floor((seconds % 2 + fraction.dbl()) * 37.5));
        if (atSlot(slot + 1) <= time)
            ++slot;
        else if (atSlot(slot) > time)
            --slot;
        return slot;
    }
};

} // namespace inet::vdes

#endif

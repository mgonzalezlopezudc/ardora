// SPDX-License-Identifier: LGPL-3.0-or-later

#ifndef __INET_JANUSACCESS_H
#define __INET_JANUSACCESS_H

#include "inet/common/INETDefs.h"

namespace inet::janus {

inline constexpr int contentionLimit = 8;

/**
 * @ingroup maritime_janus
 *
 * Return the access probability for a contention count starting at one and strictly below
 * contentionLimit.
 */
inline double janusAccessProbability(int contentionCount)
{
    ASSERT(contentionCount >= 1 && contentionCount < contentionLimit);
    return contentionCount <= 4 ? 1 / (1 + std::ldexp(1.0, contentionCount - 2)) : 0.2;
}

/**
 * @ingroup maritime_janus
 *
 * Count a busy slot only once, even when several observation windows
 * detect energy. The MAC owns the radio, timers and random stream.
 */
class JanusContention
{
  public:
    enum Decision { WAIT, DRAW, GIVE_UP };

  private:
    int count = 1;
    int windows = 0;
    bool slotBusy = false;

  public:
    Decision observe(bool busy, int windowsPerSlot)
    {
        if (busy && !slotBusy) {
            slotBusy = true;
            if (++count == contentionLimit)
                return GIVE_UP;
        }
        if (++windows < windowsPerSlot)
            return WAIT;
        const auto decision = slotBusy ? WAIT : DRAW;
        windows = 0;
        slotBusy = false;
        return decision;
    }

    double probability() const { return janusAccessProbability(count); }
};

} // namespace inet::janus

#endif

// SPDX-License-Identifier: LGPL-3.0-or-later

#include "ardora/linklayer/janus/JanusIntervals.h"

namespace inet::janus {

std::optional<JanusSchedule> decodeJanusSchedule(const JanusHeader& header)
{
    if (header.getVersion() != janusPacketVersion || !header.getScheduleFlag())
        return std::nullopt;
    const auto bits = header.getApplicationData() >> 26;
    const uint8_t index = bits & 0x7f;
    // ANEP-87 Edition A Version 2, Annexes C and B. Use exact integer units.
    if (bits & 0x80) {
        constexpr int seconds[] = {3, 180, 10800, 648000};
        const int duration = seconds[index / 32] * (1 + index % 32);
        if (duration > SimTime::getMaxTime().inUnit(SIMTIME_S))
            return std::nullopt;
        return JanusSchedule{true, index, SimTime(duration, SIMTIME_S)};
    }
    const int milliseconds = 160 * (((16 + index % 16) << (index / 16)) - 14);
    if (SimTime::getScaleExp() > SIMTIME_MS) {
        if (milliseconds % (1000 / SimTime::getScale()) != 0)
            return std::nullopt;
    }
    else if (milliseconds > SimTime::getMaxTime().inUnit(SIMTIME_MS))
        return std::nullopt;
    return JanusSchedule{false, index, SimTime(milliseconds, SIMTIME_MS)};
}

} // namespace inet::janus

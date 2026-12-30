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

std::optional<JanusSchedule> decodeReceivedJanusSchedule(const JanusHeader& header, bool acceptLegacy)
{
    if (!acceptLegacy || header.getVersion() != 3)
        return decodeJanusSchedule(header);
    if (!header.getScheduleFlag())
        return std::nullopt;
    // Annex E restarts the geometric progression at each tabulated anchor.
    const auto selector = header.getApplicationData() >> 26;
    const bool repeat = selector & 128;
    const uint8_t index = selector & 127;
    long double seconds = repeat ? 0.033211L : 0.0033211L;
    for (int i = 1; i <= index; ++i) {
        if (repeat) {
            switch (i) {
                case 21: seconds = 1; break;
                case 35: seconds = 10; break;
                case 46: seconds = 60; break;
                case 71: seconds = 3600; break;
                case 91: seconds = 86400; break;
                case 127: seconds = 31557600; break;
                default: seconds *= 1.176769793407883L;
            }
        }
        else {
            switch (i) {
                case 60: seconds = 1; break;
                case 84: seconds = 10; break;
                case 103: seconds = 60; break;
                case 127: seconds = 600; break;
                default: seconds *= 1.1L;
            }
        }
    }
    const auto ticks = std::round(seconds * SimTime::getScale());
    if (ticks <= 0 || ticks > SimTime::getMaxTime().raw())
        return std::nullopt;
    return JanusSchedule{repeat, index, SimTime::fromRaw(int64_t(ticks))};
}

} // namespace inet::janus

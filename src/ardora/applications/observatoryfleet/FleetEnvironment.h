// SPDX-License-Identifier: LGPL-3.0-or-later
#pragma once
#include <cmath>
#include <cstdint>

namespace inet::fleet
{
constexpr int DAY = 86400;
// Indexed environmental draws preserve matching across policies even after a skipped task.
inline double draw(int trial, int domain, int item, int tick)
{
    uint64_t x = uint64_t(trial) * 0x9e3779b97f4a7c15ULL + uint64_t(domain) * 0xbf58476d1ce4e5b9ULL +
                 (uint64_t(item) << 32) + uint32_t(tick);
    x = (x ^ (x >> 30)) * 0xbf58476d1ce4e5b9ULL;
    x = (x ^ (x >> 27)) * 0x94d049bb133111ebULL;
    return double((x ^ (x >> 31)) >> 11) / 9007199254740992.0;
}

inline int eventStart(int trial, int day) { return day * DAY + 7200 + int(64800 * draw(trial, 1, 0, day)); }

inline double field(int trial, int site, int t)
{
    int elapsed = t - eventStart(trial, t / DAY) - (site % 4) * 300;
    return elapsed >= 0 && elapsed < 3600 ? 16 : 12;
}

// Preserve the original four-sector assumptions only in this adapter.
struct LegacyBatch {
    static double failure(double seconds) { return .08 + .06 * std::sin(seconds * 2 * M_PI / 44700); }
    static double transmitJ() { return .5 * 41 * 8 / 8000; }
    static double service(int count) { return 2 * count + .1; }
};
} // namespace inet::fleet

// SPDX-License-Identifier: LGPL-3.0-or-later
#pragma once
#include "Backhaul.h"
#include <algorithm>
#include <array>

namespace obvi {
struct Shore {
    std::array<int,2048> latest, high;
    std::array<int,32> last;
    int hits = 0, alerts = 0, matched = -1;
    Shore() {
        latest.fill(-100);
        high.fill(-100);
        last.fill(-100);
    }
    bool fresh(int i, int end) const { return end-latest[i] <= 12; }
    void receive(Bundle b, int t, int horizon, int onset, int sector) {
        int i = b.site, s = i/64, end = t+1;
        if (b.tick > t || t-b.tick >= 9)
            throw std::invalid_argument("invalid receipt age");
        latest[i] = std::max(latest[i],b.tick);
        if (!b.hot || b.tick <= high[i])
            return;
        high[i] = b.tick;
        if (end >= horizon || end-b.tick > 2 || end-last[s] < 6)
            return;
        // Ground truth is consulted only after the alarm decision.
        for (int j = s*64; j < s*64+64; ++j) {
            if (j == i || std::abs(j%8-i%8) > 1 || std::abs(j/8-i/8) > 1 || end-high[j] > 2)
                continue;
            last[s] = end;
            ++alerts;
            auto inPatch = [&](int k) {
                int phase = high[k]-onset;
                return phase >= 0 && phase < 3 && k%8 >= 1+phase && k%8 <= 4+phase &&
                       k/8%8 >= 2 && k/8%8 <= 5;
            };
            if (s == sector && matched != onset && end > onset && end <= onset+12 &&
                (inPatch(i) || inPatch(j))) {
                matched = onset;
                ++hits;
            }
            return;
        }
    }
};
} // namespace obvi

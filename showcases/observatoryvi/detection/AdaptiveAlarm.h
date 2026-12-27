// SPDX-License-Identifier: LGPL-3.0-or-later
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <stdexcept>

namespace obvi {

struct Flags {
    bool seasonal, spatial;
};

// A tick is 20 minutes. Only measurements already received at shore enter
// the baseline. A common shift is estimated once per sector per arrival tick.
class AdaptiveAlarm {
    struct Site {
        int sample = -1;
        double level = 0, residual = 0;
    };
    std::array<Site, 2048> sites{};
    std::array<double, 32> common{};
    int lastArrival = -1;

    void advance(int arrival) {
        for (int sector = 0; sector < 32; ++sector) {
            std::array<double, 64> values;
            int n = 0;
            for (int i = sector*64; i < sector*64+64; ++i) {
                const auto& site = sites[i];
                if (site.sample >= 0 && arrival-site.sample <= 12)
                    values[n++] = site.residual;
            }
            common[sector] = 0;
            if (n >= 16) {
                auto mid = values.begin()+n/2;
                std::nth_element(values.begin(), mid, values.begin()+n);
                common[sector] = n%2 ? *mid : (*mid + *std::max_element(values.begin(), mid))/2;
            }
        }
        lastArrival = arrival;
    }

  public:
    Flags receive(int arrival, int site, int sample, double temperature) {
        if (arrival < lastArrival || site < 0 || site >= 2048 || sample < 0 ||
            sample > arrival || arrival-sample >= 9 || !std::isfinite(temperature))
            throw std::invalid_argument("invalid temperature receipt");
        if (arrival != lastArrival)
            advance(arrival);
        auto& state = sites[site];
        if (sample <= state.sample)
            return {false, false};
        if (state.sample < 0 || sample-state.sample > 3*72) {
            state = {sample, temperature, 0};
            return {false, false};
        }
        double delta = temperature-state.level;
        Flags result{delta >= 1., delta-common[site/64] >= 1.};
        // Clip the update so a transient spike cannot reset the local level.
        double weight = -std::expm1(-(sample-state.sample)/72.);
        state.level += weight*std::clamp(delta, -0.5, 0.5);
        state.sample = sample;
        state.residual = delta;
        return result;
    }
};
}

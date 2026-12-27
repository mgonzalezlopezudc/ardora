// SPDX-License-Identifier: LGPL-3.0-or-later
#pragma once
#include "ardora/applications/observatoryvi/Power.h"
#include <array>

namespace obvii {
struct Trend {
    int sample = -1;
    double level = 0;
    double observe(int tick, double value) {
        if (sample >= tick)
            return 0;
        if (sample < 0 || tick-sample > 216)
            level = value;
        double delta = value-level;
        level -= std::expm1(-(tick-sample)/72.)*std::clamp(delta,-.5,.5);
        sample = tick;
        return delta;
    }
};

enum State { Dormant, Normal, Suspicious, Confirming, Active, Recovery };
struct Sentinel {
    Trend trend;
    State state = Normal;
    int until = -1;
    double anomaly = 0;

    // A sentinel is cheap and less precise than a full observation.
    bool inspect(int tick, double reading, bool conserve) {
        anomaly = trend.observe(tick, reading);
        if (anomaly >= 1.2) {
            state = (state == Active || state == Confirming) ? Active : Suspicious;
            until = tick+2;
        }
        else if (state >= Suspicious && state != Recovery && tick >= until && anomaly < .6) {
            state = Recovery;
            until = tick+3;
        }
        else if (tick >= until)
            state = conserve ? Dormant : Normal;
        return state == Suspicious || state == Active || state == Confirming;
    }
    void confirm(int tick, double reading) {
        if (reading-trend.level >= 1.) {
            state = state == Suspicious ? Confirming : Active;
            until = tick+2;
        }
        else {
            state = Recovery;
            until = tick+3;
        }
    }
};

enum Schedule { Fixed, Reactive, Forecast, Horizon, Neutral, Reserve };
inline obvi::Duty plan(const obvi::Battery& cell, double watts, Schedule mode) {
    if (!cell.running || mode == Fixed || mode == Forecast)
        return obvi::chooseDuty(cell,watts,mode != Fixed);
    double usable = cell.joules-cell.cutoff;
    if (mode == Reactive)
        return usable < 6 ? obvi::Duty{18,4e-6} : obvi::Duty{6,24e-6};
    // Recede one slot at a time. Assume the current input persists.
    double floor = mode == Reserve ? 4 : 0;
    for (int period : {6,9,18,36}) {
        double demand = 4e-6 + (.0025 + obvi::transmitReserveJ)/(1200*period);
        double loss = demand-.82*watts;
        if (loss <= 0 || (mode != Neutral && usable-14*86400*loss >= floor))
            return {period,4e-6};
    }
    return {0,1e-6};
}

struct Window {
    std::array<double,9> data{};
    int n = 0;
    double last = 0, sum = 0, mean = 0, page = 0, low = 0;
    Trend trend;
    std::array<bool,7> classify(int t, double x) {
        auto sorted = data;
        std::sort(sorted.begin(),sorted.end());
        double median = sorted[4];
        for (auto& r : sorted)
            r = std::abs(r-median);
        std::sort(sorted.begin(),sorted.end());
        double mad = sorted[4], residual = trend.observe(t,x);
        sum = std::max(0.,sum+residual-.25);
        mean += (x-mean)/(n+1);
        page += x-mean-.1;
        low = std::min(low,page);
        bool jump = page-low >= 2;
        std::array<bool,7> result{residual>=1,x-median>=1,x-median>=std::max(.5,4*mad),
                                  sum>=1.5,jump,x-last>=1,residual>=std::max(.8,3*mad)};
        if (result[3]) sum = 0;
        if (jump) low = page;
        if (n < 9) result.fill(false);
        data[n++%9] = x;
        last = x;
        return result;
    }
};
}

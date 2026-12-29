// SPDX-License-Identifier: LGPL-3.0-or-later

#ifndef __ARDORA_MARINEWAITINGPOLICY_H
#define __ARDORA_MARINEWAITINGPOLICY_H

#include <algorithm>
#include <cmath>
#include <string>

#include "ardora/applications/maritimevde/MarineBearerReadiness.h"

namespace inet::marineobservation {

// No module, contact schedule or predicted reopening time reaches this rule.
// Only a currently ready bearer can be scored, even if a future opening is
// already scheduled in the simulator.
struct WaitingPolicy
{
    using Ready = maritimevde::MarineBearerReadiness;

    struct Observation {
        simtime_t now;
        simtime_t queueAge;
        simtime_t deadline;
        std::optional<simtime_t> lastCoast;
        int64_t remainingMilliJoules;
        uint8_t readyMask;
    };

    struct Choice {
        std::optional<BearerId> bearer;
        const char *reason;
        int64_t costMilliJoules = 0;
        std::optional<simtime_t> review = std::nullopt;
    };

    std::string mode;
    simtime_t waitLimit, shortWait, memoryInterval;
    std::vector<BearerEstimate> estimates;
    int64_t coastCost = 0;

    static int64_t cost(const BearerEstimate& estimate)
    {
        const double value = 1000 * estimate.energy;
        if (!std::isfinite(value) || value < 1 || value > INT32_MAX || std::abs(value - std::round(value)) > 1e-8)
            throw cRuntimeError("Survey attempt costs must be positive whole millijoules");
        return std::llround(value);
    }

    Choice choose(const Observation& input, simtime_t interval) const
    {
        if (!input.readyMask)
            return {std::nullopt, "unavailable"};
        const bool conserve = mode == "adaptive" && input.remainingMilliJoules < 2 * coastCost;
        auto candidates = estimates;
        bool affordable = false;
        for (auto& item : candidates) {
            uint8_t flag = item.id == BearerId::TER ? Ready::TER_READY :
                           item.id == BearerId::SAT ? Ready::SAT_READY : Ready::DTN_READY;
            item.ready = (input.readyMask & flag) && cost(item) <= input.remainingMilliJoules;
            affordable |= item.ready;
        }
        if (!affordable) {
            // A cheaper service can become ready. Do not retry at this same instant.
            return {std::nullopt, "reserve", 0, input.remainingMilliJoules ? input.now + interval : input.deadline};
        }
        const auto metric = conserve ? UtilityMetric::ENERGY : UtilityMetric::DELAY;
        auto selected = selectBearer(candidates, input.now, input.deadline, metric, 1e-9, 0, std::nullopt);
        if (!selected)
            return {std::nullopt, "deadline", 0, input.now + interval};
        const auto& item = *std::find_if(candidates.begin(), candidates.end(),
                                         [&](const auto& candidate) { return candidate.id == *selected; });
        if (!conserve && (mode == "bounded" || mode == "adaptive") && *selected != BearerId::TER) {
            const bool recent = input.lastCoast && input.now - *input.lastCoast <= memoryInterval;
            const auto limit = mode == "bounded" || recent ? waitLimit : shortWait;
            auto review = input.now + std::min(interval, limit - input.queueAge);
            if (limit > input.queueAge && review + item.delay < input.deadline) {
                const char *reason = mode == "bounded" ? "bounded" : recent ? "recent" : "probe";
                return {std::nullopt, reason, 0, review};
            }
        }
        return {selected, conserve ? "energy" : "delay", cost(item)};
    }
};

} // namespace inet::marineobservation

#endif

// SPDX-License-Identifier: LGPL-3.0-or-later
#pragma once
#include "Channel.h"
#include "Fleet.h"
#include "Sensing.h"
#include <utility>

namespace obv {
// Reserve headroom for the slowest rate and longest guard within the route radius.
constexpr double reserve = .003;
inline void route(std::vector<Link>& links, const Fleet& fleet, Report r, double charge, bool adaptive) {
    if (charge < reserve)
        return;
    double x = east(r.site), y = north(r.site);
    using Bid = std::pair<double,int>;
    Bid first{1e9,-1}, second = first;
    for (int j = 0; j < 16; ++j) {
        const auto& v = fleet.contacts[0][j];
        if (!v.available || (!adaptive && j != r.site/64) || v.energy <= 0)
            continue;
        double d = std::hypot(x-v.x,y-v.y);
        if (d > 550)
            continue;
        Bid bid{d + 100 * (1 - v.energy / 1e7),j};
        if (bid < first) {
            second = first;
            first = bid;
        }
        else if (bid < second)
            second = bid;
    }
    for (int j : {first.second, second.second}) {
        if (j < 0)
            break;
        const auto& v = fleet.contacts[j == first.second ? 0 : 1][j];
        links.push_back({r.site,j,x,y,v.x,v.y,v.vx,v.vy,j == first.second ? 0. : 120.});
        if (!adaptive || !r.hot || charge < 2 * reserve)
            break;
    }
}

struct Service {
    long attempts = 0, duplicates = 0, receipts = 0, retries = 0, secondary = 0;
    double spent = 0, latency = 0;
    // The shore acknowledgement closes custody at the end of the service window.
    template<class Receive>
    void finish(const std::vector<Link>& links, const std::vector<Outcome>& outcomes,
                std::array<Sensor,sites>& sensors, bool outage, int tick, Receive receive) {
        if (links.size() != outcomes.size())
            throw std::logic_error("incomplete acoustic outcomes");
        for (size_t j = 0; j < links.size();) {
            int i = links[j].site;
            auto& sensor = sensors.at(i);
            auto report = sensor.queue.at(0);
            retries += tick > report.tick;
            double first = 1200;
            do {
                const auto& result = outcomes[j];
                if (!(result.joules > 0 && result.joules <= reserve && result.delay >= 0 && result.delay < 1200))
                    throw std::logic_error("service bound");
                sensor.energy -= result.joules;
                spent += result.joules;
                attempts++;
                secondary += links[j].vehicle != i / 64;
                if (!outage && result.delivered) {
                    duplicates += first < 1200;
                    first = std::min(first,result.delay);
                }
                ++j;
            } while (j < links.size() && links[j].site == i);
            if (first < 1200) {
                ++receipts;
                latency += (tick-report.tick)*1200 + first;
                receive(report);
                sensor.queue.pop_front();
            }
        }
    }
};
} // namespace obv

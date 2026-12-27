// SPDX-License-Identifier: LGPL-3.0-or-later
#include "AdaptiveAlarm.h"
#include "ardora/applications/observatoryvi/Environment.h"
#include <cstdio>
#include <fstream>
#include <iostream>
#include <vector>

int main(int argc, char **argv) {
    if (argc != 2)
        return 2;
    int seed = std::stoi(argv[1]);
    // Reconstruct the original measurement at acquisition, even after
    // delayed or out-of-order delivery. No undelivered value enters the alarm.
    std::vector<obvi::Environment> history(9, obvi::Environment(seed));
    obvi::AdaptiveAlarm alarm;
    std::ofstream fixed, seasonal, spatial;
    for (auto out : {&fixed, &seasonal, &spatial})
        out->exceptions(std::ios::badbit | std::ios::failbit);
    fixed.open("fixed/high.csv");
    seasonal.open("seasonal/high.csv");
    spatial.open("spatial/high.csv");
    int tick = -1, arrival, site, sample;
    long count = 0;
    while (true) {
        int fields = std::scanf("%d,%d,%d", &arrival, &site, &sample);
        if (fields == EOF && std::feof(stdin))
            break;
        if (fields != 3 || arrival < tick || arrival >= 365*72 || sample < 0 ||
            sample > arrival || arrival-sample >= 9)
            return 1;
        while (tick < arrival) {
            ++tick;
            history[tick%9].step(tick);
        }
        double value = history[sample%9].temperature(site);
        auto flags = alarm.receive(arrival, site, sample, value);
        auto record = [&](std::ostream& out) {
            out << arrival << ',' << site << ',' << sample << '\n';
        };
        if (value >= 17)
            record(fixed);
        if (flags.seasonal)
            record(seasonal);
        if (flags.spatial)
            record(spatial);
        ++count;
    }
    fixed.close();
    seasonal.close();
    spatial.close();
    std::cout << count << '\n';
}

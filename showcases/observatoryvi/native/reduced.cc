// SPDX-License-Identifier: LGPL-3.0-or-later
// Matched offered readings for the Observatory V independent window service.
#include "ardora/applications/observatoryv/Channel.h"
#include <algorithm>
#include <iostream>
#include <vector>

int main() {
    for (int mac = 0; mac < 3; ++mac) {
        int delivered = 0;
        double maxDelay = 0;
        for (int round = 0; round < 3; ++round) {
            double a = 1.0 + 8.0 * round, b = 1.35 + 8.0 * round;
            std::vector<obv::Link> links{{2,1,-38,0,0,0,0,0,a},{3,1,38,0,0,0,0,0,b}};
            auto outcome = obv::transmit(links, mac, 0, round);
            for (size_t i = 0; i < outcome.size(); ++i) {
                delivered += outcome[i].delivered;
                if (outcome[i].delivered) maxDelay = std::max(maxDelay, outcome[i].delay - links[i].offset);
            }
        }
        std::cout << mac << ',' << delivered << ',' << maxDelay << '\n';
    }
}

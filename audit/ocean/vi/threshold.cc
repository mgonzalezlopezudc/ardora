// SPDX-License-Identifier: LGPL-3.0-or-later
// Post-study diagnostic. Count possible witnesses before sampling, power or transport losses.
#include "ardora/applications/observatoryvi/Environment.h"
#include <iostream>

int main() {
    std::cout << "seed,day,patchHigh,backgroundHigh,background17to18\n";
    for (int seed = 900; seed <= 907; ++seed) {
        obvi::Environment e(seed);
        for (int day = 0; day < 365; ++day) {
            int inside = 0, outside = 0, quiet = 0;
            for (int t = 72*day; t < 72*(day+1); ++t) {
                e.step(t);
                for (int i = 0; i < 2048; ++i) {
                    double value = e.temperature(i);
                    if (value >= 17) {
                        if (e.affected(i))
                            ++inside;
                        else {
                            ++outside;
                            // Background maximum without a spike is below 18 C.
                            // The minimum non-spike background can fall below 13 C.
                            if (value < 18)
                                ++quiet;
                        }
                    }
                }
            }
            std::cout << seed << ',' << day << ',' << inside << ',' << outside << ',' << quiet << '\n';
        }
    }
}

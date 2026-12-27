// SPDX-License-Identifier: LGPL-3.0-or-later
#include "ardora/linklayer/oceanmac/OceanMacTiming.h"
#include <iostream>
#include <stdexcept>
using namespace inet::oceanmac;

static void require(bool condition) { if (!condition) throw std::runtime_error("timing test failed"); }
int main()
{
    // Receiver's [10,30) listen interval, 2 ticks of propagation.
    require(firstAdmissible(0, 4, {10, 30}, 2, {}).value() == 8);
    require(firstAdmissible(0, 4, {10, 30}, 2, {{{13, 16}, 3}}).value() == 13);
    // An arrival ending exactly as a protected interval starts is admissible.
    require(firstAdmissible(8, 4, {10, 30}, 2, {{{15, 20}, 3}}).value() == 8);
    require(!firstAdmissible(0, 4, {10, 12}, 2, {}));
    require(!firstAdmissible(0, 4, {10, 30}, 2, {{{0, 100}, 0}}));
    require(nextReception(125, 1000) == 1125);
    bool rejected = false;
    try { nextReception(0, 0); } catch (const std::invalid_argument&) { rejected = true; }
    require(rejected);
    rejected = false;
    try { nextReception(INT64_MAX, 1); } catch (const std::overflow_error&) { rejected = true; }
    require(rejected);
    // Exhaustive comparison to a direct overlap oracle on small integer timelines.
    for (Tick a = 0; a != 7; ++a)
        for (Tick b = a + 1; b != 9; ++b)
            for (Tick p = 0; p != 4; ++p)
                for (Tick d = 1; d != 5; ++d) {
                    std::optional<Tick> expected;
                    for (Tick t = 0; t + d <= 8; ++t)
                        if (!(t + p < b && a < t + p + d)) { expected = t; break; }
                    require(firstAdmissible(0, d, {0, 8}, 0, {{{a,b},p}}) == expected);
                }
    std::cout << "ocean MAC timing checks passed\n";
}

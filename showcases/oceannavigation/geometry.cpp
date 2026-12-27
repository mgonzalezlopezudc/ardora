// SPDX-License-Identifier: LGPL-3.0-or-later
#include "ardora/applications/oceannavigation/Array.h"
#include "ardora/applications/oceannavigation/PositionReport.h"

#include <iostream>
#include <stdexcept>

using namespace inet::navigation;

void require(bool ok, const char *what)
{
    if (!ok)
        throw std::runtime_error(what);
}

int main()
{
    Point known{3, 4, 12};
    auto fix = solve({{{0, 0, 0}, 13, .01}, {{6, 0, 0}, 13, .01}, {{0, 8, 0}, 13, .01}}, 12, .02);
    require(fix.valid && distance(fix.position, known) < 1e-10 && fix.sigma.x > 0, "LBL");
    auto line = solve({{{0, 0, 0}, 13, 0}, {{6, 0, 0}, 13, 0}, {{3, 0, 0}, std::sqrt(160.), 0}}, 12, 0);
    require(!line.valid, "collinear anchors");
    for (bool phase : {false, true}) {
        Array array{phase ? .03 : 2, Array::tau / 4, 12000, 1500};
        auto observation = array.observe(known, .25);
        auto dt = -4 * array.baseline / (13 * 1500);
        require(std::abs(observation.arrival[1] - .25 - dt) < 1e-14, "rotated arrival");
        if (phase)
            require(std::abs(observation.phase[1] - Array::tau * 12000 * dt) < 1e-10, "phase");
        Point unit;
        require(array.direction(observation, phase, 1, unit) && distance(unit * 13, known) < 1e-8, "bearing");
        require(!array.direction(observation, phase, 0, unit), "mirror ambiguity");
        array.baseline = phase ? .0625 : 0;
        require(!array.direction(observation, phase, 1, unit), "ambiguous baseline");
    }
    Navigator nav;
    require(nav.correct(1, .5, 1, fix), "delayed");
    require(!nav.correct(2, 1, 1, fix) && !nav.correct(2, .4, 2, fix), "repeated or out of order");
    require(!nav.correct(7, 1.99, 2, fix) && !nav.correct(7, 7.1, 2, fix), "late or future");
    require(nav.clearance(1.5, known, 3, 1) == "clear", "capture");
    require(nav.clearance(1.50001, known, 3, 1) == "age", "age");
    require(nav.clearance(1, known, 3, 1, .2) == "alignment", "heading");
    require(!nav.correct(2, 1.5, 2, line) && nav.clearance(2, known, 3, 1) == "geometry", "revoke");
    PositionReport r{512, 12, .5, known, {.1, .1, .1}}, decoded{};
    auto bytes = r.encode();
    require(bytes.size() == 73 && bytes[7] == 2 && bytes[8] == 0 && bytes[16] == 12, "big endian");
    require(decoded.decode(bytes) && decoded.encode() == bytes, "report");
    bytes.pop_back();
    require(!decoded.decode(bytes), "truncated");
    std::cout << "LBL SBL USBL motion provenance passed\n";
}

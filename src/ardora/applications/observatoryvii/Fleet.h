// SPDX-License-Identifier: LGPL-3.0-or-later
#pragma once
#include "ardora/applications/observatoryvi/Access.h"

namespace obvii {
struct Vehicle {
    obvi::Contact position{};
    double propulsion = 0;
    int target = -1, until = -1, detours = 0;
    void investigate(int site, int t) {
        if (t >= until) {
            target = site;
            until = t+4;
        }
    }
    void move(int sector, int t, bool dynamic) {
        auto next = obvi::inspection(sector,t);
        if (dynamic && t < until) {
            next = {300.*(target/64%8)+32*(target%8)-112,
                    300.*(target/512)+32*(target/8%8)-112,48.,target};
            ++detours;
        }
        if (t) {
            double length = std::hypot(next.x-position.x,next.y-position.y);
            // Reserve five minutes for transit at 1.2 m/s.
            if (length > 360) throw std::logic_error("unreachable inspection");
            propulsion += 3*length + (next.target != position.target ? 12 : 0);
        }
        position = next;
    }
};
}

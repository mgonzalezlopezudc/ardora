// SPDX-License-Identifier: LGPL-3.0-or-later
#pragma once
#include "ardora/applications/observatoryvi/Access.h"
#include <string>

namespace obviii {
// Only the field generator sees the footprint. Sector offsets keep a
// simultaneous second patch distinct from the first one.
struct Field {
    obvi::Environment sea;
    std::string kind;
    int seed;
    Field(int seed, const std::string& kind) : sea(seed), kind(kind), seed(seed) {}
    int events() const { return kind=="quiet" ? 0 : kind=="dual" ? 2 : 1; }
    int sector(int which) const { return (sea.sector+13*which)%32; }
    bool inside(int i, int t) const {
        int p = t-sea.onset, x = i%8, y = i/8%8;
        if (p<0 || p>=3 || !events() ||
            (i/64!=sector(0) && (events()!=2 || i/64!=sector(1)))) return false;
        int u = x-1-p;
        if (kind=="thin") return u==1 && y>=3 && y<=4;
        if (kind=="front") return x==y/2+1+p;
        if (kind=="ragged") return u>=0 && u<4 && y>=2 && y<6 && (u+2*y)%3!=0;
        return u>=0 && u<4 && y>=2 && y<6;
    }
    double measure(int i, int t) const {
        double x = sea.temperature(i);
        if (kind=="normal") return x;
        x += 2*(int(inside(i,t))-int(sea.affected(i)));
        // Fault positions depend on instrument and day, never on event onset.
        if (kind=="offset" || kind=="quiet") {
            if (i/64==(seed+7*(t/72))%32 && t%72>=29 && t%72<32 &&
                i%8<3 && i/8%8<2) x+=2.2;
        }
        if (kind=="drift" && i/64%4==0) x+=.003*t;
        if (kind=="interference" && i/64%8==2 && t%144==44) x+=1.8;
        return x;
    }
};
}

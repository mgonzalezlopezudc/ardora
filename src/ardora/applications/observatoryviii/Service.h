// SPDX-License-Identifier: LGPL-3.0-or-later
#pragma once
#include "ardora/applications/observatoryvii/Transport.h"
#include <vector>

namespace obviii {
using namespace obvii;

struct Reading {
    int site, tick;
    bool high;
    Traffic traffic;
    int due() const { return 20*tick + minutes[traffic]; }
};

// The source has at most one outstanding acquisition. Copies cannot pass
// that acquisition, so the latest admission also rejects late duplicates.
struct Service {
    static constexpr int limit = 8192;
    std::array<std::deque<Reading>,5> queues;
    std::array<int,2048> latest{};
    std::array<long,5> input{}, sent{}, expired{}, dropped{};
    int size = 0;
    long duplicates = 0, served = 0, regularSatellite = 0, rescue = 0;
    long extra = 0, failedTerrestrial = 0;

    Service() { latest.fill(-1); }
    void submit(Reading r) {
        if (latest.at(r.site)>=r.tick) {
            ++duplicates;
            return;
        }
        latest[r.site] = r.tick;
        int k = r.traffic;
        ++input[k];
        if (size==limit) {
            int victim = History;
            while (victim>k && queues[victim].empty()) --victim;
            if (victim==k) {
                ++dropped[k];
                return;
            }
            ++dropped[victim];
            queues[victim].pop_back();
            --size;
        }
        auto& q = queues[k];
        auto pos = q.end();
        while (pos!=q.begin() && (pos-1)->tick>r.tick) --pos;
        q.insert(pos,r);
        ++size;
    }

    void age(int minute) {
        for (int k=0; k<5; ++k) {
            auto& q = queues[k];
            while (!q.empty() && q.front().due()<minute) {
                ++expired[k];
                --size;
                q.pop_front();
            }
        }
    }

    // Only the three urgent classes may use the independent distress link.
    int select(bool distress) const {
        int selected = -1;
        for (int k=0; k<(distress ? 3 : 5); ++k) {
            if (queues[k].empty()) continue;
            if (selected<0 || queues[k].front().due()<queues[selected].front().due()) selected=k;
        }
        if (!distress && served%16==15 && (!queues[3].empty() || !queues[4].empty()))
            selected = queues[3].empty() || (!queues[4].empty() &&
                       queues[4].front().tick < queues[3].front().tick) ? 4 : 3;
        return selected;
    }

    template<class Receive>
    void forward(int tick, int seed, bool closed, bool backup, int end, Receive receive) {
        // Frame t has 16 delivery minutes, +5 through +20 inclusive.
        // Control signals declare outage before the first send. There is
        // no access to the upcoming outage schedule when queuing a record.
        bool purchased = !closed && size>640;
        extra += purchased;
        for (int m=5; m<=20 && size; ++m) {
            int now = 20*tick+m;
            age(now);
            if (now>=end) break;
            int terrestrial = !closed && (tick+seed%144)%144>=8 ? 20 : 0;
            int satellite = !closed && (tick+seed/144%6)%6<2 ? 15 : 0;
            if (purchased) satellite+=15;
            if (!terrestrial && size) ++failedTerrestrial;
            int reserve = backup && !terrestrial ? 4 : 0;
            while (size && (terrestrial || satellite || reserve)) {
                bool distress = !terrestrial && !satellite;
                int k = select(distress);
                if (k<0) break;
                int path = terrestrial ? 1 : satellite ? 2 : 3;
                if (terrestrial) --terrestrial;
                else if (satellite) { --satellite; ++regularSatellite; }
                else { --reserve; ++rescue; }
                auto r = queues[k].front();
                queues[k].pop_front();
                --size;
                ++served;
                ++sent[k];
                receive(r,now,path);
            }
        }
    }

    void verify() const {
        long pending = 0;
        for (int i=0; i<5; ++i) {
            long n = queues[i].size();
            if (input[i]!=sent[i]+expired[i]+dropped[i]+n)
                throw std::logic_error("gateway custody");
            pending += n;
        }
        if (pending!=size || size>limit) throw std::logic_error("queue accounting");
    }
};
}

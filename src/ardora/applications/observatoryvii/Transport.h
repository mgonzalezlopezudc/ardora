// SPDX-License-Identifier: LGPL-3.0-or-later
#pragma once
#include "ardora/applications/observatoryvi/Access.h"
#include "ardora/applications/observatoryvi/Backhaul.h"
#include <array>
#include <limits>
#include <set>
#include <tuple>

namespace obvii {
enum Traffic { Emergency, Confirmation, Anomaly, Routine, History };
constexpr int minutes[] = {5,15,30,360,1440};
struct ScheduleQueue {
    int maxAgeSlots = 9;
    struct Entry {
        obvi::Bundle reading;
        int deadline;
    };
    std::array<std::deque<Entry>,5> queues;
    std::set<std::pair<int,int>> waiting;
    long expired = 0, dropped = 0, sent = 0, duplicates = 0;
    void submit(obvi::Bundle b, Traffic type) {
        if (waiting.size() >= 8192) {
            ++dropped;
            return;
        }
        if (!waiting.emplace(b.site,b.tick).second) {
            ++duplicates;
            return;
        }
        // Keep each class in deadline order even on a delayed retry.
        Entry e{b,b.tick*20+minutes[type]};
        auto& q = queues[type];
        auto pos = q.end();
        while (pos != q.begin() && (pos-1)->deadline > e.deadline)
            --pos;
        q.insert(pos,e);
    }
    obvi::Bundle pop(int minute) {
        int selected = -1;
        for (int i = 0; i < 5; ++i) {
            auto& q = queues[i];
            while (!q.empty() && (q.front().deadline < minute ||
                    minute/20-q.front().reading.tick >= maxAgeSlots)) {
                auto b = q.front().reading;
                waiting.erase({b.site,b.tick});
                q.pop_front();
                ++expired;
            }
            if (!q.empty() && (selected < 0 || q.front().deadline < queues[selected].front().deadline))
                selected = i;
        }
        if (selected < 0) return {-1,0,false};
        // Guarantee service to the oldest background reading every 16th departure.
        if (sent%16 == 15 && (!queues[3].empty() || !queues[4].empty()))
            selected = queues[3].empty() || (!queues[4].empty() &&
                       queues[4].front().reading.tick < queues[3].front().reading.tick) ? 4 : 3;
        auto& q = queues[selected];
        auto b = q.front().reading;
        q.pop_front();
        waiting.erase({b.site,b.tick});
        ++sent;
        return b;
    }
};

enum Choice { Sound, Mixed, Cheapest, Fastest, Adaptive };
struct Link {
    obvi::Medium medium;
    double cost, delay, probability;
};
inline obvi::Transfer transmit(const obvi::Environment& sea, int seed, int t, int i,
                               const obvi::Contact& v, int& credits, Choice choice,
                               bool urgent, int failures, bool congested, bool rough) {
    using namespace obvi;
    if (choice == Sound || choice == Mixed)
        return send(sea, seed, t, i, v, choice == Mixed, credits);
    double r = std::hypot(300*(i/64%8)+32*(i%8)-112-v.x,300*(i/512)+32*(i/8%8)-112-v.y);
    double z = 50-v.depth, d = std::hypot(r,z), noise = sea.noise(i)*(rough ? 3 : 1);
    double delay = sea.delay(i,r,z), snr = sea.gain(i,r,z)/(noise*4e-6);
    Link best{Idle,0,0,0};
    double minimum = std::numeric_limits<double>::infinity();
    auto offer = [&](Link link) {
        double score = choice == Cheapest ? link.cost : link.delay;
        if (choice == Adaptive)
            score = 1000*link.cost + (urgent ? 6 : .1)*link.delay +
                    (1-link.probability)*(2+3*failures+6*urgent) +
                    (congested && link.medium == Acoustic ? 2 : 0);
        if (score < minimum) {
            best = link;
            minimum = score;
        }
    };
    if (credits > 0) offer({Acoustic,.001+.002*delay,delay+1.,std::min(.995,snr/(snr+1))});
    if (d <= 48 && draw(seed,201,i,t)<.85 && std::exp(-(.025+.04*noise)*d)>.10)
        offer({Optical,.00025,.01,std::max(.01,1-.08*noise)});
    if (d <= 3)
        offer({Magnetic,.00055,.04,std::min(.99,std::pow(2/std::hypot(d,.1),6)*std::exp(-.1*d))});
    if (best.medium == Idle) return {};
    if (best.medium == Acoustic) --credits;
    int domain = best.medium == Acoustic ? 204 : best.medium == Optical ? 202 : 203;
    double u = draw(seed,domain,i,t);
    bool ok = best.medium == Optical ? u > 1-best.probability : u < best.probability;
    return {best.medium,best.cost,ok,best.medium == Optical,best.medium == Magnetic};
}
}

// SPDX-License-Identifier: LGPL-3.0-or-later
#include "ardora/applications/observatoryvi/Access.h"
#include "ardora/applications/observatoryvi/Power.h"
#include "ardora/applications/observatoryvi/Shore.h"
#include <fstream>
#include <iomanip>
#include <iostream>

using namespace obvi;
struct Site {
    Battery cell;
    Bundle pending{};
    bool queued = false;
    double resource = 0;
};

int main(int argc, char **argv) {
    if (argc != 7)
        return 2;
    int seed = std::stoi(argv[1]), policy = std::stoi(argv[2]), days = std::stoi(argv[3]);
    int cap = std::stoi(argv[4]);
    bool reference = std::stoi(argv[5]);
    std::string dir = std::string(argv[6])+"/";
    if (policy < 0 || policy > 2 || days < 1 || days > 365 || cap <= 0)
        return 2;
    auto create = [&](const char *name) {
        std::ofstream out;
        out.exceptions(std::ios::failbit | std::ios::badbit);
        out.open(dir+name);
        return out;
    };
    auto events = create("events.csv"), high = create("high.csv"), daily = create("daily.csv");
    std::ofstream receipts, track;
    if (reference) {
        receipts = create("receipts.csv");
        track = create("track.csv");
        track << "tick,site,vehicle,energy,voltage,bearer,received,shore,x,y,depth\n";
    }
    Environment sea(seed);
    Backhaul gateway(seed);
    Shore shore;
    Budget budget;
    std::array<Site,2048> network{};
    double initial = 0, radio = 0, fallbackJ = 0;
    long samples = 0, lost = 0, accepted = 0, fresh = 0, powerless = 0, faults = 0;
    long fallbacks = 0, throttled = 0;
    std::array<long,5> attempts{}, success{};
    for (int i = 0; i < 2048; ++i) {
        auto& s = network[i];
        s.cell.joules = 24 + 14*draw(seed,205,i,0);
        s.resource = .7 + .6*draw(seed,206,i,0);
        initial += s.cell.joules;
    }
    daily << "day,fresh,powerless,meanJ,hits,alerts,shore\n";
    long dayFresh = 0, dayOff = 0, dayReceived = 0;
    int oldHits = 0, oldAlerts = 0;
    for (int t = 0; t < days*72; ++t) {
        sea.step(t);
        int day = t/72;
        bool lean = day >= 80 && day < 160;
        double normal = (lean ? 7. : 43.)*1e-6;
        double water = 13 + 5*std::cos(6.283185307179586*(day-300)/365.);
        if (t%72 == 0) {
            events << day << ',' << sea.onset << ',' << sea.sector << '\n';
            double worst = 0;
            int request = -1;
            for (int i = 0; i < 2048; ++i) {
                auto& s = network[i];
                s.cell.condition(water,day,budget);
                double projected = s.cell.projection(normal*s.resource);
                if (policy && projected < 0 && s.cell.capacity - s.cell.joules >= 4) {
                    ++budget.deferred;
                    if (projected < worst) {
                        request = i;
                        worst = projected;
                    }
                }
            }
            if (request >= 0) {
                network[request].cell.replenish(budget);
                --budget.deferred;
            }
        }
        bool snapshot = reference && t >= 7200 && t < 7272;
        std::array<int,2048> medium{};
        std::array<bool,2048> collected{}, atShore{};
        for (int j = 0; j < 32; ++j) {
            Contact v = inspection(j,t);
            int credits = cap;
            // Rotate access priority, retaining the same schedule across policies.
            for (int k = 0; k < 64; ++k) {
                int i = j*64 + (k+t)%64;
                auto& s = network[i];
                auto& battery = s.cell;
                battery.update(budget);
                if (!battery.running) {
                    ++powerless;
                    ++dayOff;
                    medium[i] = Offline;
                }
                double watts = normal*s.resource;
                Duty duty = chooseDuty(battery,watts,policy != 0);
                if (s.queued && t-s.pending.tick >= 2) {
                    ++lost;
                    s.queued = false;
                }
                bool failed = sea.failed(i);
                faults += failed;
                if (!failed && duty.period && (i+t)%duty.period == 0 && !s.queued && battery.canSpend(sampleJ)) {
                    s.pending = {i,t,sea.temperature(i) >= 17};
                    s.queued = true;
                    ++samples;
                    battery.joules -= sampleJ;
                }
                if (!failed && s.queued && battery.canSpend(transmitReserveJ)) {
                    auto tx = send(sea,seed,t,i,v,policy == 2,credits);
                    if (tx.energy > transmitReserveJ)
                        throw std::logic_error("radio exceeds reserve");
                    radio += tx.energy;
                    battery.joules -= tx.energy;
                    medium[i] = tx.medium;
                    attempts[Acoustic] += tx.medium == Acoustic;
                    attempts[Optical] += tx.triedOptical;
                    attempts[Magnetic] += tx.triedMagnetic;
                    fallbacks += tx.failedCost() > 0 && tx.medium != Idle;
                    fallbackJ += tx.failedCost();
                    throttled += tx.medium == Idle;
                    if (tx.success) {
                        success[tx.medium]++;
                        collected[i] = true;
                        gateway.submit(s.pending,j);
                        ++accepted;
                        s.queued = false;
                    }
                }
                battery.close(watts,duty.idle,budget);
            }
        }
        for (auto b : gateway.flush(t)) {
            if (reference)
                receipts << t << ',' << b.site << ',' << b.tick << '\n';
            if (b.hot)
                high << t << ',' << b.site << ',' << b.tick << '\n';
            atShore[b.site] = true;
            ++dayReceived;
            shore.receive(b,t,days*72,sea.onset,sea.sector);
        }
        for (int i = 0; i < 2048; ++i) {
            dayFresh += shore.fresh(i,t+1);
            if (snapshot && i%64 < 8) {
                auto v = inspection(i/64,t);
                auto& cell = network[i].cell;
                track << t << ',' << i << ',' << i/64 << ',' << cell.joules << ',' << cell.voltage()
                      << ',' << medium[i] << ',' << collected[i] << ',' << atShore[i] << ','
                      << v.x << ',' << v.y << ',' << v.depth << '\n';
            }
        }
        if (t%72 == 71) {
            double total = 0;
            for (auto& s : network)
                total += s.cell.joules;
            daily << day << ',' << dayFresh << ',' << dayOff << ',' << total/2048 << ',' << shore.hits-oldHits
                  << ',' << shore.alerts-oldAlerts << ',' << dayReceived << '\n';
            fresh += dayFresh;
            oldHits = shore.hits;
            oldAlerts = shore.alerts;
            dayFresh = dayOff = dayReceived = 0;
        }
    }
    double stored = 0;
    long waiting = 0, offline = 0;
    for (auto& s : network) {
        stored += s.cell.joules;
        waiting += s.queued;
        offline += !s.cell.running;
    }
    std::cout << "seed,policy,days,samples,lost,waiting,collected,acoustic,optical,magnetic,acousticOK,opticalOK,"
        "magneticOK,fallbacks,throttled,vdes,satellite,expired,dropped,pending,fresh,hits,alerts,powerless,offline,"
        "faults,starts,stops,visits,deferred,initial,generated,conversion,idle,service,spill,radio,fallbackJ,stored\n"
        << std::setprecision(16) << seed << ',' << policy << ',' << days << ',' << samples << ',' << lost
        << ',' << waiting << ',' << accepted;
    for (auto a : {attempts,success})
        for (int i = 1; i <= 3; ++i)
            std::cout << ',' << a[i];
    std::cout << ',' << fallbacks << ',' << throttled << ',' << gateway.vdes << ',' << gateway.satellite
        << ',' << gateway.expired << ',' << gateway.dropped << ',' << gateway.pending() << ',' << fresh
        << ',' << shore.hits << ',' << shore.alerts << ',' << powerless << ',' << offline << ',' << faults
        << ',' << budget.starts << ',' << budget.stops << ',' << budget.visits << ',' << budget.deferred
        << ',' << initial << ',' << budget.generated << ',' << budget.conversion << ',' << budget.idle
        << ',' << budget.service << ',' << budget.spill << ',' << radio << ',' << fallbackJ << ',' << stored << '\n';
}

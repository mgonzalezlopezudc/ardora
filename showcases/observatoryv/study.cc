// SPDX-License-Identifier: LGPL-3.0-or-later
#include "ardora/applications/observatoryv/Routing.h"
#include <fstream>
#include <iomanip>
#include <iostream>

using namespace obv;

int main(int argc, char **argv) {
    if (argc != 4 && argc != 5)
        return 2;
    int seed = std::stoi(argv[1]), policy = std::stoi(argv[2]), days = std::stoi(argv[3]);
    if (policy < 0 || policy > 3 || days < 1 || days > 180)
        return 2;
    std::ofstream trace, track;
    if (argc == 5) {
        trace.exceptions(std::ios::failbit | std::ios::badbit);
        track.exceptions(std::ios::failbit | std::ios::badbit);
        trace.open(std::string(argv[4])+"/observations.csv");
        track.open(std::string(argv[4])+"/track.csv");
        track << "tick,sector,x,y,vx,vy,available,energy,urgency\n";
    }
    Fleet fleet(seed);
    Service service;
    Shore shore;
    std::array<Sensor,sites> sensors;
    std::array<int,16> urgency{};
    std::vector<Event> events;
    long samples = 0, expired = 0, fresh = 0, hits = 0, alerts = 0;
    double initial = 0, supply = 0, idle = 0, spill = 0;
    for (int i = 0; i < sites; ++i) {
        sensors[i].energy = 92 + 22 * draw(seed,100,i,0);
        initial += sensors[i].energy;
    }
    for (int t = 0; t < days * slots; ++t) {
        if (t % slots == 0) {
            events.push_back(forcing(seed,t/slots));
            auto e = events.back();
            if (argc == 5)
                trace << "E," << e.onset << ',' << e.sector << ',' << e.x << ',' << e.y << '\n';
        }
        // The channel extrapolates from this navigation update until DATA arrival.
        fleet.step(t,urgency,policy == 3);
        if (argc == 5 && t < 2*slots)
            for (int j = 0; j < 16; ++j) {
                auto v = fleet.contacts[0][j];
                track << t << ',' << j << ',' << v.x << ',' << v.y << ',' << v.vx << ',' << v.vy << ','
                      << v.available << ',' << v.energy << ',' << urgency[j] << '\n';
            }
        urgency.fill(0);
        std::vector<Link> links;
        links.reserve(sites);
        for (int i = 0; i < sites; ++i) {
            auto& s = sensors[i];
            expired += s.expire(t);
            samples += s.sample(seed,i,t,policy != 0,events.back());
            if (!s.queue.empty())
                route(links,fleet,s.queue.front(),s.energy,policy == 3);
        }
        auto outcomes = transmit(links,0,seed,t);
        // Shared three-slot backhaul loss once a month.
        bool outage = (t % (30*slots)) / 3 == 300;
        service.finish(links,outcomes,sensors,outage,t,[&](Report r) {
            if (!shore.receive(r))
                throw std::logic_error("duplicate delivery");
            if (argc == 5)
                trace << "R," << t << ',' << r.site << ',' << r.tick << ',' << r.hot << '\n';
            int j = shore.witness(r,t+1,policy >= 2);
            if (j >= 0 && t+1 < days*slots) {
                alerts++;
                urgency[r.site/64]++;
                hits += score(events,r,{j,shore.high[j],true},t+1);
            }
        });
        double input = 1200e-6 * ((t/slots)%30 >= 27 ? 4 : 31);
        for (int i = 0; i < sites; ++i) {
            fresh += t + 1 - shore.latest[i] <= 12;
            auto& s = sensors[i];
            supply += input;
            s.energy += input;
            double used = std::min(s.energy,1200e-6 * 24);
            idle += used;
            s.energy -= used;
            double loss = std::max(0.,s.energy-114.);
            spill += loss;
            s.energy -= loss;
        }
    }
    long waiting = 0, offline = 0, depleted = 0;
    double stored = 0;
    for (auto& s : sensors) {
        waiting += s.queue.size();
        depleted += s.depleted;
        offline += s.energy < sampleCost;
        stored += s.energy;
    }
    std::cout << "seed,policy,days,samples,attempts,retries,secondary,duplicates,receipts,expired,waiting,"
                 "fresh,hits,alerts,offline,initial,supply,idle,radio,spill,stored,latency,dispatches,recoveries,vehicleJ,depleted,minimum\n"
              << std::setprecision(15) << seed << ',' << policy << ',' << days << ',' << samples << ','
              << service.attempts << ',' << service.retries << ',' << service.secondary << ',' << service.duplicates
              << ',' << service.receipts << ',' << expired << ',' << waiting << ',' << fresh << ',' << hits << ','
              << alerts << ',' << offline << ',' << initial << ',' << supply << ',' << idle << ',' << service.spent
              << ',' << spill << ',' << stored << ',' << service.latency << ',' << fleet.dispatches << ','
              << fleet.recoveries << ',' << fleet.joules << ',' << depleted << ',' << fleet.minimum << '\n';
}

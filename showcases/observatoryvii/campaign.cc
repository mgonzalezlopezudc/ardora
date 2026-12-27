// SPDX-License-Identifier: LGPL-3.0-or-later
#include "ardora/applications/observatoryvii/Fleet.h"
#include "ardora/applications/observatoryvii/Sensor.h"
#include "ardora/applications/observatoryvii/Transport.h"
#include "ardora/applications/observatoryvi/Shore.h"
#include <fstream>
#include <iomanip>
#include <iostream>

using namespace obvi;
using namespace obvii;
struct Instrument {
    Battery battery;
    double resource = 0;
    Sentinel sentinel;
    Trend shoreTrend;
    Bundle pending{0,-1,false};
    int wake = -1, failures = 0;
    std::array<double,9> measurements{};
    std::array<bool,9> confirmed{};
};
struct Totals {
    long extraPasses = 0, samples = 0, spentQueue = 0, admitted = 0, received = 0, wakes = 0, suppressed = 0;
    long fresh = 0, off = 0, checks = 0, confirmed = 0, preemptions = 0;
    double initial = 0, sensing = 0, radio = 0, overhead = 0, stored = 0, propulsion = 0;
    std::array<long,4> attempts{};
};

void charge(Instrument& sensor, double joules, double& total) {
    if (!sensor.battery.canSpend(joules)) throw std::logic_error("reserve exceeded");
    total += joules;
    sensor.battery.joules -= joules;
}

// Local identifiers are unique within one sector. Neighborhood requests
// exclude diagonal sites only outside the sector, never wrap a row.
template<class F> void neighbors(int i, F action) {
    int x = i%8, y = i/8%8;
    for (int dy = std::max(-1,-y); dy <= std::min(1,7-y); ++dy)
        for (int dx = std::max(-1,-x); dx <= std::min(1,7-x); ++dx)
            if (dx || dy) action(i+8*dy+dx);
}

int main(int argc, char **argv) {
    if (argc != 8) return 2;
    int seed = std::stoi(argv[1]), policy = std::stoi(argv[2]), days = std::stoi(argv[3]);
    int sectors = std::stoi(argv[4]), width = std::stoi(argv[5]);
    std::string scenario = argv[6], dir = std::string(argv[7])+"/";
    if (days<1 || days>365 || policy<0 || policy>9 || sectors<1 || sectors>32 ||
        (width!=16 && width!=32 && width!=64)) return 2;
    bool stress = scenario=="storm", priority = policy>=5;
    Schedule schedule = policy>=8 ? Reserve : Forecast;
    if (scenario=="fixed") schedule = Fixed;
    if (scenario=="reactive") schedule = Reactive;
    if (scenario=="horizon") schedule = Horizon;
    if (scenario=="neutral") schedule = Neutral;
    if (scenario=="forecast") schedule = Forecast;
    Choice choice = policy>=6 ? Adaptive : Mixed;
    if (scenario=="sound") choice = Sound;
    if (scenario=="cheap") choice = Cheapest;
    if (scenario=="quick") choice = Fastest;
    if (scenario=="mixed") choice = Mixed;
    auto create = [&](const char *name) {
        std::ofstream out;
        out.exceptions(std::ios::badbit | std::ios::failbit);
        out.open(dir+name);
        return out;
    };
    auto events = create("events.csv"), high = create("high.csv"), delays = create("hits.csv");
    auto trace = create("trace.csv");
    trace << "tick,site,vehicle,energy,voltage,bearer,received,shore,x,y,depth,state,temperature,residual,harvest\n";
    Environment sea(seed);
    Budget budget;
    Totals count;
    Backhaul gateway(seed);
    ScheduleQueue queue;
    std::array<Vehicle,32> fleet{};
    std::array<Instrument,2048> network{};
    Shore shore;
    auto enabled = [=](int i) {
        return width==64 || (i/8%8>=2 && i/8%8<=5 && (width==32 || (i%8>=2 && i%8<=5)));
    };
    for (int i=0; i<sectors*64; ++i) {
        if (!enabled(i)) continue;
        auto& s = network[i];
        s.battery.joules = 24+14*draw(seed,205,i,0);
        s.resource = .7+.6*draw(seed,206,i,0);
        count.initial += s.battery.joules;
    }
    for (int t=0; t<days*72; ++t) {
        sea.step(t);
        int day = t/72;
        bool lean = day>=80 && day<160;
        double normal = (lean ? 7. : 43.)*1e-6;
        if (scenario=="poor") normal *= .65;
        if (t%72==0) {
            events << day << ',' << sea.onset << ',' << sea.sector << '\n';
            double water = 13+5*std::cos(6.283185307179586*(day-300)/365.);
            int request = -1;
            double worst = 0;
            for (int i=0; i<sectors*64; ++i) {
                if (!enabled(i)) continue;
                auto& s = network[i];
                auto& cell = s.battery;
                cell.condition(water,day,budget);
                double forecast = cell.projection(normal*s.resource);
                if (policy>=8) forecast += 14*86400*20e-6;
                if (forecast<worst && cell.capacity-cell.joules>=4) {
                    worst = forecast;
                    request = i;
                }
            }
            if (request>=0 && scenario!="unserved") network[request].battery.replenish(budget);
        }
        std::array<bool,2048> failed{}, collect{}, delivered{}, escalate{};
        std::array<Duty,2048> duty{};
        std::array<int,2048> medium{};
        std::array<double,2048> value{};
        auto backlog = queue.waiting.size();
        bool disruption = stress && t%72>=12 && t%72<36;
        for (int sector=0; sector<sectors; ++sector) {
            auto& vehicle = fleet[sector];
            vehicle.move(sector,t,policy>=7);
            int start = 64*sector;
            for (int i=start; i<start+64; ++i) {
                if (!enabled(i)) continue;
                auto& s = network[i];
                auto& cell = s.battery;
                cell.update(budget);
                if (!cell.running) {
                    ++count.off;
                    medium[i] = Offline;
                }
                failed[i] = sea.failed(i) || (disruption && sector%5==1 && i%8<4);
                duty[i] = plan(cell,normal*s.resource,schedule);
                if (s.pending.tick>=0 && t-s.pending.tick>=2) {
                    ++count.spentQueue;
                    s.pending.tick = -1;
                }
                if (policy<2 || failed[i] || !cell.canSpend(.00006)) continue;
                // Low-power sentinel, wake transition, processing and self-discharge
                // are distinct from the 2 mJ full observation.
                charge(s,.00004,count.overhead);
                ++count.checks;
                value[i] = sea.temperature(i);
                double proxy = value[i]+.4*(draw(seed,400,i,t)-.5);
                escalate[i] = s.sentinel.inspect(t,proxy,duty[i].period!=6);
                if (policy<3 || s.sentinel.state!=Suspicious || !cell.canSpend(.0002)) continue;
                charge(s,.0002,count.radio);
                ++count.wakes;
                neighbors(i,[&](int j) {
                    if (!enabled(j) || draw(seed,401+i,j,t)>.9) return;
                    if (network[j].wake==t) ++count.suppressed;
                    network[j].wake = t;
                });
            }
            // Five minutes after the sentinel check, take a full sample. The
            // physical field is constant within the environmental frame.
            for (int i=start; i<start+64; ++i) {
                if (!enabled(i)) continue;
                auto& s = network[i];
                if (failed[i]) continue;
                bool wake = s.wake==t;
                if (wake && s.battery.canSpend(.00005)) charge(s,.00005,count.radio);
                bool regular = duty[i].period && (i+t)%duty[i].period==0;
                bool extra = escalate[i] || wake || (s.sentinel.state==Recovery && (t+i)%2==0);
                if ((!regular && !extra) || !s.battery.canSpend(sampleJ)) continue;
                if (s.pending.tick>=0) {
                    if (policy<5 || s.pending.hot || !escalate[i]) continue;
                    ++count.spentQueue;
                    ++count.preemptions;
                }
                if (policy<2) value[i] = sea.temperature(i);
                if (escalate[i] || wake) s.sentinel.confirm(t,value[i]);
                bool flag = policy>=2 && value[i]-s.sentinel.trend.level>=1;
                s.pending = {i,t,flag};
                s.measurements[t%9] = value[i];
                s.confirmed[t%9] = false;
                s.failures = 0;
                charge(s,sampleJ,count.sensing);
                ++count.samples;
            }
            int credits = 24;
            if (disruption && sector%4==0) credits = 0;
            std::array<Bundle,64> accepted;
            std::array<int,64> flagged{};
            int n = 0;
            for (int pass=0; pass<1+int(priority); ++pass) {
                for (int k=0; k<64; ++k) {
                    int i = start+(k+t)%64;
                    auto& s = network[i];
                    auto b = s.pending;
                    if (b.tick<0 || failed[i] || (priority && int(!b.hot)!=pass) ||
                        !s.battery.canSpend(transmitReserveJ)) continue;
                    if (disruption && sector%4==0) continue;
                    // Defer one routine attempt when the scheduled close pass is imminent.
                    if (policy>=6 && !b.hot && b.tick==t && backlog>640 &&
                        inspection(sector,t+1).target==i) continue;
                    auto tx = transmit(sea,seed,t,i,vehicle.position,credits,choice,b.hot,
                                       s.failures,backlog>640,disruption);
                    double joules = tx.energy;
                    if (policy>=2 && tx.medium!=Idle) {
                        double current = tx.medium==Acoustic ? .04 : .01;
                        double loaded = s.battery.voltage()-.6*current;
                        if (loaded<2.94) tx.success = false;
                        joules += .00005+current*current*.6*.05;
                    }
                    charge(s,joules,count.radio);
                    medium[i] = tx.medium;
                    if (tx.medium!=Idle) ++count.attempts[tx.medium];
                    if (tx.success) {
                        accepted[n++] = b;
                        if (b.hot) flagged[i%64] = b.tick+1;
                        collect[i] = true;
                        s.pending.tick = -1;
                        ++count.admitted;
                    }
                    else ++s.failures;
                }
            }
            for (int k=0; k<n; ++k) {
                auto b = accepted[k];
                bool pair = false;
                if (policy>=4 && b.hot) {
                    neighbors(b.site,[&](int j) {
                        // Only flags present in the received packets are available here.
                        if (flagged[j%64] == b.tick+1) pair = true;
                    });
                    if (pair) {
                        ++count.confirmed;
                        network[b.site].confirmed[b.tick%9] = true;
                        vehicle.investigate(b.site,t);
                    }
                }
                if (priority) queue.submit(b,b.hot ? Anomaly : Routine);
                else gateway.submit(b,sector);
            }
            for (int i=start; i<start+64; ++i) {
                if (!enabled(i)) continue;
                auto& s = network[i];
                s.battery.close(normal*s.resource,duty[i].idle + (policy>=2 ? .05e-6 : 0),budget);
            }
        }
        auto receipt = [&](Bundle b) {
            auto& s = network[b.site];
            delivered[b.site] = true;
            ++count.received;
            double x = s.measurements[b.tick%9];
            auto delta = s.shoreTrend.observe(b.tick,x);
            b.hot = policy==0 ? x>=17 : delta>=1 || (policy>=4 && s.confirmed[b.tick%9] && delta>=.8);
            if (b.hot) high << t << ',' << b.site << ',' << b.tick << '\n';
            int before = shore.hits;
            shore.receive(b,t,days*72,sea.onset,sea.sector);
            if (shore.hits>before) delays << day << ',' << t+1-sea.onset << '\n';
        };
        if (priority) {
            int cap = ((t+seed%144)%144<8 ? 0 : 320) + ((t+seed/144%6)%6<2 ? 240 : 0);
            if (disruption) cap = 0;
            // P9 purchases an extra satellite service opportunity during congestion.
            if (policy==9 && queue.waiting.size()>640 && !disruption) {
                cap += 240;
                ++count.extraPasses;
            }
            for (int k=0; k<cap; ++k) {
                auto b = queue.pop(t*20+15);
                if (b.site<0) break;
                receipt(b);
            }
        }
        else for (auto b : gateway.flush(t)) receipt(b);
        for (int i=0; i<64*sectors; ++i) {
            if (!enabled(i)) continue;
            count.fresh += shore.fresh(i,t+1);
            if (seed==900 && policy==9 && day==100 && i/64==sea.sector) {
                auto& s = network[i];
                auto v = fleet[i/64].position;
                trace << t << ',' << i << ',' << i/64 << ',' << s.battery.joules << ',' << s.battery.voltage()
                      << ',' << medium[i] << ',' << collect[i] << ',' << delivered[i] << ',' << v.x << ',' << v.y
                      << ',' << v.depth << ',' << s.sentinel.state << ',' << value[i] << ',' << s.sentinel.anomaly
                      << ',' << normal*s.resource*1200 << '\n';
            }
        }
    }
    long waiting = 0, detours = 0;
    for (const auto& s : network) {
        count.stored += s.battery.joules;
        waiting += s.pending.tick>=0;
    }
    for (const auto& v : fleet) {
        count.propulsion += v.propulsion;
        detours += v.detours;
    }
    long expired = priority ? queue.expired : gateway.expired;
    long dropped = priority ? queue.dropped : gateway.dropped;
    long pending = priority ? queue.waiting.size() : gateway.pending();
    double error = count.initial+budget.generated+budget.service-budget.conversion-budget.idle-budget.spill
                   -count.sensing-count.radio-count.overhead-count.stored;
    if (std::abs(error)>.001 || count.admitted+count.spentQueue+waiting!=count.samples ||
        count.received+expired+dropped+pending!=count.admitted)
        throw std::logic_error("conservation failed");
    std::cout << "seed,policy,days,sites,vehicles,scenario,hits,alerts,samples,admitted,received,expired,dropped,"
                 "pending,sourceLost,waiting,fresh,off,visits,checks,wakes,suppressed,pairs,detours,preemptions,"
                 "radioJ,sensingJ,auxJ,propulsionJ,serviceJ,harvestJ,idleJ,storedJ,errorJ,acoustic,optical,magnetic,extraPasses,initialJ,conversionJ,spillJ\n";
    std::cout << std::setprecision(12) << seed << ',' << policy << ',' << days << ',' << sectors*width << ','
              << sectors << ',' << scenario << ',' << shore.hits << ',' << shore.alerts << ',' << count.samples
              << ',' << count.admitted << ',' << count.received << ',' << expired << ',' << dropped << ','
              << pending << ',' << count.spentQueue << ',' << waiting << ',' << count.fresh << ',' << count.off
              << ',' << budget.visits << ',' << count.checks << ',' << count.wakes << ',' << count.suppressed
              << ',' << count.confirmed << ',' << detours << ',' << count.preemptions << ',' << count.radio
              << ',' << count.sensing << ',' << count.overhead << ',' << count.propulsion << ',' << budget.service
              << ',' << budget.generated << ',' << budget.idle << ',' << count.stored << ',' << error;
    for (int i=1; i<=3; ++i) std::cout << ',' << count.attempts[i];
    std::cout << ',' << count.extraPasses << ',' << count.initial << ',' << budget.conversion << ',' << budget.spill << '\n';
}

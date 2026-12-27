// SPDX-License-Identifier: LGPL-3.0-or-later
#include "ardora/applications/observatoryvii/Fleet.h"
#include "ardora/applications/observatoryvii/Sensor.h"
#include "ardora/applications/observatoryviii/Field.h"
#include "ardora/applications/observatoryviii/Service.h"
#include <fstream>
#include <iomanip>
#include <iostream>

using namespace obvi;
using namespace obvii;
using namespace obviii;
// Keep the P9 acquisition and energy loop comparable with VII, while
// isolating new service experiments from its frozen source manifest.
struct Instrument {
    Battery battery;
    double resource = 0;
    Sentinel sentinel;
    Bundle pending{0,-1,false};
    int wake = -1, failures = 0;
};
struct Totals {
    long samples = 0, spentQueue = 0, admitted = 0, wakes = 0, suppressed = 0;
    long fresh = 0, off = 0, checks = 0, confirmed = 0, preemptions = 0;
    long relays = 0, relaySuccess = 0, copies = 0, copySuccess = 0;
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
    if (argc != 6) return 2;
    int seed = std::stoi(argv[1]), days = std::stoi(argv[2]);
    std::string kind = argv[3], mode = argv[4], dir = std::string(argv[5])+"/";
    if (days<1 || days>365 || seed<1 ||
        !std::set<std::string>{"normal","thin","ragged","front","dual","offset","drift","interference","quiet"}.count(kind) ||
        !std::set<std::string>{"clear","blackout","satellite","relay","rescue"}.count(mode)) return 2;
    bool stress = mode!="clear", backup = mode!="blackout" && mode!="relay";
    bool redundant = mode!="blackout" && mode!="satellite";
    constexpr int sectors = 32;
    auto create = [&](const char *name) {
        std::ofstream out;
        out.exceptions(std::ios::badbit | std::ios::failbit);
        out.open(dir+name);
        return out;
    };
    auto events = create("events.csv"), high = create("high.csv"), traffic = create("traffic.csv");
    // All times are elapsed minutes. Only observation flags enter the detector.
    high << "endpoint,minute,site,tick,route,traffic\n";
    events << "day,slot,sector\n";
    Field field(seed,kind);
    auto& sea = field.sea;
    Budget budget;
    Totals count;
    Service queue;
    std::array<int,2048> latest;
    latest.fill(-10000);
    std::array<Vehicle,32> fleet{};
    std::array<Instrument,2048> network{};
    for (int i=0; i<sectors*64; ++i) {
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
        if (t%72==0) {
            for (int j=0; j<field.events(); ++j)
                events << day << ',' << sea.onset << ',' << field.sector(j) << '\n';
            double water = 13+5*std::cos(6.283185307179586*(day-300)/365.);
            int request = -1;
            double worst = 0;
            for (int i=0; i<sectors*64; ++i) {
                auto& s = network[i];
                auto& cell = s.battery;
                cell.condition(water,day,budget);
                double forecast = cell.projection(normal*s.resource);
                forecast += 14*86400*20e-6;
                if (forecast<worst && cell.capacity-cell.joules>=4) {
                    worst = forecast;
                    request = i;
                }
            }
            if (request>=0) network[request].battery.replenish(budget);
        }
        std::array<bool,2048> failed{}, escalate{};
        std::array<Duty,2048> duty{};
        std::array<double,2048> value{};
        int backlog = queue.size;
        bool disruption = stress && t%72>=12 && t%72<36;
        for (int sector=0; sector<sectors; ++sector) {
            auto& vehicle = fleet[sector];
            vehicle.move(sector,t,true);
            int start = 64*sector;
            for (int i=start; i<start+64; ++i) {
                auto& s = network[i];
                auto& cell = s.battery;
                cell.update(budget);
                if (!cell.running) {
                    ++count.off;
                }
                failed[i] = sea.failed(i) || (disruption && sector%5==1 && i%8<4);
                duty[i] = plan(cell,normal*s.resource,Reserve);
                if (s.pending.tick>=0 && t-s.pending.tick>=2) {
                    ++count.spentQueue;
                    s.pending.tick = -1;
                }
                if (failed[i] || !cell.canSpend(.00006)) continue;
                // Low-power sentinel, wake transition, processing and self-discharge
                // are distinct from the 2 mJ full observation.
                charge(s,.00004,count.overhead);
                ++count.checks;
                value[i] = field.measure(i,t);
                double proxy = value[i]+.4*(draw(seed,400,i,t)-.5);
                escalate[i] = s.sentinel.inspect(t,proxy,duty[i].period!=6);
                if (s.sentinel.state!=Suspicious || !cell.canSpend(.0002)) continue;
                charge(s,.0002,count.radio);
                ++count.wakes;
                neighbors(i,[&](int j) {
                    if (draw(seed,401+i,j,t)>.9) return;
                    if (network[j].wake==t) ++count.suppressed;
                    network[j].wake = t;
                });
            }
            // A faster full sample finishes at minute two. Charge a separate
            // 0.1 mJ processing supplement against the same battery.
            constexpr double fastJ = sampleJ + .0001;
            for (int i=start; i<start+64; ++i) {
                auto& s = network[i];
                if (failed[i]) continue;
                bool wake = s.wake==t;
                if (wake && s.battery.canSpend(.00005)) charge(s,.00005,count.radio);
                bool regular = duty[i].period && (i+t)%duty[i].period==0;
                bool extra = escalate[i] || wake || (s.sentinel.state==Recovery && (t+i)%2==0);
                if ((!regular && !extra) || !s.battery.canSpend(fastJ)) continue;
                if (s.pending.tick>=0) {
                    if (s.pending.hot || !escalate[i]) continue;
                    ++count.spentQueue;
                    ++count.preemptions;
                }
                if (escalate[i] || wake) s.sentinel.confirm(t,value[i]);
                bool flag = value[i]-s.sentinel.trend.level>=1;
                s.pending = {i,t,flag};
                s.failures = 0;
                charge(s,fastJ,count.sensing);
                ++count.samples;
            }
            bool unavailable = disruption && sector%4==0;
            int credits = unavailable ? 0 : 24;
            int reserve = redundant ? 12 : 0;
            struct ContactRecord { Bundle b; int route; bool duplicate; };
            std::array<ContactRecord,64> accepted;
            std::array<int,64> flagged{};
            int n = 0;
            for (int pass=0; pass<2; ++pass) {
                for (int k=0; k<64; ++k) {
                    int i = start+(k+t)%64;
                    auto& s = network[i];
                    auto b = s.pending;
                    if (b.tick<0 || failed[i] || int(!b.hot)!=pass ||
                        !s.battery.canSpend(transmitReserveJ)) continue;
                    if (!b.hot && (unavailable || (b.tick==t && backlog>640 &&
                        inspection(sector,t+1).target==i))) continue;
                    auto tx = unavailable ? Transfer{} :
                        transmit(sea,seed,t,i,vehicle.position,credits,Adaptive,b.hot,
                                 s.failures,backlog>640,disruption);
                    if (tx.medium!=Idle) {
                        double current = tx.medium==Acoustic ? .04 : .01;
                        if (s.battery.voltage()-.6*current<2.94) tx.success = false;
                        charge(s,tx.energy+.00005+current*current*.6*.05,count.radio);
                        ++count.attempts[tx.medium];
                    }
                    // Optional stationary acoustic listener at the sector centre.
                    // Retry a failed high reading or send one bounded duplicate
                    // during rough conditions. No ghost contact with a lost AUV.
                    bool relayed = false;
                    if (b.hot && reserve && (!tx.success || disruption) &&
                        s.battery.canSpend(.0015) && s.battery.voltage()-.024>=2.94) {
                        --reserve;
                        charge(s,.0015,count.radio);
                        double r = std::hypot(32*(i%8)-112,32*(i/8%8)-112);
                        double snr = sea.gain(i,r,45)/(sea.noise(i)*(disruption ? 12e-6 : 4e-6));
                        // Wake requests use domains 401 through 2448.
                        relayed = draw(seed,3100,i,t)<std::min(.99,snr/(snr+1));
                        if (tx.success) { ++count.copies; count.copySuccess+=relayed; }
                        else { ++count.relays; count.relaySuccess+=relayed; }
                    }
                    if (tx.success || relayed) {
                        accepted[n++] = {b,tx.success ? int(tx.medium) : 4,tx.success && relayed};
                        if (b.hot) flagged[i%64] = b.tick+1;
                        s.pending.tick = -1;
                        ++count.admitted;
                    }
                    else ++s.failures;
                }
            }
            bool urgent = false;
            for (int k=0; k<n; ++k) {
                auto b = accepted[k].b;
                int route = accepted[k].route;
                bool duplicate = accepted[k].duplicate;
                bool pair = false;
                if (b.hot) {
                    neighbors(b.site,[&](int j) {
                        if (flagged[j%64]==b.tick+1) pair = true;
                    });
                    if (pair) {
                        ++count.confirmed;
                        vehicle.investigate(b.site,t);
                    }
                }
                Traffic type = b.hot ? Anomaly : ((b.tick+b.site)%13==0 ? History : Routine);
                if (pair && b.tick==t) {
                    type = urgent ? Confirmation : Emergency;
                    urgent = true;
                }
                Reading r{b.site,b.tick,b.hot,type};
                if (b.hot) {
                    high << "local," << t*20+3 << ',' << b.site << ',' << b.tick << ',' << route << ',' << type << '\n';
                    high << "gateway," << t*20+4 << ',' << b.site << ',' << b.tick << ',' << route << ',' << type << '\n';
                }
                queue.submit(r);
                if (duplicate) queue.submit(r);
            }
            for (int i=start; i<start+64; ++i) {
                auto& s = network[i];
                s.battery.close(normal*s.resource,duty[i].idle + .05e-6,budget);
            }
        }
        queue.forward(t,seed,disruption,backup,days*1440,[&](Reading r,int now,int path) {
            latest[r.site] = std::max(latest[r.site],r.tick);
            if (r.high)
                high << "shore," << now << ',' << r.site << ',' << r.tick << ',' << path
                     << ',' << r.traffic << '\n';
        });
        for (int sample : latest) count.fresh += t+1-sample<=12;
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
    queue.verify();
    long input = 0;
    traffic << "class,admitted,sent,expired,dropped,pending\n";
    for (int i=0; i<5; ++i) {
        input += queue.input[i];
        traffic << i << ',' << queue.input[i] << ',' << queue.sent[i] << ',' << queue.expired[i] << ','
                << queue.dropped[i] << ',' << queue.queues[i].size() << '\n';
    }
    double error = count.initial+budget.generated+budget.service-budget.conversion-budget.idle-budget.spill
                   -count.sensing-count.radio-count.overhead-count.stored;
    if (std::abs(error)>.001 || count.admitted+count.spentQueue+waiting!=count.samples ||
        input!=count.admitted || count.copySuccess!=queue.duplicates)
        throw std::logic_error("conservation failed");
    std::cout << "seed,days,field,mode,samples,admitted,sourceLost,waiting,received,fresh,off,visits,"
                 "radioJ,sensingJ,auxJ,propulsionJ,serviceJ,harvestJ,idleJ,storedJ,errorJ,initialJ,conversionJ,spillJ,"
                 "relayAttempts,relaySuccess,copies,duplicates,regularSatellite,rescue,extraPasses,terrestrialDownMinutes,"
                 "acoustic,optical,magnetic,wakes,suppressed,detours,confirmed,preemptions\n";
    std::cout << std::setprecision(12) << seed << ',' << days << ',' << kind << ',' << mode << ','
              << count.samples << ',' << count.admitted << ',' << count.spentQueue << ',' << waiting << ','
              << queue.served << ',' << count.fresh << ',' << count.off << ',' << budget.visits << ','
              << count.radio << ',' << count.sensing << ',' << count.overhead << ',' << count.propulsion << ','
              << budget.service << ',' << budget.generated << ',' << budget.idle << ',' << count.stored << ','
              << error << ',' << count.initial << ',' << budget.conversion << ',' << budget.spill << ','
              << count.relays << ',' << count.relaySuccess << ',' << count.copies << ',' << queue.duplicates << ','
              << queue.regularSatellite << ',' << queue.rescue << ',' << queue.extra << ',' << queue.failedTerrestrial;
    for (int m=1; m<=3; ++m) std::cout << ',' << count.attempts[m];
    std::cout << ',' << count.wakes << ',' << count.suppressed << ',' << detours << ',' << count.confirmed
              << ',' << count.preemptions << '\n';
}

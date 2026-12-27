// SPDX-License-Identifier: LGPL-3.0-or-later
#include "ardora/applications/observatoryvii/Sensor.h"
#include "ardora/applications/observatoryvii/Transport.h"
#include <iostream>

using namespace obvii;

void require(bool ok) {
    if (!ok) throw std::logic_error("failed control");
}

void transport() {
    ScheduleQueue q;
    for (int i=4; i>=0; --i) q.submit({i,0,false},static_cast<Traffic>(i));
    q.submit({0,0,false},Emergency);
    require(q.duplicates==1);
    require(q.pop(5).site==0);
    require(q.pop(15).site==1);
    require(q.pop(30).site==2);
    require(q.pop(31).site==3);
    require(q.pop(180).site==-1 && q.expired==1);
    q.submit({1,10,true},Emergency);
    require(q.pop(206).site==-1 && q.expired==2);
    ScheduleQueue longLived;
    longLived.maxAgeSlots = 73;
    longLived.submit({4,0,false},History);
    longLived.submit({3,0,false},Routine);
    require(longLived.pop(360).site==3 && longLived.pop(1440).site==4);
    ScheduleQueue overdue;
    overdue.maxAgeSlots = 73;
    overdue.submit({5,1,false},Routine);
    require(overdue.pop(381).site==-1 && overdue.expired==1);
    ScheduleQueue flood;
    flood.submit({100,0,false},History);
    for (int i=0; i<20; ++i) flood.submit({i,0,true},Anomaly);
    for (int i=0; i<15; ++i) require(flood.pop(1).site==i);
    require(flood.pop(2).site==100);
    require(flood.waiting.size()==5);
}

void power() {
    obvi::Battery cell;
    cell.joules = 4;
    cell.cutoff = 3;
    obvi::Budget b;
    cell.update(b);
    require(plan(cell,1e-6,Neutral).period==0);
    require(plan(cell,43e-6,Fixed).period==6);
    require(plan(cell,7e-6,Reactive).period==18);
    require(plan(cell,7e-6,Reserve).idle==4e-6);
    cell.joules = 2;
    cell.update(b);
    require(!cell.running && !cell.canSpend(.001));
    cell.joules = 4.99;
    cell.update(b);
    require(!cell.running);
    cell.joules = 5;
    cell.update(b);
    require(cell.running && b.starts==1 && b.stops==1);
}

void detector() {
    Sentinel s;
    require(!s.inspect(0,14,true) && s.state==Dormant);
    require(s.inspect(1,16,false) && s.state==Suspicious);
    s.confirm(1,16);
    require(s.state==Confirming);
    require(s.inspect(2,16,false) && s.state==Active);
    require(s.inspect(3,14,false));
    require(!s.inspect(4,14,false) && s.state==Recovery);
    require(!s.inspect(7,14,false) && s.state==Normal);
    Trend trend;
    trend.observe(4,14);
    require(trend.observe(3,19)==0 && trend.sample==4);
    require(trend.observe(221,19)==0);
}

// Keep a separate history for each site, including quiet periods.
int main() {
    transport();
    power();
    detector();
    obvi::Environment sea(899);
    std::array<Window,2048> filters{};
    std::array<long,7> hits{}, falseFlags{};
    long affected = 0, background = 0;
    for (int t=0; t<72*30; ++t) {
        sea.step(t);
        for (int i=0; i<2048; ++i) {
            auto flags = filters[i].classify(t,sea.temperature(i));
            bool patch = sea.affected(i);
            if (patch) ++affected;
            else ++background;
            for (int k=0; k<7; ++k)
                (patch ? hits[k] : falseFlags[k]) += flags[k];
        }
    }
    require(affected==30*48 && background+affected==2048*72*30);
    std::cout << "filter,affected,hit,background,unmatched\n";
    const char *names[] = {"moving","median","mad","cusum","pageHinkley","slope","adaptive"};
    for (int k=0; k<7; ++k)
        std::cout << names[k] << ',' << affected << ',' << hits[k] << ',' << background << ',' << falseFlags[k] << '\n';
}

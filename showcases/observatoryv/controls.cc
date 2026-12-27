// SPDX-License-Identifier: LGPL-3.0-or-later
#include "ardora/applications/observatoryv/Routing.h"
#include <iostream>

using namespace obv;
static void check(bool ok) {
    if (!ok)
        throw std::runtime_error("sensing and routing control failed");
}

int main() {
    std::vector<Event> events{{59,0,1,1},{78,0,1,1}};
    check(!score(events,{0,58,true},{1,58,true},60));
    check(!score(events,{7,59,true},{6,59,true},60));
    check(score(events,{0,59,true},{1,59,true},60));
    check(!score(events,{0,59,true},{1,59,true},61));
    check(score(events,{0,78,true},{1,78,true},79));
    Shore shore;
    check(shore.receive({0,0,true}) && !shore.receive({0,0,true}));
    check(shore.witness({0,0,true},1,true) < 0);
    check(shore.witness({7,0,true},1,true) < 0);
    check(shore.witness({1,1,true},2,true) == 0);
    check(shore.witness({1,1,true},3,true) < 0);
    check(shore.witness({1,1,true},9,false) < 0);

    Fleet fleet(799);
    std::array<int,16> urgent{};
    urgent[0] = 1;
    fleet.step(0,urgent,true);
    auto first = fleet.contacts[0][0];
    check(first.x == 0 && first.vx != 0 && std::abs(first.vx*120 - fleet.contacts[1][0].x) < 1e-8);
    std::array<Sensor,sites> s;
    auto& a = s[0];
    check(!a.sample(799,0,0,true,events[0]));
    check(a.depleted == 1);
    a.energy = 1;
    Event e{0,0,1,1};
    check(a.sample(799,0,0,true,e) && a.queue.front().hot);
    check(a.sample(799,0,1,true,e)); // off-schedule follow-up
    std::vector<Link> links;
    route(links,fleet,a.queue.front(),a.energy,true);
    check(links.size() == 2 && links[0].vehicle != links[1].vehicle && links[1].offset == 120);
    Service service;
    std::vector<Outcome> good{{true,1,.001},{true,112,.002}};
    int count = 0;
    auto consume = [&](Report r){ check(r.site == 0 && r.tick == 0); ++count; };
    service.finish(links,good,s,true,0,consume);
    check(!count && a.queue.size() == 2);
    service.finish(links,good,s,false,1,consume);
    check(count == 1 && service.duplicates == 1 && service.retries == 1);
    check(std::abs(a.energy-.990) < 1e-10);
    check(a.expire(9) == 0 && a.expire(10) == 1);
    links.clear();
    fleet.contacts[0][0].available = false;
    route(links,fleet,{0,0,false},1,false);
    check(links.empty());
    route(links,fleet,{0,0,false},1,true);
    check(links.size() == 1 && links.front().vehicle != 0);
    std::cout << "Sensing, temporal attribution, custody and two-path controls passed\n";
}

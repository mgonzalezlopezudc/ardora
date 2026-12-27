// SPDX-License-Identifier: LGPL-3.0-or-later
#include "ardora/applications/observatoryvi/Access.h"
#include "ardora/applications/observatoryvi/Power.h"
#include "ardora/applications/observatoryvi/Shore.h"
#include <cassert>
#include <iostream>

using namespace obvi;
int main() {
    Budget b;
    Battery c;
    c.joules = 10;
    c.condition(15,0,b);
    double warm = c.cutoff, full = c.voltage();
    c.condition(6,364,b);
    assert(c.cutoff > warm && c.capacity < 40);
    for (int i = 0; i < 500; ++i)
        c.close(0,24e-6,b);
    assert(!c.running && b.stops == 1 && c.voltage() < full);
    c.replenish(b);
    c.update(b);
    assert(c.running && b.starts == 1 && b.service == 20);
    assert(std::abs(10 + b.service - b.idle - c.joules) < 1e-8);
    c.joules = 9;
    auto schedule = chooseDuty(c,6.5e-6,true);
    assert(schedule.period > 6 && schedule.period * 1200 * (6.5e-6*.82-schedule.idle)
           >= sampleJ + 2*transmitReserveJ);
    assert(chooseDuty(c,6.5e-6,false).period == 6);

    Environment e(899);
    auto v = inspection(0,0);
    int credits = 0;
    assert(!send(e,899,0,63,v,true,credits).success);
    bool coil = false, optical = false, acoustic = false;
    for (int seed = 0; seed < 1000; ++seed) {
        credits = 1;
        auto tx = send(e,seed,0,0,v,true,credits);
        assert(tx.energy <= transmitReserveJ);
        coil |= tx.medium == Magnetic && tx.success;
        optical |= tx.medium == Optical && tx.success;
        acoustic |= tx.medium == Acoustic && tx.failedCost() > 0 && tx.energy > .0015;
    }
    assert(coil && optical && acoustic);
    Shore s;
    s.receive({17,11,true},11,72,10,0);
    s.receive({17,10,true},11,72,10,0);
    s.receive({17,12,false},12,72,10,0);
    s.receive({18,11,true},12,72,10,0);
    assert(s.alerts == 1 && s.hits == 1 && s.fresh(17,24) && !s.fresh(17,25));
    std::cout << "Energy, bearer fallback, reordered measurements and age boundaries passed\n";
}

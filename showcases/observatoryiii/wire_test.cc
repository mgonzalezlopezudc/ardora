// SPDX-License-Identifier: LGPL-3.0-or-later
#include "ardora/applications/observatoryfleet/Observation.h"
#include "ardora/applications/observatoryfleet/Mission.h"
#include <iostream>
using namespace inet::survey;

void check(bool ok)
{
    if (!ok)
        throw std::runtime_error("wire contract");
}

template <class F> void reject(F f)
{
    try {
        f();
    } catch (const std::invalid_argument &) {
        return;
    }
    throw std::runtime_error("bad record accepted");
}

int main()
{
    Source source;
    auto r = source.acquire(512, 1000000000, 15000);
    auto raw = r.encode();
    for (size_t n = 0; n < raw.size(); n++)
        reject([&] { Reading::decode(Bytes(raw.begin(), raw.begin() + n)); });
    for (int i = 0; i < 4; i++) {
        auto wrong = raw;
        wrong[i] = 99;
        reject([&] { Reading::decode(wrong); });
    }
    source.restart();
    auto next = source.acquire(512, 500000000, 15001);
    next.mapping = 2;
    ClockMap clock;
    clock.entries[{1, 1}] = {0, 10, 3000000000};
    clock.entries[{1, 2}] = {1000000000, 20, 4000000000};
    check(clock.convert(r, 2000000000, 10) == 1000000000);
    check(clock.convert(next, 2000000000, 20) == 1500000000);
    check(clock.convert(next, 2000000000, 19) == -1 && clock.convert(r, 3000000000, 10) == -1);
    source.sequence = UINT32_MAX;
    check(source.acquire(255, 1, 1).epoch == 3 && source.sequence == 1);
    Ledger ledger;
    auto bundle = batch({r, next});
    for (auto &record : unpack(bundle))
        check(ledger.receive(record.encode()) == Receipt::New);
    for (auto &record : unpack(bundle))
        check(ledger.receive(record.encode()) == Receipt::Duplicate);
    bundle.pop_back();
    reject([&] { unpack(bundle); });
    auto cold = r;
    cold.milliC = -273150;
    cold.valid = false;
    auto full = batch(std::vector<Reading>(255, cold));
    check(batch(unpack(full)) == full);
    full.back() = 0; // zero clock mapping in the final record
    reject([&] { unpack(full); });
    auto extra = raw;
    extra.push_back(0);
    reject([&] { Reading::decode(extra); });
    reject([&] { Reading::decodeAt(raw, SIZE_MAX); });
    auto wrongFlag = batch({r, next});
    wrongFlag[2 + Reading::wireSize + 3] = 2;
    reject([&] { unpack(wrongFlag); });
    auto frozen = raw;
    frozen[24] = 0x80;
    reject([&] { Reading::decode(frozen); });
    auto bad = r;
    bad.milliC++;
    check(ledger.receive(bad.encode()) == Receipt::Conflict);
    Transaction tx{r.key(), 1}, retry{r.key(), 2}, restart{next.key(), 1};
    check(!retry.matches(tx) && !restart.matches(tx) && retry.matches(retry));
    Assembly buffer{tx, 2, {}};
    Bytes a(raw.begin(), raw.begin() + 16), b(raw.begin() + 16, raw.end());
    check(buffer.add(tx, 1, b).empty() && buffer.add(tx, 1, b).empty());
    reject([&] { buffer.add(tx, 1, a); });
    reject([&] { buffer.add(retry, 0, a); });
    check(buffer.add(tx, 0, a) == raw);
    Offload sender;
    auto first = sender.start(batch({r}));
    check(sender.confirm(first) == batch({r}));
    auto second = sender.start(batch({next}));
    check(sender.confirm(first).empty() && sender.confirm({}).empty());
    auto repeated = sender.start(batch({next}));
    check(sender.confirm(second).empty() && sender.confirm(repeated) == batch({next}));
    check(sender.confirm(repeated).empty());

    Battery vehicle;
    vehicle.moving = true;
    vehicle.advance(2000);
    check(vehicle.balanced() && std::abs(vehicle.joules - 158800) < 1e-6);
    vehicle.moving = false;
    vehicle.charging = true;
    auto split = vehicle;
    vehicle.advance(3000);
    for (int t = 2001; t <= 3000; t++)
        split.advance(t);
    check(vehicle.balanced() && split.balanced() && std::abs(vehicle.joules - split.joules) < 1e-6);
    check(vehicle.rejected > 0 && vehicle.joules == Battery::capacity);
    vehicle.charging = false;
    vehicle.advance(3001);
    check(vehicle.joules < Battery::capacity && !vehicle.spend(300000) && vehicle.balanced());
    vehicle.load++;
    check(!vehicle.balanced());

    Berth berth;
    check(!berth.request(1, 0, 10));
    berth.observe(Occupancy::Clear, 0);
    int token = berth.request(1, 0, 10);
    check(token && !berth.request(2, 0, 10) && !berth.confirm(1, token, 1, true));
    berth.observe(Occupancy::Occupied, 1);
    check(!berth.confirm(1, token, 1, false) && berth.confirm(1, token, 1, true));
    berth.observe(Occupancy::Occupied, 10);
    check(!berth.powered && !berth.request(2, 11, 20));
    berth.observe(Occupancy::Unknown, 12);
    check(!berth.request(2, 12, 20));
    berth.observe(Occupancy::Clear, 13);
    int other = berth.request(2, 13, 20);
    berth.observe(Occupancy::Occupied, 14);
    check(other && !berth.confirm(1, token, 14, true) && berth.confirm(2, other, 14, true));
    berth.release(1, token);
    check(berth.powered);
    berth.healthy = false;
    berth.observe(Occupancy::Occupied, 15);
    check(!berth.powered);

    Lease task;
    check(task.award(7, 0, 10) && !task.award(2, 0, 10) && !task.complete(7, 1, 10));
    check(task.award(2, 10, 20) && !task.complete(7, 1, 11) && task.complete(2, 2, 11) && !task.complete(2, 2, 11));
    check(select(1, true, true) == Link::Optical && select(1, false, true) == Link::Induction);
    check(select(3, true, false) == Link::Acoustic && select(26, true, true) == Link::Acoustic);
    CoastalCell cell;
    cell.loss = 10;
    cell.restored = 20;
    check(cell.covered(0, 9) && !cell.covered(9, 10) && !cell.covered(9, 21) && cell.covered(20, 21));
    std::cout << "Observation contract passed\n";
}

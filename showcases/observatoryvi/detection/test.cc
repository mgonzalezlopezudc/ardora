// SPDX-License-Identifier: LGPL-3.0-or-later
#include "AdaptiveAlarm.h"
#include <cassert>

int main() {
    obvi::AdaptiveAlarm alarm;
    for (int i = 0; i < 64; ++i) {
        auto initial = alarm.receive(0, i, 0, 13);
        assert(!initial.seasonal && !initial.spatial);
    }
    for (int i = 0; i < 64; ++i) {
        auto shifted = alarm.receive(1, i, 1, 14);
        assert(shifted.seasonal && shifted.spatial);
    }
    auto shared = alarm.receive(2, 0, 2, 14.2);
    assert(shared.seasonal && !shared.spatial);
    auto local = alarm.receive(2, 1, 2, 15.1);
    assert(local.seasonal && local.spatial);
    auto older = alarm.receive(2, 1, 1, 30);
    assert(!older.seasonal && !older.spatial);
    alarm.receive(2, 64, 2, 14);
    auto isolated = alarm.receive(3, 64, 3, 15);
    assert(isolated.seasonal && isolated.spatial);
    // With no recent peer measurements, fall back to the local threshold.
    auto sparse = alarm.receive(20, 2, 20, 14.2);
    assert(sparse.seasonal && sparse.spatial);
    auto spike = alarm.receive(20, 65, 20, 13);
    assert(!spike.seasonal);
    alarm.receive(92, 65, 92, 23);
    auto after = alarm.receive(93, 65, 93, 14.5);
    assert(after.seasonal);
    auto restart = alarm.receive(220, 0, 220, 16);
    assert(!restart.seasonal && !restart.spatial);
    try {
        alarm.receive(221, 0, 212, 16);
        return 1;
    }
    catch (const std::invalid_argument&) {}
}

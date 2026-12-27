// SPDX-License-Identifier: LGPL-3.0-or-later
#include "ardora/networklayer/oceanrouting/OceanPolicy.h"
#include <stdexcept>

using namespace inet::ocean;

void require(bool ok)
{
    if (!ok)
        throw std::runtime_error("Native policy boundary mismatch");
}

int main()
{
    struct Observation { int stamp; };
    for (int count : {31, 32, 33}) {
        std::map<int, Observation> table;
        for (int i = count; i >= 1; --i) {
            table[i] = {5};
            trim(table);
        }
        require(table.size() == size_t(std::min(count, 32)) && !table.count(33));
        table[33] = {6};
        trim(table);
        require(table.count(33) && !table.count(32));
    }
    for (int rank = 0; rank <= 32; ++rank) {
        require(admitted(rank, true, 1000000000, 120000000000) == (rank < 7));
        require(admitted(rank, false, 1000000000, 120000000000) == (rank < 32));
    }
    require(!admitted(6, true, 1, 65) && admitted(6, true, 1, 66));
    require(!admitted(31, true, INT64_MAX / 2, INT64_MAX));

    std::map<Window, Feedback> reports;
    auto& old = reports[{512, 1, 1}];
    auto& restarted = reports[{512, 2, 1}];
    auto& next = reports[{512, 2, 2}];
    require(old.merge(5, 5) && restarted.merge(4, 3));
    require(old.merge(2, 2) && !old.merge(5, 2));
    require(restarted.merge(2, 1) && !restarted.merge(3, 3));
    require(next.merge(1, 1) && !next.merge(1, 2));
    require(old.ratio() == .4 && restarted.ratio() == .5 && next.ratio() == 1.);
}

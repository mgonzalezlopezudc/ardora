// SPDX-License-Identifier: LGPL-3.0-or-later
#pragma once

#include <algorithm>
#include <cstdint>
#include <map>
#include <set>
#include <tuple>

namespace inet::ocean {

using Id = uint32_t;
using Window = std::tuple<Id, uint32_t, uint32_t>; // source, boot, window
using Key = std::tuple<Id, uint32_t, uint32_t>; // source, boot, sequence

// The origin advertises a contiguous offer count in each window. Reports
// from multiple sinks describe the union, even if they arrive out of order.
struct Feedback {
    uint32_t offers = 0;
    std::set<uint32_t> receipts;

    bool merge(uint32_t offered, uint32_t ordinal)
    {
        if (!ordinal || ordinal > offered)
            return false;
        offers = std::max(offers, offered);
        return receipts.insert(ordinal).second;
    }

    double ratio() const { return offers ? double(receipts.size()) / offers : 1.; }
};

// The latest timestamp wins. Keep lower IDs on a tie, independent of
// arrival order. Heard-neighbor capacity is independent of candidate rank.
template<typename Table>
void trim(Table& table)
{
    while (table.size() > 32) {
        auto oldest = std::min_element(table.begin(), table.end(), [](const auto& a, const auto& b) {
            if (a.second.stamp != b.second.stamp)
                return a.second.stamp < b.second.stamp;
            return a.first > b.first;
        });
        table.erase(oldest);
    }
}

// Use an integer bound before multiplication. EEDBR reserves the entire
// residual-energy term so a subsequent discharge cannot overflow the hold.
inline bool admitted(unsigned rank, bool energyAware, int64_t slot, int64_t lifetime)
{
    if (rank >= 32 || slot <= 0 || lifetime <= 0)
        return false;
    int64_t slots = energyAware && rank ? (int64_t(1) << rank) + 1 : rank;
    return slots <= (lifetime - 1) / slot;
}

} // namespace inet::ocean

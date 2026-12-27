// SPDX-License-Identifier: LGPL-3.0-or-later
#ifndef ARDORA_OBSERVATORYVI_BACKHAUL_H
#define ARDORA_OBSERVATORYVI_BACKHAUL_H

#include <cstdint>
#include <cstddef>
#include <deque>
#include <stdexcept>
#include <vector>

namespace obvi {

struct Bundle { int site, tick; bool hot; };

// A slot-level store-and-forward approximation; see BACKHAUL.md for its scope.
class Backhaul {
    static constexpr int sites = 2048;
    static constexpr int lifetime = 9;
    static constexpr std::size_t capacity = 8192;
    std::deque<Bundle> queue;
    static constexpr int campaignTicks = 72 * 365;
    // One bit per possible site and campaign tick also suppresses late repeats.
    std::vector<std::uint64_t> seen;
    int nextTick = 0;
    unsigned phase;

  public:
    long expired = 0, vdes = 0, satellite = 0, dropped = 0;

    explicit Backhaul(int seed) : seen((sites * campaignTicks + 63) / 64), phase(static_cast<unsigned>(seed)) {}

    void submit(Bundle b, int vehicle) {
        if (b.site < 0 || b.site >= sites || b.tick < 0 || b.tick >= campaignTicks || b.tick > nextTick || vehicle < 0 || vehicle >= 32)
            throw std::invalid_argument("invalid backhaul observation or vehicle");
        const auto key = static_cast<std::size_t>(b.site) * campaignTicks + static_cast<std::size_t>(b.tick);
        const std::uint64_t bit = std::uint64_t{1} << (key % 64);
        if (seen[key / 64] & bit)
            return;
        seen[key / 64] |= bit;
        if (nextTick - b.tick >= lifetime) {
            // A stale offer cannot be delivered and does not create a queue entry.
            ++expired;
            return;
        }
        if (queue.size() == capacity) {
            ++dropped;
            return;
        }
        queue.push_back(b);
    }

    std::vector<Bundle> flush(int tick) {
        if (tick != nextTick)
            throw std::invalid_argument("backhaul flush must be consecutive, starting at zero");
        ++nextTick;
        // Sample times can arrive out of order, so expiry cannot stop at the head.
        for (auto it = queue.begin(); it != queue.end();) {
            if (tick - it->tick >= lifetime) {
                it = queue.erase(it);
                ++expired;
            }
            else
                ++it;
        }
        // Capacities are scenario assumptions, in complete observations per slot.
        // Terrestrial disruption and satellite passes are independent calendars.
        const unsigned time = static_cast<unsigned>(tick);
        int terrestrial = ((time + phase % 144U) % 144U < 8U) ? 0 : 320;
        int sat = ((time + (phase / 144U) % 6U) % 6U < 2U) ? 240 : 0;
        std::vector<Bundle> delivered;
        const std::size_t available = static_cast<std::size_t>(terrestrial + sat);
        delivered.reserve(queue.size() < available ? queue.size() : available);
        while (!queue.empty() && (terrestrial > 0 || sat > 0)) {
            delivered.push_back(queue.front());
            queue.pop_front();
            if (terrestrial > 0) {
                --terrestrial;
                ++vdes;
            }
            else {
                --sat;
                ++satellite;
            }
        }
        return delivered;
    }

    std::size_t pending() const { return queue.size(); }
};
}
#endif

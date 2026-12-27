// SPDX-License-Identifier: LGPL-3.0-or-later
#include "ardora/applications/observatoryvi/Backhaul.h"
#include <cassert>
#include <iostream>

int main() {
    {
        obvi::Backhaul b(0); // terrestrial closed, satellite open
        b.submit({1, 0, true}, 0);
        b.submit({1, 0, false}, 1);
        auto out = b.flush(0);
        assert(out.size() == 1 && out[0].site == 1 && out[0].hot);
        assert(b.satellite == 1 && b.vdes == 0 && b.pending() == 0);
        b.submit({1, 0, false}, 2);
        assert(b.flush(1).empty() && b.satellite == 1);
    }
    {
        obvi::Backhaul b(0);
        for (int site = 0; site < 400; ++site)
            b.submit({site, 0, false}, 0);
        auto first = b.flush(0);
        assert(first.size() == 240 && b.pending() == 160);
        for (int i = 0; i < 240; ++i)
            assert(first[static_cast<std::size_t>(i)].site == i);
        auto second = b.flush(1);
        assert(second.size() == 160 && b.pending() == 0);
        for (int i = 0; i < 160; ++i)
            assert(second[static_cast<std::size_t>(i)].site == i + 240);
    }
    {
        obvi::Backhaul b(0);
        for (int site = 0; site < 2048; ++site)
            b.submit({site, 0, false}, 0);
        for (int tick = 0; tick <= 8; ++tick) {
            b.flush(tick);
            assert(b.expired == 0);
        }
        assert(b.pending() == 768);
        assert(b.flush(9).empty());
        assert(b.expired == 768 && b.pending() == 0);
    }
    {
        obvi::Backhaul b(8); // both open; terrestrial preferred
        b.submit({1, 0, false}, 31);
        assert(b.flush(0).size() == 1 && b.vdes == 1 && b.satellite == 0);
    }
    {
        obvi::Backhaul b(0);
        long submitted = 0, received = 0;
        for (int tick = 0; tick < 25; ++tick) {
            for (int site = 0; site < 2048; ++site) {
                b.submit({site, tick, (site & 1) != 0}, site % 32);
                ++submitted;
            }
            for (auto item : b.flush(tick)) {
                assert(tick - item.tick < 9);
                assert(item.hot == ((item.site & 1) != 0));
                ++received;
            }
        }
        assert(b.expired > 0 && b.dropped > 0 && b.vdes > 0 && b.satellite > 0);
        assert(received == b.vdes + b.satellite);
        assert(submitted == received + b.expired + b.dropped + static_cast<long>(b.pending()));
        const long before = b.expired;
        b.submit({0, 0, false}, 1); // old duplicate must not increment expiry
        assert(b.expired == before);
        b.submit({0, 1, false}, 1); // another old duplicate
        assert(b.expired == before);
    }
    std::cout << "backhaul tests passed\n";
}

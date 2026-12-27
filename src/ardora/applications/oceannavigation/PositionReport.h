// SPDX-License-Identifier: LGPL-3.0-or-later
#ifndef __ARDORA_POSITIONREPORT_H
#define __ARDORA_POSITIONREPORT_H

#include <cstring>
#include "Navigation.h"

namespace inet::navigation {

// A single trusted source per subscription. Forwarders preserve origin and
// observation time. No peer report is fused into the local navigation state.
struct PositionReport {
    uint64_t origin, sequence;
    double stamp;
    Point location, variance;

    std::vector<uint8_t> encode() const
    {
        std::vector<uint8_t> bytes{1};
        auto append = [&](uint64_t value) {
            for (int i = 56; i >= 0; i -= 8)
                bytes.push_back(value >> i);
        };
        append(origin);
        append(sequence);
        for (double d : {stamp, location.x, location.y, location.z, variance.x, variance.y, variance.z}) {
            uint64_t bits;
            static_assert(sizeof(bits) == sizeof(d) && std::numeric_limits<double>::is_iec559);
            std::memcpy(&bits, &d, sizeof(bits));
            append(bits);
        }
        return bytes;
    }

    bool decode(const std::vector<uint8_t>& bytes)
    {
        if (bytes.size() != 73 || bytes.front() != 1)
            return false;
        size_t pos = 1;
        auto read = [&]() {
            uint64_t value = 0;
            for (int i = 0; i < 8; ++i)
                value = (value << 8) | bytes[pos++];
            return value;
        };
        origin = read();
        sequence = read();
        for (double *field : {&stamp, &location.x, &location.y, &location.z, &variance.x, &variance.y, &variance.z}) {
            uint64_t bits = read();
            std::memcpy(field, &bits, sizeof(bits));
        }
        return origin && sequence && std::isfinite(stamp) && stamp >= 0 && finite(location) && finite(variance) &&
               std::min({variance.x, variance.y, variance.z}) >= 0;
    }
};

inline std::string acceptReport(PositionReport& cache, uint64_t local, double now, const PositionReport& incoming)
{
    if (incoming.origin == local)
        return "echo";
    if (now < incoming.stamp || now - incoming.stamp > 5)
        return "stale";
    if (cache.origin && (cache.origin != incoming.origin || incoming.sequence <= cache.sequence || incoming.stamp <= cache.stamp))
        return "repeated";
    cache = incoming;
    return "accepted";
}

} // namespace inet::navigation
#endif

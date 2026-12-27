// SPDX-License-Identifier: LGPL-3.0-or-later
#pragma once

#include <optional>
#include "ardora/linklayer/janus/JanusHeaderSerializer.h"

namespace inet::janus {

// ANEP-87 A v2 Table XXV. Keep time and sound velocity raw to preserve
// special codes, including "empty" (1023) and "at least 1548 m/s" (255).
struct JanusEnvironmentalRequest
{
    // Bits 23..32 in descending significance. Bit 26 is missing from D-34's pseudo-XML.
    static constexpr int AIS = 64, WMO1 = 32, BATHY = 8, VELO = 1;
    int64_t flags;
    int64_t phy;
    int64_t soundVelocity;
    int64_t time;
    int64_t channel;

    bool supported() const
    {
        // Only BATHY and VELO requests without cargo. XXX (bit 23) is fixed at zero locally.
        return flags != 0 && !(flags & ~(BATHY | VELO));
    }

    uint64_t encode() const
    {
        if (!supported() || phy < 0 || phy > 15 || soundVelocity < 0 || soundVelocity > 255 ||
                time < 0 || time > 1023 || channel < 0 || channel > 3)
            throw cRuntimeError("Unsupported JANUS 008-50 selection or out-of-range field");
        return (flags << 24) | (phy << 20) | (soundVelocity << 12) | (time << 2) | channel;
    }

    static std::optional<JanusEnvironmentalRequest> decode(const Packet& packet)
    {
        auto header = decodeJanusHeader(packet);
        if (!header || packet.hasBitError() || header->getVersion() != 4 || header->getScheduleFlag() ||
                header->getClassUserId() != 8 || header->getApplicationType() != 50 ||
                header->getCrc() != computeJanusCrc(*header))
            return {};
        int64_t data = header->getApplicationData();
        return JanusEnvironmentalRequest{data >> 24, (data >> 20) & 15, (data >> 12) & 255,
                (data >> 2) & 1023, data & 3};
    }
};

} // namespace inet::janus

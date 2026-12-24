// SPDX-License-Identifier: LGPL-3.0-or-later

#ifndef __INET_VDETERASSIGNMENT_H
#define __INET_VDETERASSIGNMENT_H

#include "inet/common/INETDefs.h"
#include "ardora/linklayer/vdes/ter/VdeTerSlotMap.h"

namespace inet::vdes::ter {

// Shared with a cooperating satellite operator when the shore commits a grant.
struct VdeTerDownlinkWindow : public cObject
{
    simtime_t start;
    simtime_t end;

    VdeTerDownlinkWindow(simtime_t start, simtime_t end) : start(start), end(end) {}
};

/**
 * @ingroup maritime_ter
 *
 * Describes a terrestrial grant with separate data and reply maps. Frame validity includes
 * activation and excludes expiry.
 */
struct VdeTerAssignment
{
    uint32_t controller;
    uint32_t vessel;
    uint8_t transmitChannel;
    uint8_t receiveChannel;
    uint8_t linkId;
    int tdmaChannel;
    int64_t activation;
    int64_t expiry;
    bool downlink = false;
    bool broadcast = false;
    bool autonomous = false;
    VdeTerMap dataMap = VdeTerMap::CONTROLLED_SIMPLEX;
    VdeTerMap replyMap = VdeTerMap::CONTROLLED_SIMPLEX;

    bool isActive(int64_t frame) const { return activation <= frame && frame < expiry; }
    bool overlaps(int64_t first, int64_t end) const { return activation < end && first < expiry; }
};

} // namespace inet::vdes::ter

#endif

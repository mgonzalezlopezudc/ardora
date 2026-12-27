// SPDX-License-Identifier: LGPL-3.0-or-later
#ifndef __ARDORA_OCEANSERVICE_H
#define __ARDORA_OCEANSERVICE_H

#include "inet/common/Protocol.h"
#include "inet/common/packet/Packet.h"

namespace inet {

inline const Protocol oceanProtocol("ocean", "Native ocean routing");

// A hold may finish long before the MAC can transmit. Check freshness at
// actual departure and stamp clock frames after any queueing delay.
class IOceanService
{
  public:
    virtual ~IOceanService() = default;
    virtual bool prepareDeparture(Packet *packet) = 0;
    virtual bool clockReady() const = 0;
};

} // namespace inet

#endif

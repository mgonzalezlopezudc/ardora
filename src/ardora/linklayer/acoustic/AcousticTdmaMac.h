// SPDX-License-Identifier: LGPL-3.0-or-later

#ifndef __INET_ACOUSTICTDMAMAC_H
#define __INET_ACOUSTICTDMAMAC_H

#include "ardora/linklayer/acoustic/AcousticSlottedMac.h"

namespace inet {

/**
 * @ingroup maritime_acoustic
 *
 * Restricts transmission to a fixed slot in each cycle. Peers must agree on the epoch, slot
 * duration and cycle size.
 */
class INET_API AcousticTdmaMac : public AcousticSlottedMac
{
  protected:
    int64_t slots = 1;
    int64_t slot = 0;

    virtual void initialize(int stage) override;
    virtual void scheduleAccess() override;
};

} // namespace inet

#endif

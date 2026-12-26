// SPDX-License-Identifier: LGPL-3.0-or-later

#ifndef __INET_ACOUSTICSLOTTEDALOHAMAC_H
#define __INET_ACOUSTICSLOTTEDALOHAMAC_H

#include "ardora/linklayer/acoustic/AcousticSlottedMac.h"

namespace inet {

/**
 * @ingroup maritime_acoustic
 *
 * Contends at common slot boundaries using the no-ACK AckingMac frame format. The model assumes an
 * ideal shared epoch.
 */
class INET_API AcousticSlottedAlohaMac : public AcousticSlottedMac
{
  protected:
    double probability = 1;

    virtual void initialize(int stage) override;
    virtual void scheduleAccess() override;
    virtual bool transmitInSlot() override;
};

} // namespace inet

#endif

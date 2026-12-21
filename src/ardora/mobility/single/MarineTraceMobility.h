// SPDX-License-Identifier: LGPL-3.0-or-later
#ifndef __ARDORA_MARINETRACEMOBILITY_H
#define __ARDORA_MARINETRACEMOBILITY_H

#include "inet/mobility/single/BonnMotionMobility.h"

namespace inet {

class MarineTraceMobility : public BonnMotionMobility
{
  private:
    bool initialUpdatePending = false;
    void startSegment();

  protected:
    void initializePosition() override;
    void handleSelfMessage(cMessage *message) override;
    void move() override;
};

} // namespace inet

#endif

// SPDX-License-Identifier: LGPL-3.0-or-later
#include "ardora/linklayer/acoustic/AcousticSlottedMac.h"

namespace inet {

// A teaching policy: all nodes use the even-numbered slots of a shared grid.
class AlternatingMac : public AcousticSlottedMac
{
  protected:
    void scheduleAccess() override { scheduleSlot(2, 0); }
};

Define_Module(AlternatingMac);

} // namespace inet

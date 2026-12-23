// SPDX-License-Identifier: LGPL-3.0-or-later

#ifndef __INET_VDESCOSITERADIO_H
#define __INET_VDESCOSITERADIO_H

#include "ardora/physicallayer/wireless/ais/AisTunableRadio.h"
#include "ardora/physicallayer/wireless/vdes/IVdesOwnTransmissionState.h"

namespace inet::physicallayer {

/**
 * @ingroup maritime_vdes
 *
 * Checks whether another service on the same equipment impaired a reception before handing the
 * result upward.
 */
class INET_API VdesCoSiteRadio : public AisTunableRadio
{
  private:
    const IVdesOwnTransmissionState *coordinator = nullptr;
    IVdesOwnTransmissionState::Service service;
    simsignal_t coSiteDrop = SIMSIGNAL_NULL;

  protected:
    void observeTraining(const ITransmission *transmission);
    virtual void initialize(int stage) override;
    virtual void endReception(cMessage *timer) override;
};

} // namespace inet::physicallayer

#endif

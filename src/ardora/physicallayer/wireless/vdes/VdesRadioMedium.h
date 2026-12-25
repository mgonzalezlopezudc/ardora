// SPDX-License-Identifier: LGPL-3.0-or-later

#ifndef __INET_VDESRADIOMEDIUM_H
#define __INET_VDESRADIOMEDIUM_H

#include <unordered_map>

#include "inet/physicallayer/wireless/common/medium/RadioMedium.h"

namespace inet::physicallayer {

/**
 * @ingroup maritime_vdes
 *
 * Distinguishes transmissions from the same equipment when choosing potential receivers and
 * interferers.
 */
class INET_API VdesRadioMedium : public RadioMedium
{
  protected:
    mutable std::unordered_map<const IRadio *, const cModule *> radioNodes;

    virtual void initialize(int stage) override;
    const cModule *findRadioNode(const IRadio *radio) const;
    bool usesSameEquipment(const IRadio *receiver, const ITransmission *transmission) const;
    virtual bool isPotentialReceiver(const IRadio *receiver, const ITransmission *transmission) const override;
    virtual bool isInterferingTransmission(const ITransmission *transmission, const IListening *listening) const override;
    virtual bool isInterferingTransmission(const ITransmission *transmission, const IReception *reception) const override;

  public:
    using RadioMedium::receiveSignal;
    virtual void receiveSignal(cComponent *source, simsignal_t signal, cObject *value, cObject *details) override;
};

} // namespace inet::physicallayer

#endif

// SPDX-License-Identifier: LGPL-3.0-or-later

#ifndef __INET_VDESTRANSMISSIONBITS_H
#define __INET_VDESTRANSMISSIONBITS_H

#include "inet/physicallayer/wireless/common/radio/bitlevel/SignalBitModel.h"
#include "ardora/physicallayer/wireless/vdes/VdesPhyMode.h"

namespace inet::physicallayer {

/**
 * @ingroup maritime_vdes
 *
 * Retains the protected input and the bits presented to the symbol mapper.
 * Terrestrial bursts include the training and Link ID labels. Satellite
 * bursts expose only data channel bits, before pilots, stuffing and spreading.
 */
class INET_API VdesTransmissionBits : public TransmissionBitModel
{
  private:
    BitVector information;
    VdesTransmissionBits(const VdesPhyMode& mode, const BitVector& input);
    VdesTransmissionBits(const VdesPhyMode& mode, const BitVector& input, const BitVector& channel);

  public:
    VdesTransmissionBits(const VdesPhyMode& mode, const std::vector<uint8_t>& frame, bool hasLinkPrefix);
    const BitVector& getInformationBits() const { return information; }
};

} // namespace inet::physicallayer

#endif

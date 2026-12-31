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
 * ASM and terrestrial VDE include training and Link ID labels. Satellite VDE
 * bursts expose only data channel bits, before pilots, stuffing and spreading.
 */
class INET_API VdesTransmissionBits : public TransmissionBitModel
{
  private:
    struct Encoding {
        BitVector interleaved;
        BitVector coded;
    };
    static Encoding encodeData(int link, const BitVector& input);

    BitVector information;
    Encoding encoding;
    VdesTransmissionBits(const VdesPhyMode& mode, const BitVector& input);
    VdesTransmissionBits(const VdesPhyMode& mode, const BitVector& input, const Encoding& result);

  public:
    // Encode the six-bit Link ID before scrambling, with the first wire bit at bit 31.
    static uint32_t encodeLinkId(uint8_t linkId);

    VdesTransmissionBits(const VdesPhyMode& mode, const std::vector<uint8_t>& frame, bool hasLinkPrefix);
    // The second encoder branch is absent for uncoded ASM Links 1–3.
    const BitVector& getInterleavedBits() const { return encoding.interleaved; }
    const BitVector& getScramblerInput() const { return encoding.coded; }
    const BitVector& getInformationBits() const { return information; }
};

} // namespace inet::physicallayer

#endif

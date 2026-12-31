// SPDX-License-Identifier: LGPL-3.0-or-later

#ifndef __INET_VDESTRANSMISSIONBITS_H
#define __INET_VDESTRANSMISSIONBITS_H

#include <array>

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
  public:
    // One active branch at the input of the puncturer (Figures 7–8).
    struct ConstituentClock {
        enum class Branch { FIRST, SECOND };
        Branch branch;
        bool feedback; // switch (b) during termination
        std::array<bool, 3> output; // X (selected input), Y0, Y1
        std::array<bool, 3> state; // delays after this clock, newest first
    };
    using ConstituentTrace = std::vector<ConstituentClock>;

  private:
    struct Encoding {
        BitVector interleaved;
        BitVector coded;
    };
    static Encoding encodeData(int link, const BitVector& input, ConstituentTrace *trace);

    BitVector information;
    Encoding encoding;
    VdesTransmissionBits(const VdesPhyMode& mode, const BitVector& input, ConstituentTrace *trace);
    VdesTransmissionBits(const VdesPhyMode& mode, const BitVector& input, const Encoding& result);

  public:
    // Encode the six-bit Link ID before scrambling, with the first wire bit at bit 31.
    static uint32_t encodeLinkId(uint8_t linkId);

    VdesTransmissionBits(const VdesPhyMode& mode, const std::vector<uint8_t>& frame, bool hasLinkPrefix);
    // Optionally append two entries per information clock and one per tail
    // clock. The caller owns the trace and the encoder does not retain it.
    VdesTransmissionBits(const VdesPhyMode& mode, const std::vector<uint8_t>& frame, bool hasLinkPrefix, ConstituentTrace *trace);
    // The second encoder branch is absent for uncoded ASM Links 1–3.
    const BitVector& getInterleavedBits() const { return encoding.interleaved; }
    const BitVector& getScramblerInput() const { return encoding.coded; }
    const BitVector& getInformationBits() const { return information; }
};

} // namespace inet::physicallayer

#endif

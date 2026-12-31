// SPDX-License-Identifier: LGPL-3.0-or-later

#ifndef __INET_VDESTRANSMISSIONBITS_H
#define __INET_VDESTRANSMISSIONBITS_H

#include <array>
#include <string_view>
#include <vector>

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
    // One active constituent clock before puncturing. Data clocks produce
    // two entries (first, second). Each termination clock produces one.
    struct EncoderStep {
        bool second;
        bool feedback;
        std::array<bool, 3> outputs; // X, Y0, Y1
        std::array<bool, 3> state; // D1, D2, D3 after the clock, newest first
    };
    using EncoderTrace = std::vector<EncoderStep>;

    struct Encoding {
        BitVector interleaved;
        BitVector coded;
    };
    // Encode one complete information field before scrambling. Table 4
    // also defines codes for links without a configured radio mode.
    static Encoding encodeData(int link, const BitVector& input, EncoderTrace *trace = nullptr);

  private:
    BitVector information;
    Encoding encoding;
    VdesTransmissionBits(const VdesPhyMode& mode, const BitVector& input, EncoderTrace *trace);
    VdesTransmissionBits(const VdesPhyMode& mode, const BitVector& input, const Encoding& result);

  public:
    // Six active (X, Y0, Y1) triplets, first branch then second.
    using TurboTail = std::array<std::array<bool, 3>, 6>;
    static void appendTurboTail(BitVector& out, std::string_view patternId, const TurboTail& tail);

    // Append the scrambled Link ID in transmission order and return the
    // unmasked Reed–Muller word. All six-bit IDs have a codeword.
    static uint32_t appendLinkId(BitVector& out, unsigned int linkId);

    VdesTransmissionBits(const VdesPhyMode& mode, const std::vector<uint8_t>& frame, bool hasLinkPrefix);
    // If supplied, trace is overwritten during construction and never retained.
    VdesTransmissionBits(const VdesPhyMode& mode, const std::vector<uint8_t>& frame, bool hasLinkPrefix, EncoderTrace *trace);
    // The second encoder branch is absent for uncoded ASM Links 1–3.
    const BitVector& getInterleavedBits() const { return encoding.interleaved; }
    const BitVector& getScramblerInput() const { return encoding.coded; }
    const BitVector& getInformationBits() const { return information; }
};

} // namespace inet::physicallayer

#endif

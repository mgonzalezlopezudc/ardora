// SPDX-License-Identifier: LGPL-3.0-or-later

#ifndef __INET_VDESBASEBAND_H
#define __INET_VDESBASEBAND_H

#include <complex>

#include "ardora/physicallayer/wireless/vdes/VdesTransmissionBits.h"
#include "inet/physicallayer/wireless/common/radio/bitlevel/SignalSymbolModel.h"

namespace inet::physicallayer {

/**
 * @ingroup maritime_vdes
 *
 * Ideal complex envelope for the training, Link ID and data of an ASM or
 * terrestrial VDE burst. Sample zero is the first training symbol centre.
 * Separate ramp traces include both endpoints. The packet model continues
 * to own airtime and received power.
 */
class INET_API VdesBaseband : public TransmissionSymbolModel
{
  public:
    static constexpr int SAMPLES_PER_SYMBOL = 8;
    static constexpr int SPAN_EACH_SIDE = 16;

  private:
    // INET's sample interface stores power in watts, not signed I/Q.
    std::vector<std::complex<double>> envelope;
    std::vector<std::complex<double>> rampUp, rampDown;

  public:
    VdesBaseband(const VdesPhyMode& mode, const VdesTransmissionBits& bits, bool modulateRamp = false);
    const std::vector<std::complex<double>>& getRampUp() const { return rampUp; }
    const std::vector<std::complex<double>>& getRampDown() const { return rampDown; }
    const std::vector<std::complex<double>>& getEnvelope() const { return envelope; }
};

} // namespace inet::physicallayer

#endif

// SPDX-License-Identifier: LGPL-3.0-or-later

#ifndef __INET_AISTRANSMITTER_H
#define __INET_AISTRANSMITTER_H

#include <complex>
#include "inet/physicallayer/wireless/common/radio/bitlevel/SignalSampleModel.h"
#include "inet/physicallayer/wireless/common/base/packetlevel/TransmitterBase.h"

namespace inet::physicallayer {

/**
 * @ingroup maritime_ais
 *
 * Constant-envelope GMSK data samples. INET exposes sample powers in watts.
 * The normalized complex envelope also preserves phase. Ramp time remains
 * in the transmission preamble duration and has no modeled waveform.
 */
class INET_API AisGmskSamples : public TransmissionSampleModel
{
  private:
    std::vector<std::complex<double>> envelope;

  public:
    AisGmskSamples(const std::vector<bool>& levels, int rate, W power);
    const std::vector<std::complex<double>>& getEnvelope() const { return envelope; }
};

/**
 * @ingroup maritime_ais
 *
 * Builds a radio transmission from a framed AIS packet. Encoded length includes the framing
 * overhead that consumes airtime.
 */
class INET_API AisTransmitter : public TransmitterBase
{
  public:
    virtual const ITransmission *createTransmission(const IRadio *radio, const Packet *packet, simtime_t startTime) const override;
};

} // namespace inet::physicallayer

#endif

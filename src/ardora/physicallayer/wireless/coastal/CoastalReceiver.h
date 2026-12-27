// SPDX-License-Identifier: LGPL-3.0-or-later
#ifndef __ARDORA_COASTALRECEIVER_H
#define __ARDORA_COASTALRECEIVER_H

#include <cmath>
#include <stdexcept>

namespace inet {

/**
 * Ideal coherent, uncoded BPSK reference. The entire frame is protected by
 * the same all-bits-correct decision. The 4160 Hz equivalent noise bandwidth
 * defines the conversion from band SNIR to bit energy / noise density.
 * This is a synthetic link abstraction, independent of AcousticPerProfile.
 */
class CoastalReceiver
{
  public:
    static double errorRate(double snirLinear, int frameBytes, bool control, int bitrate = 8000,
                            int carrierHz = 11520, int bandwidthHz = 4160)
    {
        // Data includes two count bytes and twelve overhead bytes. Never
        // apply a fixed-size control curve to a variable-size collection.
        const bool validLength = control ? frameBytes >= 12 && frameBytes <= 64 :
                frameBytes >= 50 && frameBytes <= 590 && (frameBytes - 14) % 36 == 0;
        if (!validLength || bitrate != 8000 || carrierHz != 11520 || bandwidthHz != 4160 ||
                !std::isfinite(snirLinear) || snirLinear < 0)
            throw std::invalid_argument("Unsupported coastal BPSK frame, band, rate or SNIR");
        double ebNo = snirLinear * (double(bandwidthHz) / bitrate);
        double bitError = 0.5 * std::erfc(std::sqrt(ebNo));
        return -std::expm1(8 * frameBytes * std::log1p(-bitError));
    }
};

} // namespace inet

#endif

// SPDX-License-Identifier: LGPL-3.0-or-later
#pragma once

#include <random>
#include <vector>
#include "inet/common/INETDefs.h"

namespace inet::physicallayer {

struct INET_API JanusFrontEnd {
    double noiseColor = 0;  // AR(1) correlation coefficient
    double impulseRate = 0; // events per second
    double impulseRms = 0;  // RMS amplitude conditional on an event
    double gain = 1;
    double agcTarget = 0;  // target frame RMS; zero disables AGC
    double fullScale = 0;  // symmetric clipping level; zero disables clipping
    int adcBits = 0;       // zero disables quantization

    void validate() const;
    // An empty noiseSigma suppresses both background and impulsive noise.
    void apply(std::vector<double>& samples, const std::vector<double>& noiseSigma,
            double sampleRate, std::mt19937& engine) const;
};

} // namespace inet::physicallayer

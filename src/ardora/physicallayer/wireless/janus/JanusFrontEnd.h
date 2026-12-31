// SPDX-License-Identifier: LGPL-3.0-or-later
#pragma once

#include <random>
#include <vector>
#include "inet/common/INETDefs.h"

namespace inet::physicallayer {

struct JanusFrontEndState {
    std::normal_distribution<double> normal, impulse;
    double previous = 0;
    double meanSquare = 0;
    bool initialized = false;
};

struct INET_API JanusFrontEnd {
    double noiseColor = 0;  // AR(1) correlation coefficient
    double impulseRate = 0; // events per second
    double impulseRms = 0;  // RMS amplitude conditional on an event
    double gain = 1;
    double agcTarget = 0;  // target frame RMS; zero disables AGC
    double fullScale = 0;  // symmetric clipping level; zero disables clipping
    int adcBits = 0;       // zero disables quantization

    void validate() const;
    // Streaming operation retains filter memory, Gaussian draws and AGC
    // envelope across arbitrary block boundaries. raw precedes receiver gain.
    void process(std::vector<double>& samples, const std::vector<double>& noiseSigma,
            double sampleRate, std::mt19937& engine, JanusFrontEndState& state,
            std::vector<double>& raw) const;
    // An empty noiseSigma suppresses both background and impulsive noise.
    void apply(std::vector<double>& samples, const std::vector<double>& noiseSigma,
            double sampleRate, std::mt19937& engine) const;

  private:
    void addNoise(std::vector<double>& samples, const std::vector<double>& noiseSigma,
            double sampleRate, std::mt19937& engine, JanusFrontEndState& state) const;
};

} // namespace inet::physicallayer

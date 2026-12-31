// SPDX-License-Identifier: LGPL-3.0-or-later
#include "ardora/physicallayer/wireless/janus/JanusFrontEnd.h"

#include <algorithm>
#include <cmath>

namespace inet::physicallayer {

void JanusFrontEnd::validate() const
{
    if (!std::isfinite(noiseColor) || std::abs(noiseColor) >= 1 ||
            !std::isfinite(impulseRate) || impulseRate < 0 ||
            !std::isfinite(impulseRms) || impulseRms < 0 ||
            !std::isfinite(gain) || gain < 0 ||
            !std::isfinite(agcTarget) || agcTarget < 0 ||
            !std::isfinite(fullScale) || fullScale < 0 ||
            (adcBits != 0 && (adcBits < 2 || adcBits > 24 || fullScale == 0)))
        throw cRuntimeError("Invalid JANUS front-end parameters");
}

void JanusFrontEnd::apply(std::vector<double>& samples, const std::vector<double>& noiseSigma,
        double sampleRate, std::mt19937& engine) const
{
    validate();
    if (!std::isfinite(sampleRate) || sampleRate <= 0 ||
            (!noiseSigma.empty() && noiseSigma.size() != samples.size()))
        throw cRuntimeError("Invalid JANUS front-end sample rate or noise vector");
    for (double sigma : noiseSigma)
        if (!std::isfinite(sigma) || sigma < 0)
            throw cRuntimeError("Invalid JANUS front-end noise deviation");
    for (double sample : samples)
        if (!std::isfinite(sample))
            throw cRuntimeError("Invalid JANUS front-end sample");

    if (!noiseSigma.empty()) {
        std::normal_distribution<double> normal;
        std::normal_distribution<double> impulse;
        std::uniform_real_distribution<double> uniform;
        const bool impulses = impulseRate > 0 && impulseRms > 0;
        const double probability = -std::expm1(-impulseRate / sampleRate);
        const double innovation = std::sqrt(1 - noiseColor * noiseColor);
        double previous = 0;
        for (size_t i = 0; i < samples.size(); ++i) {
            const double white = normal(engine);
            // Initialize in the stationary distribution, including at a frame boundary.
            const double colored = i == 0 ? white : noiseColor * previous + innovation * white;
            previous = colored;
            samples[i] += noiseSigma[i] * colored;
            if (impulses && uniform(engine) < probability)
                samples[i] += impulseRms * impulse(engine);
        }
    }
    if (gain != 1)
        for (double& sample : samples)
            sample *= gain;
    if (agcTarget > 0 && !samples.empty()) {
        double peak = 0;
        for (double sample : samples)
            peak = std::max(peak, std::abs(sample));
        if (peak > 0) {
            double sum = 0;
            for (double sample : samples) {
                const double scaled = sample / peak;
                sum += scaled * scaled;
            }
            const double scale = (agcTarget / peak) / std::sqrt(sum / samples.size());
            for (double& sample : samples)
                sample *= scale;
        }
    }
    if (fullScale > 0) {
        const double levels = adcBits ? std::ldexp(1.0, adcBits - 1) - 1 : 0;
        for (double& sample : samples) {
            sample = std::clamp(sample, -fullScale, fullScale);
            if (adcBits)
                sample = std::round(sample / fullScale * levels) / levels * fullScale;
        }
    }
}

} // namespace inet::physicallayer

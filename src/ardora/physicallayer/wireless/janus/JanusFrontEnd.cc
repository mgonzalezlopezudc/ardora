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

static void quantize(std::vector<double>& samples, double fullScale, int adcBits)
{
    if (fullScale > 0) {
        const double levels = adcBits ? std::ldexp(1.0, adcBits - 1) - 1 : 0;
        for (double& sample : samples) {
            sample = std::clamp(sample, -fullScale, fullScale);
            if (adcBits)
                sample = std::round(sample / fullScale * levels) / levels * fullScale;
        }
    }
}

void JanusFrontEnd::apply(std::vector<double>& samples, const std::vector<double>& noiseSigma,
        double sampleRate, std::mt19937& engine) const
{
    JanusFrontEndState state;
    addNoise(samples, noiseSigma, sampleRate, engine, state);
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
    quantize(samples, fullScale, adcBits);
}

void JanusFrontEnd::addNoise(std::vector<double>& samples, const std::vector<double>& noiseSigma,
        double sampleRate, std::mt19937& engine, JanusFrontEndState& state) const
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
        std::uniform_real_distribution<double> uniform;
        const bool impulses = impulseRate > 0 && impulseRms > 0;
        const double probability = -std::expm1(-impulseRate / sampleRate);
        const double innovation = std::sqrt(1 - noiseColor * noiseColor);

        for (size_t i = 0; i < samples.size(); ++i) {
            const double white = state.normal(engine);
            const double colored = !state.initialized ? white : noiseColor * state.previous + innovation * white;
            state.previous = colored;
            state.initialized = true;
            samples[i] += noiseSigma[i] * colored;
            if (impulses && uniform(engine) < probability)
                samples[i] += impulseRms * state.impulse(engine);
        }
    }
}

void JanusFrontEnd::process(std::vector<double>& samples, const std::vector<double>& noiseSigma,
        double sampleRate, std::mt19937& engine, JanusFrontEndState& state, std::vector<double>& raw) const
{
    addNoise(samples, noiseSigma, sampleRate, engine, state);
    raw = samples;
    // A causal power estimate with a 10 ms attack and 100 ms release.
    const double attack = -std::expm1(-100 / sampleRate);
    const double release = -std::expm1(-10 / sampleRate);
    for (double& value : samples) {
        value *= gain;
        if (agcTarget > 0) {
            const double power = value * value;
            state.meanSquare += (power - state.meanSquare) * (power > state.meanSquare ? attack : release);
            value *= agcTarget / std::sqrt(std::max(state.meanSquare, 1e-30));
        }
    }
    quantize(samples, fullScale, adcBits);
}

} // namespace inet::physicallayer

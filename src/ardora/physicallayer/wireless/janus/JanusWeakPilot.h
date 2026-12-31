// SPDX-License-Identifier: LGPL-3.0-or-later
#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <complex>
#include <vector>

#include "ardora/physicallayer/wireless/janus/JanusSamples.h"
#include "ardora/physicallayer/wireless/janus/JanusCargo.h"

namespace inet::physicallayer {

// Search the known pilot independently of the energy-ranked acquisition.
// This stationary-channel fallback allows an unknown common carrier phase.
// maxOnset is inclusive, in receiver samples. A zero hits count means failure.
template<typename Project>
JanusSampleResult janusWeakPilotSearch(const std::vector<double>& x,
        const JanusSampleOptions& options, int maxOnset, Project project, int minOnset = 0)
{
    using Complex = std::complex<double>;
    constexpr int n = janus::preambleChips;
    const auto grid = options.grid;
    const int chip = grid.chipSize();
    if (maxOnset < 0 || x.size() < size_t(n * chip))
        return {};
    maxOnset = std::min(maxOnset, int(x.size()) - n * chip);
    std::array<double, n> omega;
    for (int k = 0; k < n; ++k)
        omega[k] = 2 * M_PI * (grid.firstBin + janus::janusPreambleBin(k)) / janusSamplesPerChip;

    JanusSampleResult best;
    double bestScore = 0;
    const int hop = chip / 3;
    minOnset = std::clamp(minOnset, 0, maxOnset);
    const double rateStep = 1. / (4. * n * (grid.firstBin + 25) * grid.multiplier);
    const int rateRadius = options.compensate ? int(std::ceil(.00125 / rateStep)) : 0;
    const int scaleLimit = options.compensate ? 8 : 0;
    for (int start = minOnset; start <= maxOnset + hop / 2; start += hop) {
        for (int s = -scaleLimit; s <= scaleLimit; ++s) {
            const double scale = 1 + .0025 * s;
            if (start + n * chip / scale > x.size())
                continue;
            std::array<Complex, n> tones;
            double power = 0;
            for (int k = 0; k < n; ++k) {
                tones[k] = project(x, start + k * chip / scale, scale, janus::janusPreambleBin(k), grid);
                power += std::norm(tones[k]);
            }
            if (!(power > 0))
                continue;
            const int lags = 10;
            const double lagStep = double(hop) / (2 * lags);
            for (int r = -rateRadius; r <= rateRadius; ++r) {
                const double drift = r * rateStep;
                std::array<Complex, n> rotated, advance;
                for (int k = 0; k < n; ++k) {
                    rotated[k] = tones[k] * std::polar(1., omega[k] * (-lags * lagStep - (k + .5) * chip * drift));
                    advance[k] = std::polar(1., omega[k] * lagStep);
                }
                for (int l = -lags; l <= lags; ++l) {
                    Complex sum = 0;
                    for (int k = 0; k < n; ++k) {
                        sum += rotated[k];
                        rotated[k] *= advance[k];
                    }
                    const double onset = start + l * lagStep / scale;
                    const double score = std::norm(sum) / (n * power);
                    if (onset >= 0 && onset <= maxOnset && score > bestScore) {
                        bestScore = score;
                        best.onset = onset;
                        best.scale = scale * (1 + drift);
                    }
                }
            }
        }
    }
    if (bestScore < .36)
        return {};
    // Reproject at the selected clock and refine the two phase slopes.
    for (int pass = 0; pass < 2; ++pass) {
        std::array<Complex, n> tones;
        for (int k = 0; k < n; ++k)
            tones[k] = project(x, best.onset + k * chip / best.scale, best.scale, janus::janusPreambleBin(k), grid);
        double score = -1, lag = 0, drift = 0;
        const double lagStep = pass ? .25 : 2.;
        const double step = rateStep / (pass ? 16 : 4);
        for (int r = options.compensate ? -6 : 0; r <= (options.compensate ? 6 : 0); ++r) {
            const double d = r * step;
            for (int l = -8; l <= 8; ++l) {
                Complex sum = 0;
                for (int k = 0; k < n; ++k)
                    sum += tones[k] * std::polar(1., omega[k] * (l * lagStep - (k + .5) * chip * d));
                if (std::norm(sum) > score) {
                    score = std::norm(sum);
                    lag = l * lagStep;
                    drift = d;
                }
            }
        }
        best.onset += lag / best.scale;
        best.scale *= 1 + drift;
    }
    if (best.onset < 0 || best.onset > maxOnset || best.onset + n * chip / best.scale > x.size())
        return {};
    Complex sum = 0;
    double power = 0;
    std::array<int, 4> hits{};
    for (int k = 0; k < n; ++k) {
        const double start = best.onset + k * chip / best.scale;
        const int bin = janus::janusPreambleBin(k);
        const Complex expected = project(x, start, best.scale, bin, grid);
        const Complex other = project(x, start, best.scale, bin ^ 1, grid);
        sum += expected;
        power += std::norm(expected);
        if (std::norm(expected) > std::norm(other)) {
            ++best.hits;
            ++hits[k / 8];
        }
    }
    best.coherence = power > 0 ? std::norm(sum) / (n * power) : 0;
    if (best.coherence < .48 || best.hits < 22 || *std::min_element(hits.begin(), hits.end()) < 4)
        return {};
    best.quality = best.coherence;
    best.finalScale = best.scale;
    return best;
}

} // namespace inet::physicallayer

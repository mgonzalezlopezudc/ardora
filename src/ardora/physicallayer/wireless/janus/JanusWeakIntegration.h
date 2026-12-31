// SPDX-License-Identifier: LGPL-3.0-or-later
#pragma once

#include <algorithm>
#include <cmath>
#include <complex>
#include <vector>

#include "ardora/physicallayer/wireless/janus/JanusCargo.h"
#include "ardora/physicallayer/wireless/janus/JanusSamples.h"

namespace inet::physicallayer {

// Stationary-channel coherent detector. Both possible tone projections
// contribute to a phase reference, so the coded bits need not be known.
// A residual clock error rotates that reference by frequency and time; fit
// both slopes over the complete block before forming the signed metrics.
template<typename Project>
std::vector<double> janusWeakMetrics(const std::vector<double>& x, double onset, double scale,
        JanusSampleGrid grid, int firstChip, int count, Project project)
{
    using Complex = std::complex<double>;
    if (count <= 0 || firstChip < 0 || !(scale > 0) || !std::isfinite(scale) || !std::isfinite(onset))
        return {};
    grid.validate();
    const int chip = grid.chipSize();
    struct Pair { Complex zero, one; double omega; };
    std::vector<Pair> pairs;
    pairs.reserve(count);
    for (int i = 0; i < count; ++i) {
        const double start = onset + (double(firstChip) + i) * chip / scale;
        if (start < 0 || start + (chip - 1) / scale >= x.size())
            return {};
        const int bin = 2 * janus::janusTonePair(firstChip + i);
        const double omega = 2 * M_PI * (grid.firstBin + bin) / janusSamplesPerChip;
        pairs.push_back({project(x, start, scale, bin, grid), project(x, start, scale, bin + 1, grid), omega});
    }

    const double spacing = 2 * M_PI / janusSamplesPerChip;
    double best = -1, lag = 0, drift = 0;
    auto search = [&](double lagStep, int lags, double rateStep, int rates) {
        const double centerLag = lag, centerRate = drift;
        std::vector<Complex> zero(count), one(count), advance0(count), advance1(count);
        for (int r = -rates; r <= rates; ++r) {
            const double rate = centerRate + r * rateStep;
            for (int i = 0; i < count; ++i) {
                const double shift = centerLag - lags * lagStep - (i + .5) * chip * rate;
                zero[i] = pairs[i].zero * std::polar(1., pairs[i].omega * shift);
                one[i] = pairs[i].one * std::polar(1., (pairs[i].omega + spacing) * shift);
                advance0[i] = std::polar(1., pairs[i].omega * lagStep);
                advance1[i] = std::polar(1., (pairs[i].omega + spacing) * lagStep);
            }
            for (int l = -lags; l <= lags; ++l) {
                Complex sum = 0;
                for (int i = 0; i < count; ++i) {
                    sum += zero[i] + one[i];
                    zero[i] *= advance0[i];
                    one[i] *= advance1[i];
                }
                if (std::norm(sum) > best) {
                    best = std::norm(sum);
                    lag = centerLag + l * lagStep;
                    drift = rate;
                }
            }
        }
    };
    const double rateStep = 1. / (4. * count * (grid.firstBin + 25) * grid.multiplier);
    search(3, 20, rateStep, 32);
    search(.25, 8, rateStep / 8, 6);

    Complex reference = 0;
    std::vector<Complex> difference;
    difference.reserve(count);
    for (int i = 0; i < count; ++i) {
        const double shift = lag - (i + .5) * chip * drift;
        const auto zero = pairs[i].zero * std::polar(1., pairs[i].omega * shift);
        const auto one = pairs[i].one * std::polar(1., (pairs[i].omega + spacing) * shift);
        reference += zero + one;
        difference.push_back(one - zero);
    }
    reference = std::conj(reference) / (std::abs(reference) + 1e-30);
    std::vector<double> metrics;
    metrics.reserve(count);
    for (const auto& value : difference)
        metrics.push_back(std::real(value * reference));
    return metrics;
}

} // namespace inet::physicallayer

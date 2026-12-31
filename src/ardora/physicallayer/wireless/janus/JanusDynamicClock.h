// SPDX-License-Identifier: LGPL-3.0-or-later
#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <complex>
#include <vector>

#include "ardora/physicallayer/wireless/janus/JanusCargo.h"
#include "ardora/physicallayer/wireless/janus/JanusSamples.h"

namespace inet::physicallayer {

struct JanusChipTime {
    double start;
    double rate;
    int polarity;
};

// Track arrival time on a quarter-sample lattice. A state ends a four-chip
// segment with a given delay and delay increment. Retain the best predecessor
// for each state and bound the number of paths kept at a segment boundary.
// The rate can evolve throughout the frame without a prescribed period.
template<typename Project>
std::vector<JanusChipTime> janusDynamicClock(const std::vector<double>& x, double onset,
        double scale, JanusSampleGrid grid, int count, Project project)
{
    using Complex = std::complex<double>;
    constexpr int chip = janusSamplesPerChip;
    constexpr int width = 4;
    constexpr int survivors = 192;
    if (grid.multiplier != 1 || count < janus::baselineChips || count > 1024 || count % width ||
            x.size() < size_t(count * (chip - 5)) || !(scale > .95 && scale < 1.05))
        return {};
    struct State {
        int delay, increment, previous, polarity;
        double score;
    };
    struct Pair { Complex zero, one; };
    std::vector<std::vector<State>> paths;
    const int origin = std::lround(onset);
    const int initial = std::clamp(int(std::round(4 * width * chip * (1 / scale - 1))), -56, 56);
    double energy = 0;
    const int begin = std::max(origin, 0);
    const int end = std::min(int(x.size()), begin + janus::preambleChips * chip);
    for (int i = begin; i < end; ++i)
        energy += x[i] * x[i];
    if (!(energy > 0))
        return {};
    const double normalizer = 1 / std::sqrt(energy / (end - begin) * chip);
    for (int first = 0; first < count; first += width) {
        const int radius = 3 + first / 16;
        std::vector<std::array<Pair, width>> cache(2 * radius + 1);
        std::vector<bool> ready(cache.size());
        std::array<int, width> bins;
        for (int i = 0; i < width; ++i)
            bins[i] = 2 * janus::janusTonePair(first + i);
        std::vector<State> next;
        auto extend = [&](int lag, int increment, int previous, int polarity, double score) {
            // Cache nominal projections at quarter-chip spacing. Correct
            // their phase analytically for the residual midpoint shift.
            const int cell = std::clamp(int(std::round((lag + .5 * increment) / chip)), -radius, radius);
            auto& block = cache[cell + radius];
            if (!ready[cell + radius]) {
                for (int i = 0; i < width; ++i) {
                    const double time = origin + (first + i) * chip + cell * (chip / 4);
                    block[i] = {project(x, time, 1, bins[i], grid), project(x, time, 1, bins[i] + 1, grid)};
                }
                ready[cell + radius] = true;
            }
            for (int i = 0; i < width; ++i) {
                const double shift = .25 * (lag + (i + .5) * increment / width - cell * chip);
                const double phase = 2 * M_PI * shift / chip;
                const int bin = grid.firstBin + bins[i];
                const double zero = polarity * std::real(block[i].zero * std::polar(1., bin * phase));
                const double one = polarity * std::real(block[i].one * std::polar(1., (bin + 1) * phase));
                const double evidence = first < janus::preambleChips ?
                        (janus::janusPreambleBin(first + i) == bins[i] ? zero : one) : std::max(zero, one);
                score += evidence * normalizer;
            }
            next.push_back({lag + increment, increment, previous, polarity, score});
        };
        if (first == 0) {
            // Reflections can reverse the pressure sign. Preserve polarity
            // along the entire candidate path.
            for (int lag = -320; lag <= 320; lag += 2)
                for (int step = -32; step <= 32; step += 2)
                    for (int polarity : {-1, 1})
                        extend(lag, initial + step, -1, polarity, 0);
        }
        else {
            for (size_t j = 0; j < paths.back().size(); ++j) {
                const auto& prior = paths.back()[j];
                for (int change = -4; change <= 4; ++change) {
                    const int increment = prior.increment + change;
                    if (std::abs(increment) <= 64)
                        extend(prior.delay, increment, j, prior.polarity, prior.score - .07 * change * change);
                }
            }
        }
        if (next.empty())
            return {};
        std::sort(next.begin(), next.end(), [](const State& a, const State& b) {
            if (a.delay != b.delay)
                return a.delay < b.delay;
            if (a.increment != b.increment)
                return a.increment < b.increment;
            if (a.polarity != b.polarity)
                return a.polarity < b.polarity;
            return a.score > b.score;
        });
        next.erase(std::unique(next.begin(), next.end(), [](const State& a, const State& b) {
            return a.delay == b.delay && a.increment == b.increment && a.polarity == b.polarity;
        }), next.end());
        const int retain = std::min(survivors, int(next.size()));
        std::partial_sort(next.begin(), next.begin() + retain, next.end(),
                [](const State& a, const State& b) { return a.score > b.score; });
        paths.emplace_back(next.begin(), next.begin() + retain);
    }
    std::vector<JanusChipTime> times(count);
    int index = 0;
    for (int block = int(paths.size()) - 1; block >= 0; --block) {
        const auto& state = paths[block][index];
        const double duration = chip + state.increment / (4. * width);
        for (int i = 0; i < width; ++i) {
            const double start = origin + block * width * chip + .25 * (state.delay - state.increment) + i * duration;
            times[block * width + i] = {start, chip / duration, state.polarity};
        }
        index = state.previous;
    }
    if (times.back().start + (chip - 1) / times.back().rate >= x.size())
        return {};
    return times;
}

} // namespace inet::physicallayer

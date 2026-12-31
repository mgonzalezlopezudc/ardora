// SPDX-License-Identifier: LGPL-3.0-or-later
#pragma once

#include <algorithm>
#include <cmath>
#include <vector>

namespace inet::physicallayer {

// Jointly fit a small set of pilot replicas by orthogonal matching pursuit.
// A strict sum-of-absolute-ratios bound makes the causal inverse stable even
// when the delayed paths reinforce one another at some frequencies.
inline std::vector<double> janusSparseEqualizeMultiple(const std::vector<double>& aligned,
        const std::vector<double>& pilot, int chipSize, int maxEchoes)
{
    const int begin = 2 * chipSize;
    const int n = int(pilot.size()) - begin - chipSize / 4;
    auto sample = [&](int i, int lag) { return pilot[i - lag]; };
    double yy = 0, best = 0;
    int direct = 0;
    for (int i = begin; i < begin + n; ++i)
        yy += aligned[i] * aligned[i];
    for (int lag = -chipSize / 4; lag <= chipSize / 4; ++lag) {
        double dot = 0, energy = 0;
        for (int i = begin; i < begin + n; ++i) {
            const double p = sample(i, lag);
            dot += aligned[i] * p;
            energy += p * p;
        }
        const double score = energy > 0 ? dot * dot / energy : 0;
        if (score > best) {
            best = score;
            direct = lag;
        }
    }
    if (best <= 0)
        return aligned;
    std::vector<int> lags{direct};
    std::vector<double> dots(1), gains(1);
    std::vector<std::vector<double>> inverse(1, std::vector<double>(1));
    double directEnergy = 0;
    for (int i = begin; i < begin + n; ++i) {
        const double p = sample(i, direct);
        dots[0] += aligned[i] * p;
        directEnergy += p * p;
    }
    if (directEnergy <= 1e-12)
        return aligned;
    inverse[0][0] = 1 / directEnergy;
    gains[0] = dots[0] / directEnergy;
    for (int path = 0; path < std::min(maxEchoes, 8); ++path) {
        int chosen = 0;
        bool found = false;
        double bestScore = 0, chosenDot = 0, chosenOrthEnergy = 0;
        std::vector<double> chosenProjection;
        for (int delay = std::max(2, chipSize / 12); delay <= 2 * chipSize; ++delay) {
            const int lag = direct + delay;
            if (lag > begin)
                break;
            if (std::find(lags.begin(), lags.end(), lag) != lags.end())
                continue;
            double dot = 0, energy = 0;
            std::vector<double> cross(lags.size(), 0), projection(lags.size(), 0);
            for (int i = begin; i < begin + n; ++i) {
                const double p = sample(i, lag);
                dot += aligned[i] * p;
                energy += p * p;
                for (size_t j = 0; j < lags.size(); ++j)
                    cross[j] += p * sample(i, lags[j]);
            }
            for (size_t j = 0; j < lags.size(); ++j)
                for (size_t k = 0; k < lags.size(); ++k)
                    projection[j] += inverse[j][k] * cross[k];
            double orthEnergy = energy, orthDot = dot;
            for (size_t j = 0; j < lags.size(); ++j) {
                orthEnergy -= cross[j] * projection[j];
                orthDot -= cross[j] * gains[j];
            }
            const double score = orthEnergy > 1e-12 * energy ? orthDot * orthDot / orthEnergy : 0;
            if (score > bestScore) {
                chosen = lag;
                found = true;
                bestScore = score;
                chosenDot = dot;
                chosenOrthEnergy = orthEnergy;
                chosenProjection = projection;
            }
        }
        if (!found)
            break;
        double explained = 0;
        for (size_t j = 0; j < gains.size(); ++j)
            explained += gains[j] * dots[j];
        const double noise = std::max(0.0, (yy - explained - bestScore) / (n - int(lags.size()) - 1));
        if (bestScore < 3.8 * 3.8 * noise)
            break;
        const size_t count = lags.size();
        const double lastGain = (chosenDot - [&]() {
            double v = 0;
            for (size_t j = 0; j < count; ++j)
                v += chosenProjection[j] * dots[j];
            return v;
        }()) / chosenOrthEnergy;
        auto nextGains = gains;
        for (size_t j = 0; j < count; ++j)
            nextGains[j] -= chosenProjection[j] * lastGain;
        nextGains.push_back(lastGain);
        if (std::abs(nextGains[0]) < 1e-12 || std::abs(lastGain / nextGains[0]) < .15)
            break;
        double totalRatio = 0;
        for (size_t j = 1; j < nextGains.size(); ++j)
            totalRatio += std::abs(nextGains[j] / nextGains[0]);
        if (totalRatio > .85)
            break;
        for (size_t j = 0; j < count; ++j) {
            for (size_t k = 0; k < count; ++k)
                inverse[j][k] += chosenProjection[j] * chosenProjection[k] / chosenOrthEnergy;
            inverse[j].push_back(-chosenProjection[j] / chosenOrthEnergy);
        }
        inverse.emplace_back(count + 1, 0);
        for (size_t j = 0; j < count; ++j)
            inverse[count][j] = -chosenProjection[j] / chosenOrthEnergy;
        inverse[count][count] = 1 / chosenOrthEnergy;
        lags.push_back(chosen);
        dots.push_back(chosenDot);
        gains = nextGains;
    }
    auto output = aligned;
    for (size_t i = 0; i < output.size(); ++i)
        for (size_t j = 1; j < lags.size(); ++j) {
            const int delay = lags[j] - direct;
            if (i >= size_t(delay))
                output[i] -= gains[j] / gains[0] * output[i - delay];
        }
    return output;
}

// Fit a direct path and one delayed, signed replica using only the known
// preamble. The input and pilot share the nominal sample grid; acquisition
// need only place the direct path within a quarter chip of sample zero.
// A causal inverse removes the replica without requiring data decisions.
// The two-chip delay limit and gain bound keep the search and inverse bounded.
inline std::vector<double> janusSparseEqualize(const std::vector<double>& aligned,
        const std::vector<double>& pilot, int chipSize, int maxEchoes = 1)
{
    if (maxEchoes <= 0 || chipSize < 4 || pilot.size() < size_t(8 * chipSize) || aligned.size() < pilot.size())
        return aligned;
    if (maxEchoes > 1)
        return janusSparseEqualizeMultiple(aligned, pilot, chipSize, maxEchoes);
    const int n = int(pilot.size()) - 2 * chipSize - chipSize / 4;
    // Use the same observation interval for every lag, avoiding edge bias.
    const int begin = 2 * chipSize;
    auto value = [&](int i, int lag) { return pilot[i - lag]; };
    double yy = 0;
    for (int i = begin; i < begin + n; ++i)
        yy += aligned[i] * aligned[i];
    int direct = 0;
    double directDot = 0, directEnergy = 0, best = 0;
    for (int lag = -chipSize / 4; lag <= chipSize / 4; ++lag) {
        double dot = 0, energy = 0;
        for (int i = begin; i < begin + n; ++i) {
            const double p = value(i, lag);
            dot += aligned[i] * p;
            energy += p * p;
        }
        const double score = energy > 0 ? dot * dot / energy : 0;
        if (score > best) {
            best = score;
            direct = lag;
            directDot = dot;
            directEnergy = energy;
        }
    }
    if (directEnergy <= 0)
        return aligned;
    int echo = 0;
    double echoDot = 0, echoEnergy = 0, cross = 0;
    best = 0;
    for (int delay = std::max(2, chipSize / 12); delay <= 2 * chipSize; ++delay) {
        const int lag = direct + delay;
        if (lag > begin)
            break;
        double dot = 0, energy = 0, coupling = 0;
        for (int i = begin; i < begin + n; ++i) {
            const double p = value(i, lag);
            dot += aligned[i] * p;
            energy += p * p;
            coupling += p * value(i, direct);
        }
        const double orthEnergy = energy - coupling * coupling / directEnergy;
        const double orthDot = dot - coupling * directDot / directEnergy;
        const double score = orthEnergy > 1e-12 ? orthDot * orthDot / orthEnergy : 0;
        if (score > best) {
            best = score;
            echo = delay;
            echoDot = dot;
            echoEnergy = energy;
            cross = coupling;
        }
    }
    const double determinant = directEnergy * echoEnergy - cross * cross;
    if (!echo || determinant <= 1e-12)
        return aligned;
    const double directGain = (directDot * echoEnergy - echoDot * cross) / determinant;
    const double echoGain = (echoDot * directEnergy - directDot * cross) / determinant;
    // Account for noise and the many candidate delays before accepting a path.
    const double noise = std::max(0.0, (yy - directGain * directDot - echoGain * echoDot) / (n - 2));
    const double variance = noise * directEnergy / determinant;
    if (std::abs(echoGain) < 3.8 * std::sqrt(variance) || std::abs(directGain) < 1e-12)
        return aligned;
    const double ratio = echoGain / directGain;
    if (std::abs(ratio) < .15 || std::abs(ratio) > .85)
        return aligned;
    auto output = aligned;
    for (size_t i = echo; i < output.size(); ++i)
        output[i] -= ratio * output[i - echo];
    return output;
}

} // namespace inet::physicallayer

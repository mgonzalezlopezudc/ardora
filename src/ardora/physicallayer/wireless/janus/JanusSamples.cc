// SPDX-License-Identifier: LGPL-3.0-or-later

#include <array>
#include "ardora/linklayer/janus/JanusAnnexD.h"
#include <complex>

#include "ardora/physicallayer/wireless/janus/JanusCargo.h"
#include "ardora/physicallayer/wireless/janus/JanusRealFft.h"
#include "ardora/physicallayer/wireless/janus/JanusSamples.h"
#include "ardora/physicallayer/wireless/janus/JanusSparseChannel.h"
#include "ardora/physicallayer/wireless/janus/JanusDynamicClock.h"
#include "ardora/physicallayer/wireless/janus/JanusWeakIntegration.h"
#include "ardora/physicallayer/wireless/janus/JanusWeakPilot.h"
#include "inet/common/checksum/Checksum.h"

namespace inet::physicallayer {

namespace {

using Samples = std::vector<double>;
using Complex = std::complex<double>;
using Spectrum = std::vector<Complex>;
// Two samples per Fourier bin in the coarse acquisition grid. Reuse
// nominal oscillators on stretched chips because each base period repeats.
const auto oscillators = [] {
    std::array<std::array<Complex, janusSamplesPerChip>, 300> table;
    for (int k = 0; k < 300; ++k)
        for (int j = 0; j < janusSamplesPerChip; ++j)
            table[k][j] = std::polar(1.0, -M_PI * k * j / janusSamplesPerChip);
    return table;
}();

// Cubic interpolation maintains passband amplitude better than linear interpolation.
double sample(const Samples& x, double time)
{
    if (time < 0 || time >= x.size())
        return 0;
    const size_t i = time;
    if (i == 0 || i + 2 >= x.size())
        return x[i];
    const double a = time - i;
    const double p = x[i-1], q = x[i], r = x[i+1], s = x[i+2];
    return q + 0.5*a*(r-p + a*(2*p-5*q+4*r-s + a*(3*(q-r)+s-p)));
}

struct Match {
    Complex first, last;
    double power() const { return std::norm(first + last); }
};

Match correlate(const Samples& x, double start, double scale, int bin, JanusSampleGrid grid)
{
    const int chip = grid.chipSize();
    Match m;
    for (int j = 0; j < chip; ++j)
        (j < chip / 2 ? m.first : m.last) += sample(x, start + j / scale) * oscillators[2*(grid.firstBin + bin)][j % janusSamplesPerChip];
    return m;
}

struct PhaseSlope {
    JanusSampleGrid grid;
    Complex cross;
    double sum = 0;
    int count = 0;

    void add(const Match& match, int bin)
    {
        cross += match.last * std::conj(match.first);
        sum += grid.firstBin + bin;
        ++count;
    }

    double error(double limit) const
    {
        const double drift = std::arg(cross) * count / (M_PI * grid.multiplier * sum);
        return std::clamp(drift, -limit, limit);
    }
};

// A tile covers 256 onset hops and up to 200 further hops for the
// Doppler-stretched preamble. Both search stages reuse its periodograms.
struct PilotTile {
    const Samples& x;
    JanusSampleGrid grid;
    int base;
    int projections = 0;
    std::vector<double> cache = std::vector<double>((256 + 200) * 300, -1);

    double evaluate(int start, double scale)
    {
        const int chip = grid.chipSize();
        const int hop = chip / 6;
        double power = 0;
        for (int i = 0; i < janus::preambleChips; ++i) {
            const int offset = start + hop * int(std::nearbyint(i * chip / (hop * scale)));
            const int bin = std::nearbyint(2 * (grid.firstBin + janus::janusPreambleBin(i)) * scale);
            const int window = offset + (chip - janusSamplesPerChip) / 2;
            if (window > int(x.size()) - janusSamplesPerChip) {
                power = 0;
                break;
            }
            double& score = cache[((offset-base)/hop)*300 + bin];
            if (score < 0) {
                ++projections;
                Complex sum = 0;
                double energy = 0;
                for (int j = 0; j < janusSamplesPerChip; ++j) {
                    const double value = x[window+j];
                    sum += value * oscillators[bin][j];
                    energy += value * value;
                }
                score = energy > 0 ? 2 * std::norm(sum) / (janusSamplesPerChip * energy) : 0;
            }
            power += score;
        }
        return power;
    }
};

// Project directly on the receiver grid. The +1 convention matches the
// transmitter and removes the frequency-dependent initial phase.
Complex project(const Samples& x, double start, double scale, int bin, JanusSampleGrid grid)
{
    const int first = std::max(0., std::ceil(start));
    const int last = std::min(double(x.size()), std::ceil(start + grid.chipSize() / scale));
    const double omega = -2 * M_PI * (grid.firstBin + bin) / janusSamplesPerChip;
    const auto step = std::polar(1., omega * scale);
    auto phase = std::polar(1., omega * ((first - start) * scale + 1));
    Complex sum = 0;
    for (int i = first; i < last; ++i) {
        sum += x[i] * phase;
        phase *= step;
    }
    return sum;
}

// For small residual errors, a timing offset rotates each matched tone
// according to its frequency. Rate error also accumulates with elapsed
// time. Search those two slopes jointly, allowing an unknown common phase.
void alignPilot(const Samples& x, const JanusSampleOptions& options, JanusSampleResult& lock)
{
    constexpr int n = janus::preambleChips;
    const auto grid = options.grid;
    const int chip = grid.chipSize();
    std::array<Complex, n> tones;
    std::array<double, n> omega;
    for (int k = 0; k < n; ++k) {
        const int bin = janus::janusPreambleBin(k);
        tones[k] = project(x, lock.onset + k * chip / lock.scale, lock.scale, bin, grid);
        omega[k] = 2 * M_PI * (grid.firstBin + bin) / janusSamplesPerChip;
    }
    double best = 0, lag = 0, drift = 0;
    auto search = [&](double lagStep, int lags, double rateStep, int steps) {
        const double centerLag = lag, centerRate = drift;
        for (int i = -steps; i <= steps; ++i) {
            const double rate = centerRate + i * rateStep;
            std::array<Complex, n> rotated, advance;
            for (int k = 0; k < n; ++k) {
                const double shift = centerLag - lags * lagStep - (k + .5) * chip * rate;
                rotated[k] = tones[k] * std::polar(1., omega[k] * shift);
                advance[k] = std::polar(1., omega[k] * lagStep);
            }
            for (int j = -lags; j <= lags; ++j) {
                Complex sum = 0;
                for (int k = 0; k < n; ++k) {
                    sum += rotated[k];
                    rotated[k] *= advance[k];
                }
                if (std::norm(sum) > best) {
                    best = std::norm(sum);
                    lag = centerLag + j * lagStep;
                    drift = rate;
                }
            }
        }
    };
    const double rateStep = 1. / (4. * n * (grid.firstBin + 25) * grid.multiplier);
    search(3, 20, rateStep, options.compensate ? 32 : 0);
    search(.25, 8, rateStep / 8, options.compensate ? 6 : 0);
    lock.onset += lag / lock.scale;
    lock.scale *= 1 + drift;
}

// A strong pilot with unstable phase can indicate changing Doppler.
// Retain the energy-based clock in that case, so tracking can follow it.
bool useTrackingClock(const JanusSampleOptions& options, const JanusSampleResult& lock)
{
    return options.track && lock.quality >= .035 && lock.coherence < .85;
}

bool refine(const Samples& x, const JanusSampleOptions& options, JanusSampleResult& result)
{
    const auto grid = options.grid;
    const int chip = grid.chipSize();
    const bool compensate = options.compensate;
    auto score = [&](double start, double scale, PhaseSlope *slope = nullptr) {
        double energy = 0;
        for (int i = 0; i < janus::preambleChips; ++i) {
            const int bin = janus::janusPreambleBin(i);
            auto m = correlate(x, start + i * chip / scale, scale, bin, grid);
            energy += m.power();
            if (slope)
                slope->add(m, bin);
        }
        return energy;
    };
    for (int step : {10 * grid.multiplier, 2 * grid.multiplier}) {
        if (compensate) {
            PhaseSlope slope{grid, {}, 0, 0};
            score(result.onset, result.scale, &slope);
            result.scale *= 1 + slope.error(0.003);
        }
        const double center = result.onset;
        double best = 0;
        for (int lag = -chip/5; lag <= chip/5; lag += step) {
            const double start = center + lag / result.scale;
            const double power = score(start, result.scale);
            if (power > best) {
                best = power;
                result.onset = start;
            }
        }
    }
    const bool phaseCheck = options.coherent || options.pilotValidation;
    if (phaseCheck) {
        const double onset = result.onset, scale = result.scale;
        alignPilot(x, options, result);
        Complex sum = 0;
        double power = 0;
        for (int i = 0; i < janus::preambleChips; ++i) {
            const auto tone = project(x, result.onset + i * chip / result.scale, result.scale,
                    janus::janusPreambleBin(i), grid);
            sum += tone;
            power += std::norm(tone);
        }
        result.coherence = power > 0 ? std::norm(sum) / (janus::preambleChips * power) : 0;
        if (useTrackingClock(options, result)) {
            result.onset = onset;
            result.scale = scale;
        }
    }
    std::array<int, 4> hits{};
    double amplitude = 0, power = 0;
    for (int i = 0; i < janus::preambleChips; ++i) {
        const double start = result.onset + i * chip / result.scale;
        const int bin = janus::janusPreambleBin(i);
        const double expected = correlate(x, start, result.scale, bin, grid).power();
        if (expected > correlate(x, start, result.scale, bin ^ 1, grid).power()) {
            ++result.hits;
            ++hits[i / 8];
        }
        if (options.pilotValidation) {
            amplitude += std::sqrt(expected);
            power += expected;
        }
    }
    if (!options.pilotValidation)
        return true;
    const int minimum = *std::min_element(hits.begin(), hits.end());
    if (useTrackingClock(options, result)) {
        // With no stable phase reference require stronger tone evidence
        // spread across the full pilot, even when its phase rotates.
        return result.hits >= 28 && minimum >= 6 && power > 0 &&
                amplitude * amplitude >= .65 * janus::preambleChips * power;
    }
    return result.coherence >= .36 && result.hits >= 22 && minimum >= 4;
}

bool acquire(const Samples& x, const JanusSampleOptions& options, JanusSampleResult& result)
{
    const auto grid = options.grid;
    const int chip = grid.chipSize();
    const int hop = chip / 6;
    const bool compensate = options.compensate;
    // Match the offline 600-point periodogram on its 50-sample grid.
    // Normalize each chip separately so a late, high-energy echo cannot
    // dominate the onset score purely by raising the window power.
    double best = 0;
    const int limit = compensate ? 8 : 0;
    const int last = options.blind ? int(x.size()) - 31 * chip : 4 * chip;
    // Cache spectra only for the current tile. A long idle interval
    // should not require a second recording-sized allocation.
    constexpr int tile = 256;
    for (int base = 0; base <= last; base += tile * hop) {
        PilotTile spectra{x, grid, base};
        for (int step = -limit; step <= limit; ++step) {
            const double scale = 1 + step * 0.0025;
            for (int start = base; start <= last && start < base + tile * hop; start += hop) {
                const double power = spectra.evaluate(start, scale);
                if (power > best) {
                    best = power;
                    result.onset = start;
                    result.scale = scale;
                }
            }
        }
    }
    result.quality = best / janus::preambleChips;
    if (best < (options.coherent ? .011 : .015) * janus::preambleChips)
        return false;
    return refine(x, options, result);
}

Samples equalize(const Samples& x, double start, double scale, JanusSampleGrid grid, bool adaptive,
        bool tracking, int& updates)
{
    const int pilotSize = grid.chipSize() * janus::preambleChips;
    constexpr int n = 2048;
    Samples aligned(std::ceil((x.size() - start) * scale));
    for (size_t i = 0; i < aligned.size(); ++i)
        aligned[i] = sample(x, start + i / scale);
    if (aligned.size() < size_t(pilotSize))
        return {};
    Samples output(aligned.size());
    static const JanusRealFft<n> training;
    static const JanusRealFft<2*n> convolution;
    static const auto window = [] {
        Samples values(n);
        for (int i = 0; i < n; ++i)
            values[i] = 0.5 - 0.5 * std::cos(2 * M_PI * i / (n - 1));
        return values;
    }();
    double confidence = 1;
    auto estimateKernel = [&](int first) -> Spectrum {
        double reliability = 0;
        std::vector<uint8_t> bins;
        for (int i = 0; i < janus::preambleChips; ++i) {
            const int index = first + i;
            if (index < janus::preambleChips)
                bins.push_back(janus::janusPreambleBin(index));
            else {
                // Decisions use only completed chips from the previous block.
                const int bin = 2 * janus::janusTonePair(index);
                const int offset = index * grid.chipSize();
                const auto zero = correlate(output, offset, 1, bin, grid).power();
                const auto one = correlate(output, offset, 1, bin + 1, grid).power();
                bins.push_back(bin + (one > zero));
                reliability += std::abs(one - zero) / (one + zero + 1e-30);
            }
        }
        if (tracking && first > 0) {
            // Exclude known pilot chips from the decision confidence.
            confidence = reliability / std::min(first, int(janus::preambleChips));
            if (confidence < .55)
                return {};
        }
        Samples pilot(pilotSize);
        addJanusSamples(pilot, JanusSymbols(bins, double(grid.spacing) / grid.multiplier, true), Samples(bins.size(), 1), 0, 1, 0, grid);
        Samples txWindow(n), rxWindow(n), weight(n/2 + 1);
        Spectrum tx, rx, channel(n/2 + 1);
        for (int base = 0; base + n <= pilotSize; base += 256) {
            for (int i = 0; i < n; ++i) {
                txWindow[i] = pilot[base+i] * window[i];
                rxWindow[i] = aligned[first * grid.chipSize() + base+i] * window[i];
            }
            training.forward(txWindow, tx);
            training.forward(rxWindow, rx);
            for (int i = 0; i <= n/2; ++i) {
                weight[i] += std::norm(tx[i]);
                channel[i] += rx[i] * std::conj(tx[i]);
            }
        }
        const double floor = 0.001 * *std::max_element(weight.begin(), weight.end());
        double peak = 0;
        for (int i = 0; i <= n/2; ++i) {
            channel[i] /= weight[i] + floor;
            peak = std::max(peak, std::norm(channel[i]));
        }
        for (auto& h : channel)
            h = std::conj(h) / (std::norm(h) + std::max(0.04 * peak, 1e-24));
        training.inverse(channel, rxWindow);
        // Shift the two-sided inverse to the center and use linear overlap-add.
        Samples impulse(2*n);
        for (int i = 0; i < n; ++i)
            impulse[i] = window[i] * rxWindow[(i + n/2) % n];
        Spectrum kernel;
        convolution.forward(impulse, kernel);
        return kernel;
    };
    Spectrum kernel = estimateKernel(0), spectrum;
    Samples block(2*n);
    int lastUpdate = 0;
    for (int base = 0; base < int(aligned.size()); base += n) {
        // The inverse is two-sided. The final half-window is still
        // incomplete, so exclude it from decision-directed training.
        const int first = (base - n/2) / grid.chipSize() - janus::preambleChips;
        if ((adaptive || tracking) && first >= lastUpdate + (tracking ? 16 : 32)) {
            const auto update = estimateKernel(first);
            if (!update.empty()) {
                const double gain = tracking ? std::clamp(2 * (confidence - .5), .15, .8) : .5;
                for (int i = 0; i <= n; ++i)
                    kernel[i] = (1 - gain) * kernel[i] + gain * update[i];
                ++updates;
            }
            lastUpdate = first;
        }
        std::fill(block.begin(), block.end(), 0);
        std::copy_n(aligned.begin() + base, std::min(n, int(aligned.size()) - base), block.begin());
        convolution.forward(block, spectrum);
        for (int i = 0; i <= n; ++i)
            spectrum[i] *= kernel[i];
        convolution.inverse(spectrum, block);
        for (int i = 0; i < 2*n; ++i) {
            const int index = base + i - n/2;
            if (index >= 0 && index < int(output.size()))
                output[index] += block[i];
        }
    }
    return output;
}

// One sinusoidal rate excursion per frame, as in addJanusSamples.
// Invert integrated source time at the chip midpoint. The local rate
// gives the tangent used for the matched projection within this chip.
struct Motion {
    int period = 0;
    double amplitude = 0;

    double chipStart(int index, int chip, double& scale) const
    {
        const double target = (index + .5) * chip;
        const double omega = 2 * M_PI / (period * double(chip));
        double t = target;
        for (int i = 0; i < 2; ++i)
            t = target - amplitude / omega * (1 - std::cos(omega * t));
        scale = 1 + amplitude * std::sin(omega * t);
        return t - .5 * chip / scale;
    }
};

// The pilot constrains initial acceleration but usually cannot identify
// the period. Rank duration and amplitude hypotheses using the common
// phase of the two possible data tones, without deciding any payload bits.
Motion findMotion(const Samples& x, double& onset, JanusSampleGrid grid, int knownPeriod = 0)
{
    constexpr int n = janus::preambleChips;
    constexpr int frame = janus::baselineChips;
    const int chip = grid.chipSize();
    if (grid.multiplier != 1 || onset + (frame - .5) * chip > x.size())
        return {};
    std::array<Complex, n> pilot, advance;
    std::array<double, n> frequency;
    for (int i = 0; i < n; ++i) {
        const int bin = janus::janusPreambleBin(i);
        pilot[i] = project(x, onset + i * chip, 1, bin, grid);
        frequency[i] = 2 * M_PI * (grid.firstBin + bin) / chip;
        advance[i] = std::polar(1., 3 * frequency[i]);
    }
    double lag = 0, acceleration = 0, best = 0;
    for (int step = -90; step <= 90; ++step) {
        const double slope = step * .000004;
        std::array<Complex, n> rotated;
        for (int i = 0; i < n; ++i) {
            const double shift = -96 - .5 * slope * chip * (i + .5) * (i + .5);
            rotated[i] = pilot[i] * std::polar(1., frequency[i] * shift);
        }
        for (int offset = -96; offset <= 96; offset += 3) {
            Complex sum = 0;
            for (int i = 0; i < n; ++i) {
                sum += rotated[i];
                rotated[i] *= advance[i];
            }
            if (std::norm(sum) > best) {
                best = std::norm(sum);
                lag = offset;
                acceleration = slope;
            }
        }
    }
    if (std::abs(acceleration) < .000012)
        return {};
    onset += lag;
    // Cache adjacent quarter-chip windows. Rotate their projections to
    // candidate midpoints, then redo the winning projection at full precision.
    constexpr int radius = 5;
    struct Pair { Complex zero, one; };
    std::array<int, frame> bins;
    std::array<std::array<Pair, 2 * radius + 1>, frame> bank;
    for (int i = n; i < frame; ++i) {
        const int bin = 2 * janus::janusTonePair(i);
        bins[i] = grid.firstBin + bin;
        for (int j = -radius; j <= radius; ++j) {
            const double start = onset + (i + .25 * j) * chip;
            bank[i][radius + j] = {project(x, start, 1, bin, grid), project(x, start, 1, bin + 1, grid)};
        }
    }
    Motion winner;
    best = 0;
    // Search the baseline and possible cargo durations through 1024 chips.
    for (int period = frame; period <= 1024; period += 16) {
        if ((knownPeriod && period != knownPeriod) || (period > frame && period < frame + 64))
            continue;
        const double initial = acceleration * period / (2 * M_PI);
        const double span = .00035 + period * .000003;
        for (int step = std::max(-200, int((initial-span) * 20000));
                step <= std::min(200, int((initial+span) * 20000)); ++step) {
            Motion motion{period, step / 20000.};
            Complex sum = 0;
            double score = 0;
            for (int i = n; i < frame; ++i) {
                double scale;
                const double midpoint = motion.chipStart(i, chip, scale) + .5 * chip / scale;
                const double shift = midpoint - (i + .5) * chip;
                const int j = std::clamp(int(std::round(4 * shift / chip)), -radius, radius);
                const auto& pair = bank[i][radius + j];
                const double phase = 2 * M_PI * (shift / chip - .25 * j);
                const int bin = bins[i];
                sum += pair.zero * std::polar(1., bin * phase) + pair.one * std::polar(1., (bin + 1) * phase);
                if ((i - n + 1) % 12 == 0) {
                    score += std::norm(sum);
                    sum = 0;
                }
            }
            if (score > best) {
                winner = motion;
                best = score;
            }
        }
    }
    return winner;
}

enum class Integration { Local, WholeBlock, Dynamic };

struct Clock {
    const Samples& x;
    double cursor;
    double scale;
    bool track;
    JanusSampleGrid grid;
    bool coherent;
    Motion motion;
    double origin;
    Integration integration;
    int index = janus::preambleChips;
    std::vector<JanusChipTime> trajectory;

    std::vector<uint8_t> read(int count, bool referenceV3 = false, bool chat = false)
    {
        const int chip = grid.chipSize();
        Samples metrics;
        if (integration == Integration::WholeBlock) {
            metrics = janusWeakMetrics(x, origin, scale, grid, index, count, project);
            index += count;
            count = 0;
        }
        else if (integration == Integration::Dynamic) {
            trajectory = janusDynamicClock(x, origin, scale, grid, index + count, project);
            if (trajectory.empty())
                return {};
            for (int i = 0; i < count; ++i) {
                const auto& timing = trajectory[index];
                const int bin = 2 * janus::janusTonePair(index++);
                const auto zero = project(x, timing.start, timing.rate, bin, grid);
                const auto one = project(x, timing.start, timing.rate, bin + 1, grid);
                metrics.push_back(timing.polarity * (one - zero).real());
            }
            count = 0;
        }
        while (count > 0) {
            const int size = std::min(count, 12);
            if (!motion.period && cursor + (size - 0.5) * chip / scale > x.size())
                return {};
            if (coherent) {
                // Both possible tones start at the same phase. Their sum
                // estimates a common phase without knowing the bits. Hold
                // the pilot clock fixed to avoid following noise peaks.
                std::array<Complex, 12> difference;
                Complex reference = 0;
                for (int i = 0; i < size; ++i) {
                    double rate = scale;
                    const double time = motion.period ? origin + motion.chipStart(index, chip, rate) : cursor + i * chip / scale;
                    if (motion.period && (time < 0 || time + (chip - 1) / rate >= x.size()))
                        return {};
                    const int bin = 2 * janus::janusTonePair(index++);
                    const auto zero = project(x, time, rate, bin, grid);
                    const auto one = project(x, time, rate, bin + 1, grid);
                    reference += one + zero;
                    difference[i] = one - zero;
                }
                reference = std::conj(reference) / (std::abs(reference) + 1e-30);
                for (int i = 0; i < size; ++i)
                    metrics.push_back(std::real(difference[i] * reference));
                cursor += size * chip / scale;
                count -= size;
                continue;
            }
            PhaseSlope slope{grid, {}, 0, 0};
            double early = 0, late = 0;
            for (int i = 0; i < size; ++i) {
                const double time = cursor + i * chip / scale;
                const int bin = 2 * janus::janusTonePair(index++);
                const auto zero = correlate(x, time, scale, bin, grid);
                const auto one = correlate(x, time, scale, bin + 1, grid);
                metrics.push_back(one.power() - zero.power());
                if (track) {
                    const bool upper = metrics.back() > 0;
                    slope.add(upper ? one : zero, bin + upper);
                    early += correlate(x, time - 24 / scale, scale, bin + upper, grid).power();
                    late += correlate(x, time + 24 / scale, scale, bin + upper, grid).power();
                }
            }
            if (track) {
                cursor += 42 * (late - early) / (late + early + 1e-30) / scale;
                scale *= 1 + 0.72 * slope.error(0.002);
            }
            cursor += size * chip / scale;
            count -= size;
        }
        if (referenceV3)
            return index == janus::baselineChips ? janus::decodeJanusV3SoftBaseline(metrics) :
                    janus::decodeJanusV3SoftCargo(metrics);
        return chat ? janus::decodeJanusSoftChat(metrics) : janus::decodeJanusSoftBlock(metrics);
    }
};

} // namespace

void JanusSampleGrid::validate() const
{
    const bool standard = (spacing == 160 && (firstBin == 59 || firstBin == 75)) ||
            (spacing == 80 && firstBin == 62) || (spacing == 100 && firstBin == 84) ||
            (spacing == 250 && firstBin == 99);
    if (!standard || multiplier <= 0 || (multiplier & (multiplier - 1)) ||
            multiplier > INT_MAX / (janusSamplesPerChip * janus::baselineChips * 2))
        throw cRuntimeError("JANUS sample decoding requires a standard A-E grid and representable dyadic chip duration");
}

void addJanusSamples(Samples& samples, const JanusSymbols& symbols, const Samples& amplitudes,
        double onset, double scale, double variation, JanusSampleGrid grid)
{
    grid.validate();
    const int chip = grid.chipSize();
    const double length = double(chip) * amplitudes.size();
    if (!(std::abs(variation) < 1) || !(scale > 0) || samples.size() > INT_MAX || !std::isfinite(variation) || !std::isfinite(scale) || !std::isfinite(onset) ||
            amplitudes.size() != size_t(symbols.getDataSymbolLength() + janus::preambleChips))
        throw cRuntimeError("Invalid JANUS sample timing or amplitude count");
    int i = std::clamp(std::ceil(onset), 0.0, double(samples.size()));
    // Near an integral onset the last time can round up to the exclusive
    // frame end. Retain the sample-by-sample boundary check in that case.
    const double last = i + length - 1;
    if (scale == 1 && variation == 0 && onset >= 0 && last < samples.size() && last - onset < length) {
        // Every complete chip starts at the same fractional sample. Rotate
        // the acquisition oscillator once per chip, including the +1 sample
        // phase convention below. Longer chips repeat the same base period.
        const double fraction = i - onset;
        Samples envelope(chip);
        for (int j = 0; j < chip; ++j)
            envelope[j] = symbols.amplitude(std::min(1.0, (j + fraction) / (chip - 1)));
        for (size_t k = 0; k < amplitudes.size(); ++k) {
            const int bin = grid.firstBin + symbols.getBin(k);
            if (2 * bin >= int(oscillators.size()))
                break; // Nonstandard tones continue on the general path.
            const auto& wave = oscillators[2 * bin];
            const double phase = 2 * M_PI * bin * (1 + fraction) / janusSamplesPerChip;
            const double c = std::cos(phase), s = std::sin(phase);
            for (int base = 0; base < chip; base += janusSamplesPerChip, i += janusSamplesPerChip)
                for (int j = 0; j < janusSamplesPerChip; ++j)
                    samples[i + j] += amplitudes[k] * envelope[base + j] * (c * wave[j].real() + s * wave[j].imag());
        }
    }
    for (; i < int(samples.size()); ++i) {
        const double time = (i - onset) * scale;
        if (time >= length)
            break;
        // Integrate the scale perturbation. Each bin completes an integer
        // number of cycles per chip, so phase is continuous across hops.
        const double t = time + variation * length / (2*M_PI) * (1 - std::cos(2*M_PI*time/length));
        const int k = t / chip;
        const double j = t - k * chip;
        const double envelope = symbols.amplitude(std::min(1.0, j / (chip - 1)));
        samples[i] += amplitudes[k] * envelope * std::cos(2*M_PI*(grid.firstBin + symbols.getBin(k))*(j+1)/janusSamplesPerChip);
    }
}

JanusSearchResult scanJanusPreambles(const Samples& samples, const JanusSampleOptions& options,
        int maxHypotheses, double threshold, bool adaptive, bool staged)
{
    options.grid.validate();
    const int chip = options.grid.chipSize();
    if (samples.size() != size_t(66 * chip) || maxHypotheses < 1 || maxHypotheses > 8 ||
            !(threshold >= .015 && threshold <= 1))
        throw cRuntimeError("Invalid JANUS pilot scan");
    const int hop = chip / 6;
    const int limit = options.compensate ? 8 : 0;
    const int last = 35 * chip;
    PilotTile spectra{samples, options.grid, 0};
    struct Peak { int start, step; double quality; };
    std::vector<Peak> peaks;
    std::vector<double> background;
    auto evaluate = [&](int start, int step) {
        const double quality = spectra.evaluate(start, 1 + .0025 * step) / janus::preambleChips;
        peaks.push_back({start, step, quality});
        return quality;
    };
    for (int step = -limit; step <= limit; step += staged ? 2 : 1)
        for (int start = 0; start <= last; start += staged ? 3 * hop : hop)
            background.push_back(evaluate(start, step));

    JanusSearchResult result;
    result.threshold = threshold;
    if (adaptive) {
        // Most offsets are off-pilot. Estimate the local normalized tone
        // floor robustly, even with one or two strong acquisition peaks.
        auto median = background.begin() + background.size() / 2;
        std::nth_element(background.begin(), median, background.end());
        result.threshold = options.coherent ?
                std::clamp(2.0 * *median, .011, threshold) : std::clamp(3.5 * *median, .015, threshold);
    }
    if (staged) {
        // A half-chip stride can split a tone across adjacent chips.
        // Leave margin for that mismatch before refining nearby cells.
        // Neighbouring coarse cells share fine cells. Avoid refining a
        // repeated timing/scale pair even if it converges to a prior lock.
        const int stride = last / hop + 1;
        std::vector<bool> visited((2 * limit + 1) * stride);
        auto index = [&](int start, int step) { return (step + limit) * stride + start / hop; };
        for (const auto& peak : peaks)
            visited[index(peak.start, peak.step)] = true;
        const size_t coarse = peaks.size();
        for (size_t i = 0; i < coarse; ++i) {
            const auto peak = peaks[i];
            if (peak.quality < result.threshold * .7)
                continue;
            for (int step = std::max(-limit, peak.step-1); step <= std::min(limit, peak.step+1); ++step)
                for (int start = std::max(0, peak.start-2*hop); start <= std::min(last, peak.start+2*hop); start += hop) {
                    const int cell = index(start, step);
                    if (!visited[cell]) {
                        visited[cell] = true;
                        evaluate(start, step);
                    }
                }
        }
    }
    result.projections = spectra.projections;
    peaks.erase(std::remove_if(peaks.begin(), peaks.end(), [&](const Peak& peak) {
        return peak.quality < result.threshold;
    }), peaks.end());
    std::stable_sort(peaks.begin(), peaks.end(), [](const Peak& a, const Peak& b) { return a.quality > b.quality; });
    int attempted = 0;
    for (const auto& peak : peaks) {
        if (int(result.locks.size()) == maxHypotheses || (options.pilotValidation && attempted >= maxHypotheses * 2))
            break;
        JanusSampleResult lock;
        lock.onset = peak.start;
        lock.scale = 1 + .0025 * peak.step;
        lock.quality = peak.quality;
        auto nearby = [&](const JanusSampleResult& other) {
            return std::abs(other.onset - lock.onset) < chip && std::abs(other.scale - lock.scale) < .006;
        };
        if (std::any_of(result.locks.begin(), result.locks.end(), nearby))
            continue;
        ++attempted;
        if (!refine(samples, options, lock))
            continue;
        if (!std::any_of(result.locks.begin(), result.locks.end(), nearby))
            result.locks.push_back(lock);
    }
    return result;
}

JanusSampleResult searchJanusPreamble(const Samples& samples, const JanusSampleOptions& options)
{
    options.grid.validate();
    JanusSampleResult lock;
    if (samples.size() > INT_MAX / 2 || samples.size() < size_t(2 * janus::preambleChips * options.grid.chipSize()) ||
            !acquire(samples, options, lock))
        return {};
    return lock;
}

static JanusSampleResult decodeAt(const Samples& samples, int chips, const JanusSampleOptions& options,
        JanusSampleResult result, bool coherent, Motion motion = {}, Integration integration = Integration::Local,
        std::vector<JanusChipTime> *pilot = nullptr)
{
    const auto grid = options.grid;
    const int pilotSize = grid.chipSize() * janus::preambleChips;
    Samples filtered;
    const bool filter = options.equalize || options.channelTracking;
    result.channelUpdates = 0;
    if (filter)
        filtered = equalize(samples, result.onset, result.scale, grid, options.adaptive,
                options.channelTracking, result.channelUpdates);
    Clock clock{filter ? filtered : samples, filter ? 0 : result.onset,
            filter ? 1 : result.scale, options.track, grid, coherent, motion, filter ? 0 : result.onset, integration};
    clock.cursor += pilotSize / clock.scale;
    auto header = clock.read(janus::encodedDataChips, options.referenceV3);
    if (pilot && !clock.trajectory.empty())
        pilot->assign(clock.trajectory.begin(), clock.trajectory.begin() + janus::preambleChips);
    if (header.empty() || generic_crc8(header.data(), 7, 0x07, 0, false, false, 0) != header[7])
        return result;
    if (options.referenceV3) {
        if ((header[0] >> 4) != 3)
            return result;
        // A baseline-only request is also used by the autonomous detector.
        // On raw recordings infer class 016-00 cargo from the verified header.
        const int length = janus::janusV3CargoSize(header);
        const int expected = janus::baselineChips + (length > 0 ? 16 * (length + 1) : 0);
        if (!chips)
            chips = expected;
        if (chips != janus::baselineChips && chips != expected)
            return result;
    }
    if (chips == 0 && header[1] == 11 && (header[2] >> 2) == 2) {
        const int length = janus::janusChatLength(header[3] & 3, header[4] >> 3);
        if (length < 3)
            return result;
        chips = janus::baselineChips + 16 * (length + 1);
    }
    result.bytes = std::move(header);
    if (chips > janus::baselineChips) {
        const auto& bytes = result.bytes;
        const bool chat = options.chatRecovery && (bytes[0] >> 4) == 4 && bytes[1] == 11 &&
                (bytes[2] >> 2) == 2 && !(bytes[6] & 7) && (bytes[0] & 4) &&
                chips == janus::baselineChips + 16 * (1 + janus::janusChatLength(bytes[3] & 3, bytes[4] >> 3));
        auto cargo = clock.read(chips - janus::baselineChips, options.referenceV3, chat);
        if (options.referenceV3 && cargo.empty()) {
            result.bytes.clear();
            return result;
        }
        result.bytes.insert(result.bytes.end(), cargo.begin(), cargo.end());
    }
    result.finalScale = clock.scale * (filter ? result.scale : 1);
    if (!clock.trajectory.empty()) {
        result.onset = clock.trajectory.front().start;
        result.scale = clock.trajectory.front().rate;
        result.finalScale = clock.trajectory.back().rate;
    }
    return result;
}

// Extra hypotheses must pass the baseline version and CRC checks. For
// generic chat also check the declared length and cargo CRC before choosing
// a retry. The stream requests just the header first to schedule its tail.
static bool complete(const JanusSampleResult& decoded, int chips)
{
    const auto& bytes = decoded.bytes;
    if (bytes.size() < 8 || ((bytes[0] >> 4) != 4 && (bytes[0] >> 4) != 3))
        return false;
    if (chips == janus::baselineChips || bytes[1] != 11 || (bytes[2] >> 2) != 2)
        return true;
    const int size = janus::janusChatLength(bytes[3] & 3, bytes[4] >> 3);
    if (size < 3 || bytes.size() != size_t(8 + size))
        return false;
    const auto crc = janus::janusCargoCrc(bytes.data() + 8, size - 2);
    return bytes[6 + size] == (crc >> 8) && bytes[7 + size] == (crc & 255);
}

JanusSampleResult receiveJanusSamples(const Samples& samples, int chips, const JanusSampleOptions& options)
{
    JanusSampleResult result;
    const auto grid = options.grid;
    grid.validate();
    const int pilotSize = grid.chipSize() * janus::preambleChips;
    if ((chips != 0 && chips < janus::baselineChips) || chips > janus::baselineChips + 481*16 || chips % 16 ||
            samples.size() > INT_MAX / 2 || samples.size() < size_t(pilotSize) * 2)
        return result;
    const bool acquired = acquire(samples, options, result);
    auto decoded = acquired ? demodulateJanusSamples(samples, chips, options, result) : result;
    if (!options.weakPilot || grid.multiplier != 1 || complete(decoded, options.referenceV3 ? janus::baselineChips : chips))
        return decoded;

    // Limit the expensive coherent search to four chips. For blind
    // captures center this window on the strongest energy candidate.
    const int first = options.blind ? std::max(0, int(result.onset) - 2 * grid.chipSize()) : 0;
    auto pilot = janusWeakPilotSearch(samples, options, first + 4 * grid.chipSize(), project, first);
    if (!pilot.hits)
        return decoded;
    auto retry = options;
    retry.equalize = retry.channelTracking = false;
    auto candidate = decodeAt(samples, chips, retry, pilot, true, {}, Integration::WholeBlock);
    return complete(candidate, options.referenceV3 ? janus::baselineChips : chips) ? candidate : decoded;
}

JanusSampleResult demodulateJanusSamples(const Samples& samples, int chips, const JanusSampleOptions& options,
        JanusSampleResult result)
{
    const auto grid = options.grid;
    grid.validate();
    result.bytes.clear();
    if (!(result.scale > 0.95 && result.scale < 1.05 && result.onset >= -grid.chipSize() &&
            result.onset < samples.size()) || chips < 0 || chips > janus::baselineChips + 481*16)
        return result;
    const bool recover = options.motionSearch || options.sparseChannel || options.dynamicTracking || options.weakIntegration;
    const int required = options.referenceV3 ? janus::baselineChips : chips;
    const bool track = useTrackingClock(options, result);
    if (options.coherent && track && options.channelTracking) {
        // Multipath also disrupts pilot phase. A trained inverse may
        // restore it, so try coherent detection before following Doppler.
        // Recompute the alignment relative to this buffer's origin.
        auto aligned = result;
        alignPilot(samples, options, aligned);
        if (aligned.onset < samples.size()) {
            auto decoded = decodeAt(samples, chips, options, aligned, true);
            if (!decoded.bytes.empty() && (!recover || complete(decoded, required)))
                return decoded;
        }
    }
    auto decoded = decodeAt(samples, chips, options, result, options.coherent && !track);
    if (!recover || complete(decoded, required))
        return decoded;
    auto retry = options;
    retry.equalize = retry.channelTracking = false;
    if (options.weakIntegration && grid.multiplier == 1 && result.hits >= 18) {
        auto candidate = decodeAt(samples, chips, retry, result, true, {}, Integration::WholeBlock);
        if (complete(candidate, required))
            return candidate;
    }
    if (options.sparseChannel && grid.multiplier == 1) {
        auto lock = result;
        if (track || !options.coherent)
            alignPilot(samples, options, lock);
        const int pilotSize = grid.chipSize() * janus::preambleChips;
        if ((samples.size() - lock.onset) * lock.scale >= pilotSize) {
            Samples aligned(std::ceil((samples.size() - lock.onset) * lock.scale));
            for (size_t i = 0; i < aligned.size(); ++i)
                aligned[i] = sample(samples, lock.onset + i / lock.scale);
            std::vector<uint8_t> bins;
            for (int i = 0; i < janus::preambleChips; ++i)
                bins.push_back(janus::janusPreambleBin(i));
            Samples pilot(pilotSize);
            addJanusSamples(pilot, JanusSymbols(bins, grid.spacing), Samples(bins.size(), 1), 0, 1, 0, grid);
            auto corrected = janusSparseEqualize(aligned, pilot, grid.chipSize(), options.maxEchoes);
            if (corrected != aligned) {
                auto candidate = decodeAt(corrected, chips, retry, {}, true);
                if (complete(candidate, required)) {
                    lock.bytes = std::move(candidate.bytes);
                    lock.finalScale = lock.scale;
                    return lock;
                }
            }
        }
    }
    if (options.motionSearch && options.compensate && result.hits >= 18) {
        auto lock = result;
        const auto motion = findMotion(samples, lock.onset, grid);
        if (motion.period) {
            lock.scale = 1;
            auto candidate = decodeAt(samples, chips, retry, lock, true, motion);
            if (complete(candidate, required))
                return candidate;
            // A short prefix can support several similar trajectories.
            // A CRC-checked chat header fixes the frame duration. Fit the
            // excursion again before extrapolating over the remaining text.
            const auto& bytes = candidate.bytes;
            if (bytes.size() >= 8 && bytes[1] == 11 && (bytes[2] >> 2) == 2) {
                const int size = janus::janusChatLength(bytes[3] & 3, bytes[4] >> 3);
                const int period = janus::baselineChips + 16 * (size + 1);
                if (size >= 3 && period <= 1024 && period != motion.period) {
                    lock.onset = result.onset;
                    const auto fitted = findMotion(samples, lock.onset, grid, period);
                    if (fitted.period) {
                        auto refined = decodeAt(samples, chips, retry, lock, true, fitted);
                        if (complete(refined, required))
                            return refined;
                    }
                }
            }
        }
    }
    if (options.dynamicTracking && options.compensate && grid.multiplier == 1 && result.hits >= 18) {
        std::vector<JanusChipTime> pilot;
        auto candidate = decodeAt(samples, chips, retry, result, true, {}, Integration::Dynamic, &pilot);
        if (complete(candidate, required))
            return candidate;
        if (options.sparseChannel && !pilot.empty()) {
            // Model the training burst on the original receiver clock.
            // A stationary reflector delays that warped waveform, so fit
            // and subtract its replica before tracking the cleaned data.
            const int begin = std::max(0, int(std::floor(pilot.front().start)));
            Samples training(janus::preambleChips * janusSamplesPerChip);
            for (int i = 0; i < janus::preambleChips; ++i) {
                const auto& time = pilot[i];
                const double omega = 2 * M_PI * (grid.firstBin + janus::janusPreambleBin(i)) / janusSamplesPerChip;
                const int first = std::max(0, int(std::ceil(time.start - begin)));
                const int end = std::min(int(training.size()), int(std::ceil(time.start - begin + janusSamplesPerChip / time.rate)));
                for (int j = first; j < end; ++j)
                    training[j] = std::cos(omega * ((begin + j - time.start) * time.rate + 1));
            }
            Samples raw(samples.begin() + begin, samples.end());
            auto corrected = janusSparseEqualize(raw, training, janusSamplesPerChip, options.maxEchoes);
            if (corrected != raw) {
                auto lock = result;
                lock.onset -= begin;
                auto cleaned = decodeAt(corrected, chips, retry, lock, true, {}, Integration::Dynamic);
                if (complete(cleaned, required)) {
                    cleaned.onset += begin;
                    return cleaned;
                }
            }
        }
    }
    return decoded;
}

} // namespace inet::physicallayer

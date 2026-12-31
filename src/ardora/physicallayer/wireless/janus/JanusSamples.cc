// SPDX-License-Identifier: LGPL-3.0-or-later

#include <array>
#include "ardora/linklayer/janus/JanusAnnexD.h"
#include <complex>

#include "ardora/physicallayer/wireless/janus/JanusCargo.h"
#include "ardora/physicallayer/wireless/janus/JanusRealFft.h"
#include "ardora/physicallayer/wireless/janus/JanusSamples.h"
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

void refine(const Samples& x, const JanusSampleOptions& options, JanusSampleResult& result)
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
    for (int i = 0; i < janus::preambleChips; ++i) {
        const double start = result.onset + i * chip / result.scale;
        const int bin = janus::janusPreambleBin(i);
        if (correlate(x, start, result.scale, bin, grid).power() > correlate(x, start, result.scale, bin ^ 1, grid).power())
            ++result.hits;
    }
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
    if (best < 0.015 * janus::preambleChips)
        return false;
    refine(x, options, result);
    return true;
}

Samples equalize(const Samples& x, double start, double scale, JanusSampleGrid grid, bool adaptive)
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
    auto estimateKernel = [&](int first) {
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
            }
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
        if (adaptive && first >= lastUpdate + 32) {
            const auto update = estimateKernel(first);
            for (int i = 0; i <= n; ++i)
                kernel[i] = 0.5 * (kernel[i] + update[i]);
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

struct Clock {
    const Samples& x;
    double cursor;
    double scale;
    bool track;
    JanusSampleGrid grid;
    int index = janus::preambleChips;

    std::vector<uint8_t> read(int count)
    {
        const int chip = grid.chipSize();
        Samples metrics;
        while (count > 0) {
            const int size = std::min(count, 12);
            if (cursor + (size - 0.5) * chip / scale > x.size())
                return {};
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
        return janus::decodeJanusSoftBlock(metrics);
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
        result.threshold = std::clamp(3.5 * *median, .015, threshold);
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
    for (const auto& peak : peaks) {
        if (int(result.locks.size()) == maxHypotheses)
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
        refine(samples, options, lock);
        if (!std::any_of(result.locks.begin(), result.locks.end(), nearby))
            result.locks.push_back(lock);
    }
    return result;
}

JanusSampleResult searchJanusPreamble(const Samples& samples, const JanusSampleOptions& options)
{
    options.grid.validate();
    JanusSampleResult lock;
    if (samples.size() <= INT_MAX / 2 && samples.size() >= size_t(2 * janus::preambleChips * options.grid.chipSize()))
        acquire(samples, options, lock);
    return lock;
}

JanusSampleResult receiveJanusSamples(const Samples& samples, int chips, const JanusSampleOptions& options)
{
    JanusSampleResult result;
    const auto grid = options.grid;
    grid.validate();
    const int pilotSize = grid.chipSize() * janus::preambleChips;
    if ((chips != 0 && chips < janus::baselineChips) || chips > janus::baselineChips + 481*16 || chips % 16 ||
            samples.size() > INT_MAX / 2 || samples.size() < size_t(pilotSize) * 2 || !acquire(samples, options, result))
        return result;
    return demodulateJanusSamples(samples, chips, options, result);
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
    const int pilotSize = grid.chipSize() * janus::preambleChips;
    Samples filtered;
    if (options.equalize)
        filtered = equalize(samples, result.onset, result.scale, grid, options.adaptive);
    Clock clock{options.equalize ? filtered : samples, options.equalize ? 0 : result.onset,
            options.equalize ? 1 : result.scale, options.track, grid};
    clock.cursor += pilotSize / clock.scale;
    auto header = clock.read(janus::encodedDataChips);
    if (header.empty() || generic_crc8(header.data(), 7, 0x07, 0, false, false, 0) != header[7])
        return result;
    if (chips == 0 && header[1] == 11 && (header[2] >> 2) == 2) {
        const int length = janus::janusChatLength(header[3] & 3, header[4] >> 3);
        if (length < 3)
            return result;
        chips = janus::baselineChips + 16 * (length + 1);
    }
    result.bytes = std::move(header);
    if (chips > janus::baselineChips) {
        auto cargo = clock.read(chips - janus::baselineChips);
        result.bytes.insert(result.bytes.end(), cargo.begin(), cargo.end());
    }
    result.finalScale = clock.scale * (options.equalize ? result.scale : 1);
    return result;
}

} // namespace inet::physicallayer

// SPDX-License-Identifier: LGPL-3.0-or-later

#include <array>
#include <complex>
#include "ardora/physicallayer/wireless/janus/JanusCancellation.h"
#include "ardora/physicallayer/wireless/janus/JanusCargo.h"
#include "inet/common/checksum/Checksum.h"

namespace inet::physicallayer {

// A preamble estimate can decode correctly yet slip several carrier cycles
// by the last chip. Compare phase across repetitions of each decoded tone.
// Summing energies across bins allows a different channel phase on each bin.
static double coherentScale(const std::vector<double>& samples, const JanusSampleResult& decoded,
        const JanusSampleGrid& grid, const std::vector<uint8_t>& bins)
{
    using Complex = std::complex<double>;
    const int chip = grid.chipSize();
    const int count = janus::baselineChips;
    std::array<Complex, janus::baselineChips> phases{};
    for (int k = 0; k < count; ++k) {
        const double start = decoded.onset + double(k) * chip / decoded.scale;
        const double omega = 2 * M_PI * (grid.firstBin + bins[k]) / janusSamplesPerChip;
        // The middle of each chip is least sensitive to timing error.
        for (int j = chip/4; j < 3*chip/4; ++j) {
            const int i = std::ceil(start + j / decoded.scale);
            if (i < int(samples.size()))
                phases[k] += samples[i] * std::polar(1., -omega * ((i - start) * decoded.scale + 1));
        }
    }
    double best = 0, scale = decoded.scale;
    auto compare = [&](double candidate) {
        std::array<Complex, 26> sums{};
        for (int k = 0; k < count; ++k) {
            const double cycles = (grid.firstBin + bins[k]) * (k + .5) * grid.multiplier;
            sums[bins[k]] += phases[k] * std::polar(1., -2 * M_PI * cycles * (candidate / decoded.scale - 1));
        }
        double score = 0;
        for (auto sum : sums)
            score += std::norm(sum);
        if (score > best) {
            best = score;
            scale = candidate;
        }
    };
    // Sixteen samples per coherence lobe, then a finer local search.
    const double step = decoded.scale / (16. * count * (grid.firstBin + 25) * grid.multiplier);
    for (int i = -160; i <= 160; ++i)
        compare(decoded.scale + i * step);
    const double center = scale;
    for (int i = -8; i <= 8; ++i)
        compare(center + i * step / 8);
    return scale;
}

// Fit delayed quadrature copies of the complete known waveform. Correlations
// depend only on relative delay because the entire delayed tail is present.
static bool cancelChannel(std::vector<double>& samples, const JanusSampleResult& decoded,
        const JanusSampleOptions& options, const std::vector<uint8_t>& bins, int maxDelay)
{
    const int first = std::ceil(decoded.onset);
    const int chip = options.grid.chipSize();
    const double end = decoded.onset + double(chip) * bins.size() / decoded.scale;
    if (end + maxDelay > samples.size())
        return false;
    const int length = int(std::ceil(end)) - first;
    const int taps = maxDelay + 1, n = 2 * taps;
    std::vector<double> basis[2];
    basis[0].resize(length); basis[1].resize(length);
    for (int j = 0; j < length; ++j) {
        const double t = (first + j - decoded.onset) * decoded.scale;
        const int k = std::min(int(bins.size()) - 1, int(t / chip));
        const double x = t - double(k) * chip;
        const double edge = std::min(x / (chip - 1), 1 - x / (chip - 1));
        const double envelope = edge >= 0.025 ? 1 : 0.5 * (1 - std::cos(M_PI * std::max(0.0, edge) / 0.025));
        const double phase = 2 * M_PI * (options.grid.firstBin + bins[k]) * (x + 1) / janusSamplesPerChip;
        basis[0][j] = envelope * std::cos(phase);
        basis[1][j] = envelope * std::sin(phase);
    }
    std::vector<double> corr(4 * taps), rhs(n), matrix(n * n);
    for (int p = 0; p < 2; ++p)
        for (int q = 0; q < 2; ++q)
            for (int d = 0; d < taps; ++d)
                for (int j = 0; j + d < length; ++j)
                    corr[(p * 2 + q) * taps + d] += basis[p][j] * basis[q][j + d];
    for (int p = 0; p < 2; ++p)
        for (int d = 0; d < taps; ++d)
            for (int j = 0; j < length; ++j)
                rhs[p * taps + d] += basis[p][j] * samples[first + j + d];
    for (int a = 0; a < n; ++a)
        for (int b = 0; b < n; ++b) {
            const int p = a / taps, q = b / taps, da = a % taps, db = b % taps;
            matrix[a*n+b] = da >= db ? corr[(p*2+q)*taps+da-db] : corr[(q*2+p)*taps+db-da];
        }
    // Neighboring passband taps are highly correlated. Ridge regularization
    // makes the solve stable without assuming a sparse set of path delays.
    const double ridge = matrix[0] * 1e-5;
    for (int a = 0; a < n; ++a)
        matrix[a*n+a] += ridge;
    for (int a = 0; a < n; ++a) {
        for (int b = 0; b <= a; ++b) {
            double sum = matrix[a*n+b];
            for (int k = 0; k < b; ++k)
                sum -= matrix[a*n+k] * matrix[b*n+k];
            if (a == b) {
                if (!(sum > 0) || !std::isfinite(sum))
                    return false;
                matrix[a*n+b] = std::sqrt(sum);
            }
            else
                matrix[a*n+b] = sum / matrix[b*n+b];
        }
    }
    for (int a = 0; a < n; ++a) {
        for (int b = 0; b < a; ++b)
            rhs[a] -= matrix[a*n+b] * rhs[b];
        rhs[a] /= matrix[a*n+a];
    }
    for (int a = n-1; a >= 0; --a) {
        for (int b = a+1; b < n; ++b)
            rhs[a] -= matrix[b*n+a] * rhs[b];
        rhs[a] /= matrix[a*n+a];
        if (!std::isfinite(rhs[a]))
            return false;
    }
    for (int p = 0; p < 2; ++p)
        for (int d = 0; d < taps; ++d)
            for (int j = 0; j < length; ++j)
                samples[first+j+d] -= rhs[p*taps+d] * basis[p][j];
    return true;
}

bool cancelJanusSamples(std::vector<double>& samples, const JanusSampleResult& decoded,
        const JanusSampleOptions& options, int maxDelaySamples)
{
    options.grid.validate();
    if (maxDelaySamples < 0 || maxDelaySamples > 128 || decoded.bytes.size() < 8 || decoded.bytes.size() > 488 ||
            generic_crc8(decoded.bytes.data(), 7, 0x07, 0, false, false, 0) != decoded.bytes[7] ||
            !std::isfinite(decoded.onset) || !std::isfinite(decoded.scale) || decoded.scale <= 0 ||
            samples.size() > INT_MAX)
        return false;
    const auto bins = options.referenceV3 ? (decoded.bytes.size() == 8 ? janus::encodeJanusV3BaselineTones(decoded.bytes) :
            janus::encodeJanusV3Tones(decoded.bytes)) :
            janus::encodeJanusTones(decoded.bytes);
    const int chip = options.grid.chipSize();
    const double end = decoded.onset + double(chip) * bins.size() / decoded.scale;
    if (decoded.onset < 0 || !std::isfinite(end) || end > samples.size())
        return false;

    if (maxDelaySamples > 0) {
        if (end + maxDelaySamples > samples.size() || decoded.scale < .95 || decoded.scale > 1.05)
            return false;
        auto fit = decoded;
        if (options.compensate)
            fit.scale = coherentScale(samples, decoded, options.grid, bins);
        return cancelChannel(samples, fit, options, bins, maxDelaySamples);
    }

    // Fit each known chip in quadrature. This accommodates an unknown channel
    // phase and gain without access to the transmitted waveform or amplitude.
    // A coincident frame adds coherently on shared tones. Estimate the
    // stronger amplitude from the lower quartile of the data fits, where
    // distinct tones usually separate, and bound the subtraction.
    std::vector<double> amplitudes;
    std::vector<double> model(samples.size());
    std::vector<double> fitted;
    for (size_t k = 0; k < bins.size(); ++k) {
        const double start = decoded.onset + double(k) * chip / decoded.scale;
        const double stop = decoded.onset + double(k + 1) * chip / decoded.scale;
        const int first = std::ceil(start), last = std::min(int(samples.size()), int(std::ceil(stop)));
        double cc = 0, ss = 0, cs = 0, xc = 0, xs = 0;
        auto basis = [&](int i, double& c, double& s) {
            const double j = (i - start) * decoded.scale;
            const double edge = std::min(j / (chip - 1), 1 - j / (chip - 1));
            const double envelope = edge >= 0.025 ? 1 : 0.5 * (1 - std::cos(M_PI * std::max(0.0, edge) / 0.025));
            const double phase = 2 * M_PI * (options.grid.firstBin + bins[k]) * (j + 1) / janusSamplesPerChip;
            c = envelope * std::cos(phase);
            s = envelope * std::sin(phase);
        };
        for (int i = first; i < last; ++i) {
            double c, s;
            basis(i, c, s);
            cc += c*c; ss += s*s; cs += c*s;
            xc += samples[i]*c; xs += samples[i]*s;
        }
        const double determinant = cc*ss - cs*cs;
        if (determinant <= 1e-12)
            return false;
        const double a = (xc*ss - xs*cs) / determinant;
        const double b = (xs*cc - xc*cs) / determinant;
        fitted.push_back(std::hypot(a, b));
        if (k >= size_t(janus::preambleChips))
            amplitudes.push_back(fitted.back());
        for (int i = first; i < last; ++i) {
            double c, s;
            basis(i, c, s);
            model[i] = a*c + b*s;
        }
    }
    auto quartile = amplitudes.begin() + amplitudes.size() / 4;
    std::nth_element(amplitudes.begin(), quartile, amplitudes.end());
    for (size_t k = 0; k < bins.size(); ++k) {
        const int first = std::ceil(decoded.onset + double(k) * chip / decoded.scale);
        const int last = std::ceil(decoded.onset + double(k + 1) * chip / decoded.scale);
        const double factor = fitted[k] > *quartile ? *quartile / fitted[k] : 1;
        for (int i = first; i < last; ++i)
            samples[i] -= factor * model[i];
    }
    return true;
}

} // namespace inet::physicallayer

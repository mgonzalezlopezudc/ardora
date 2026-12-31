// SPDX-License-Identifier: LGPL-3.0-or-later

#include "ardora/physicallayer/wireless/janus/JanusCancellation.h"
#include "ardora/physicallayer/wireless/janus/JanusCargo.h"
#include "inet/common/checksum/Checksum.h"

namespace inet::physicallayer {

bool cancelJanusSamples(std::vector<double>& samples, const JanusSampleResult& decoded,
        const JanusSampleOptions& options)
{
    options.grid.validate();
    if (decoded.bytes.size() < 8 || decoded.bytes.size() > 488 ||
            generic_crc8(decoded.bytes.data(), 7, 0x07, 0, false, false, 0) != decoded.bytes[7] ||
            !std::isfinite(decoded.onset) || !std::isfinite(decoded.scale) || decoded.scale <= 0 ||
            samples.size() > INT_MAX)
        return false;
    const auto bins = janus::encodeJanusTones(decoded.bytes);
    const int chip = options.grid.chipSize();
    const double end = decoded.onset + double(chip) * bins.size() / decoded.scale;
    if (decoded.onset < 0 || !std::isfinite(end) || end > samples.size())
        return false;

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

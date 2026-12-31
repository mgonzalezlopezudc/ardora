// SPDX-License-Identifier: LGPL-3.0-or-later
#pragma once

#include <array>
#include <cmath>
#include <complex>
#include <stdexcept>
#include <vector>

namespace inet::physicallayer {

// Real transforms for the fixed JANUS equalizer windows. The plan is
// immutable. Each caller owns its working spectrum, including the Nyquist bin.
template<int N>
class JanusRealFft
{
    static_assert(N >= 4 && (N & (N - 1)) == 0);
    using Complex = std::complex<double>;
    using Spectrum = std::vector<Complex>;
    static constexpr int half = N / 2;
    std::array<int, half> reversed{};
    std::array<Complex, half> roots;
    std::array<Complex, half / 2> rotation;

    // Real time samples and finite filter coefficients need only the ordinary
    // complex product. Keep adjacent butterflies independent for vectorization.
    static Complex multiply(Complex a, Complex b)
    {
        return {a.real() * b.real() - a.imag() * b.imag(), a.real() * b.imag() + a.imag() * b.real()};
    }

    void transform(Spectrum& bins) const
    {
        for (int i = 0; i < half; ++i)
            if (i < reversed[i])
                std::swap(bins[i], bins[reversed[i]]);
        for (int step = 1; step < half; step *= 2)
            for (int base = 0; base < half; base += 2 * step)
                for (int j = 0; j < step; ++j) {
                    const auto even = bins[base + j];
                    const auto odd = multiply(roots[step + j], bins[base + step + j]);
                    bins[base + j] = even + odd;
                    bins[base + step + j] = even - odd;
                }
    }

    // One half-length complex FFT packs the even and odd time series.
    // Recover each pair of real-spectrum bins from their sum and rotated
    // difference. Conjugating the rotation reverses this operation.
    void split(Spectrum& bins, bool inverse) const
    {
        for (int k = 1; k < half / 2; ++k) {
            const auto a = bins[k], b = std::conj(bins[half - k]);
            const auto sum = (a + b) * 0.5;
            const auto diff = multiply(a - b, inverse ? std::conj(rotation[k]) : rotation[k]);
            bins[k] = sum + diff;
            bins[half - k] = std::conj(sum - diff);
        }
        bins[half / 2] = std::conj(bins[half / 2]);
    }

  public:
    JanusRealFft()
    {
        for (int i = 1; i < half; ++i)
            reversed[i] = reversed[i / 2] / 2 + (i % 2) * (half / 2);
        for (int step = 1; step < half; step *= 2)
            for (int j = 0; j < step; ++j)
                roots[step + j] = std::polar(1.0, -M_PI * j / step);
        for (int k = 1; k < half / 2; ++k)
            rotation[k] = std::polar(0.5, -M_PI * (0.5 + double(k) / half));
    }

    void forward(const std::vector<double>& time, Spectrum& bins) const
    {
        if (time.size() != N)
            throw std::invalid_argument("Invalid JANUS equalizer window");
        bins.resize(half + 1);
        for (int i = 0; i < half; ++i)
            bins[i] = {time[2*i], time[2*i+1]};
        transform(bins);
        const auto dc = bins[0];
        bins[0] = dc.real() + dc.imag();
        bins[half] = dc.real() - dc.imag();
        split(bins, false);
    }

    // Consumes the working spectrum. The inverse uses the same forward
    // butterflies between two conjugations and normalizes by the packed size.
    void inverse(Spectrum& bins, std::vector<double>& time) const
    {
        if (bins.size() != half + 1)
            throw std::invalid_argument("Invalid JANUS equalizer spectrum");
        const double dc = bins[0].real(), nyquist = bins[half].real();
        bins[0] = {(dc + nyquist) * 0.5, (dc - nyquist) * 0.5};
        split(bins, true);
        for (int i = 0; i < half; ++i)
            bins[i] = std::conj(bins[i]);
        transform(bins);
        time.resize(N);
        for (int i = 0; i < half; ++i) {
            time[2*i] = bins[i].real() / half;
            time[2*i+1] = -bins[i].imag() / half;
        }
    }
};

} // namespace inet::physicallayer

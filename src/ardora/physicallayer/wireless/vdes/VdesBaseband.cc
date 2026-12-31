// SPDX-License-Identifier: LGPL-3.0-or-later

#include "ardora/physicallayer/wireless/vdes/VdesBaseband.h"

#include <array>
#include "inet/physicallayer/wireless/common/modulation/ApskSymbol.h"

namespace inet::physicallayer {

namespace {

// M.2092-2 Figure 11. The diagonal points are the axial points rotated
// counterclockwise by pi/4. The phase alternation continues across fields.
std::complex<double> mapPair(unsigned label, bool diagonal)
{
    static const std::complex<double> axial[] = {{-1, 0}, {0, 1}, {0, -1}, {1, 0}};
    const double d = 1 / std::sqrt(2.0);
    return diagonal ? axial[label] * std::complex<double>(d, d) : axial[label];
}

std::complex<double> mapQuad(unsigned label)
{
    // Figure 13. Normalize the mean constellation energy to one.
    static constexpr int levels[] = {-3, -1, 3, 1};
    return std::complex<double>(levels[label >> 2], levels[label & 3]) / std::sqrt(10.0);
}

// Root-raised-cosine pulse at t symbol intervals. The two singularities
// have finite limits. Time is measured relative to the symbol centre.
double pulse(double t, double beta)
{
    const double a = 4 * beta * t;
    if (t == 0)
        return 1 + beta * (4 / M_PI - 1);
    if (std::abs(std::abs(a) - 1) < 1e-12)
        return beta / std::sqrt(2.0) * ((1 + 2 / M_PI) * std::sin(M_PI / (4 * beta)) +
                                        (1 - 2 / M_PI) * std::cos(M_PI / (4 * beta)));
    return (std::sin(M_PI * t * (1 - beta)) + a * std::cos(M_PI * t * (1 + beta))) /
           (M_PI * t * (1 - a * a));
}

} // namespace

VdesBaseband::VdesBaseband(const VdesPhyMode& mode, const VdesTransmissionBits& bits, bool modulateRamp) :
    TransmissionSymbolModel(43, mode.symbolRate, mode.symbols - 43 - 2 * (mode.symbolRate / 2400),
        mode.symbolRate, nullptr, nullptr, nullptr)
{
    // Tables 7 and 8 allocate 4, 8 or 32 symbol intervals per ramp.
    if (mode.linkId >= 20)
        throw cRuntimeError("VDES baseband requires ASM or terrestrial VDE");
    const int count = headerSymbolLength + dataSymbolLength;
    const unsigned dataWidth = mode.linkId == 19 ? 4 : 2;
    const auto& input = *bits.getAllBits();
    if (bits.getHeaderLength() != b(86) || input.getSize() != 86 + dataWidth * dataSymbolLength)
        throw cRuntimeError("VDES bit count does not fill the selected symbol format");

    // A2-1.2.3.1 and A2-1.2.3.7 specify power levels and times. Use
    // linear interpolation in dB. Optional alternating phase excursions
    // exercise A3-4.4.3.2 without consuming a single training symbol.
    const int intervals = (mode.symbols - count) * SAMPLES_PER_SYMBOL / 2;
    rampUp.reserve(intervals + 1);
    rampDown.reserve(intervals + 1);
    for (int i = 0; i <= intervals; ++i) {
        const double t = double(i) / intervals;
        const double phase = modulateRamp ? M_PI / 4 * std::sin(M_PI * i / SAMPLES_PER_SYMBOL) : 0;
        rampUp.push_back(std::polar(std::pow(10.0, (-50 + 48.5 * t) / 20), phase));
        rampDown.emplace_back(std::pow(10.0, -50 * t / 20), 0);
    }

    constexpr int half = SPAN_EACH_SIDE * SAMPLES_PER_SYMBOL;
    std::array<double, 2 * half + 1> taps;
    for (int k = -half; k <= half; ++k)
        taps[k + half] = pulse(double(k) / SAMPLES_PER_SYMBOL, mode.linkId < 11 ? 0.35 : 0.30);
    envelope.resize(count * SAMPLES_PER_SYMBOL);
    auto points = new std::vector<const ISymbol *>();
    symbols = points; // SignalSymbolModel owns the vector and its entries.
    points->reserve(count);
    unsigned offset = 0;
    for (int n = 0; n < count; ++n) {
        const unsigned width = n < headerSymbolLength ? 2 : dataWidth;
        unsigned label = 0;
        for (unsigned j = 0; j < width; ++j)
            label = (label << 1) | input.getBit(offset++);
        const auto iq = width == 2 ? mapPair(label, n % 2 == 0) : mapQuad(label);
        points->push_back(new ApskSymbol(iq));
        const int centre = n * SAMPLES_PER_SYMBOL;
        for (int k = std::max(-half, -centre); k <= std::min(half, int(envelope.size()) - centre - 1); ++k)
            envelope[centre + k] += iq * taps[half + k];
    }
}

} // namespace inet::physicallayer

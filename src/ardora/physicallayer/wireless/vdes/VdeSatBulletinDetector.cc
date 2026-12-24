// SPDX-License-Identifier: LGPL-3.0-or-later

#include "ardora/physicallayer/wireless/vdes/VdeSatBulletinDetector.h"

namespace inet::physicallayer {

std::array<double, 384> vdeSatTrainingSequence(int code)
{
    if (code != 0 && code != 1)
        throw cRuntimeError("Expected spreading code SS0 or SS1");
    // Only the first 48 octets of Table 62 participate in the Table 1
    // training sequence. Each sync bit spreads to eight chips, MSB first.
    constexpr uint64_t sync = 0x11e6c15dade8ULL;
    constexpr uint8_t gold[2][48] = {
        {0x04,0x61,0x4f,0x29,0x8e,0xa3,0x63,0x13,0xb4,0x81,0x44,0x3d,0x35,0xc9,0xbc,0xdf,
         0x06,0x05,0xd3,0x3e,0xa3,0x13,0xde,0xda,0xc9,0x37,0xf6,0xc0,0x2d,0x5a,0x81,0xb7,
         0xed,0x4b,0x43,0x77,0x31,0x0d,0xdf,0x99,0x1c,0x49,0xe1,0x71,0x31,0xc1,0x12,0x30},
        {0x41,0x0b,0x57,0x66,0xa0,0xd1,0x94,0x36,0xc2,0x94,0x8c,0x60,0x10,0xff,0x81,0x06,
         0x51,0x84,0xe3,0x80,0xeb,0xfe,0xb5,0xc2,0x26,0x5d,0xae,0xa7,0x12,0x22,0xd2,0x94,
         0x18,0xcf,0x31,0xc0,0x3c,0x6a,0xc0,0xf5,0x47,0xef,0x46,0xf6,0x02,0xbe,0xc2,0x22}
    };
    constexpr size_t length = 48 * 8;
    std::array<double, length> reference;
    for (size_t i = 0; i < length; ++i) {
        const bool symbol = (sync >> (47 - i / 8)) & 1;
        const bool chip = (gold[code][i / 8] >> (7 - i % 8)) & 1;
        reference[i] = symbol == chip ? 1 : -1;
    }
    return reference;
}

std::array<std::optional<size_t>, 2> detectVdeSatBulletins(
        const std::vector<std::complex<double>>& chips, double minimumCorrelation,
        const std::vector<double>& offsetsPerChip, std::array<std::vector<size_t>, 2> *peaks)
{
    if (!(minimumCorrelation > 0 && minimumCorrelation <= 1))
        throw cRuntimeError("Bulletin correlation limit must be in (0, 1]");
    constexpr size_t length = 384;
    std::array<std::optional<size_t>, 2> starts;
    for (size_t code = 0; code < starts.size(); ++code) {
        const auto reference = vdeSatTrainingSequence(code);
        // Normalize to reject silence and remove absolute gain. Magnitude
        // makes the peak independent of a constant residual phase.
        std::vector<double> scores;
        if (peaks && chips.size() >= length)
            scores.resize(chips.size() - length + 1);
        double best = 0;
        for (double offset : offsetsPerChip) {
            if (!std::isfinite(offset) || std::abs(offset) > 0.5)
                throw cRuntimeError("Invalid trial offset in cycles per chip");
            std::array<std::complex<double>, length> matched;
            for (size_t i = 0; i < length; ++i)
                matched[i] = reference[i] * std::polar(1.0, -2 * M_PI * offset * i);
            for (size_t start = 0; start + length <= chips.size(); ++start) {
                std::complex<double> sum{};
                double energy = 0;
                for (size_t i = 0; i < length; ++i) {
                    sum += chips[start + i] * matched[i];
                    energy += std::norm(chips[start + i]);
                }
                if (energy == 0)
                    continue;
                const double score = std::norm(sum) / (length * energy);
                if (peaks)
                    scores[start] = std::max(scores[start], score);
                if (score >= minimumCorrelation * minimumCorrelation && score > best) {
                    best = score;
                    starts[code] = start;
                }
            }
        }
        if (peaks) {
            auto& matches = (*peaks)[code];
            matches.clear();
            for (size_t i = 0; i < scores.size(); ++i)
                if (scores[i] >= minimumCorrelation * minimumCorrelation &&
                    (i == 0 || scores[i] > scores[i - 1]) &&
                    (i + 1 == scores.size() || scores[i] >= scores[i + 1]))
                    matches.push_back(i);
        }
    }
    return starts;
}

} // namespace inet::physicallayer

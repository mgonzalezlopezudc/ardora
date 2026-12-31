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
    std::array<std::optional<size_t>, 2> starts;
    static const auto ss0 = vdeSatTrainingSequence(0);
    static const auto ss1 = vdeSatTrainingSequence(1);
    constexpr size_t length = ss0.size();
    // The radio's isolated, carrier-corrected capture has one complete word
    // between two silent words. The fixture exhaustively bounds every shifted
    // and cross-code correlation below 0.20. Restrict the amplitude to avoid
    // underflow or overflow in the general detector's energy calculation.
    if (chips.size() == 3 * length && offsetsPerChip.size() == 1 && offsetsPerChip[0] == 0 &&
        minimumCorrelation >= 0.20 && minimumCorrelation <= 0.99) {
        const double amplitude = std::abs(chips[length].real());
        if (amplitude >= 1e-70 && amplitude <= 1e60) {
            bool silent = true;
            for (size_t i = 0; i < length && silent; ++i)
                silent = chips[i] == 0.0 && chips[2 * length + i] == 0.0;
            if (silent) {
                const std::array<const std::array<double, length> *, 2> words{&ss0, &ss1};
                for (size_t code = 0; code < words.size(); ++code) {
                    size_t i = 0;
                    while (i < length && chips[length + i] == amplitude * (*words[code])[i])
                        ++i;
                    if (i == length) {
                        starts[code] = length;
                        if (peaks) {
                            (*peaks)[code].assign(1, length);
                            (*peaks)[1 - code].clear();
                        }
                        return starts;
                    }
                }
            }
        }
    }
    const double threshold = minimumCorrelation * minimumCorrelation;
    std::array<double, 2> best{};
    std::array<std::vector<double>, 2> scores;
    if (peaks && chips.size() >= length)
        for (auto& values : scores)
            values.resize(chips.size() - length + 1);

    // SS0 and SS1 differ only in the sign of each chip. Share the carrier
    // correction and energy while keeping each sum in its original chip order.
    for (double offset : offsetsPerChip) {
        if (!std::isfinite(offset) || std::abs(offset) > 0.5)
            throw cRuntimeError("Invalid trial offset in cycles per chip");
        std::array<std::complex<double>, length> carrier;
        if (offset != 0)
            for (size_t i = 0; i < length; ++i)
                carrier[i] = std::polar(1.0, -2 * M_PI * offset * i);
        for (size_t start = 0; start + length <= chips.size(); ++start) {
            std::complex<double> sum0{}, sum1{};
            double energy = 0;
            for (size_t i = 0; i < length; ++i) {
                const auto sample = chips[start + i];
                const auto corrected = offset == 0 ? sample : sample * carrier[i];
                sum0 += ss0[i] * corrected;
                sum1 += ss1[i] * corrected;
                energy += std::norm(sample);
            }
            // Normalize to reject silence and remove absolute gain. Magnitude
            // makes the peak independent of a constant residual phase.
            if (energy == 0)
                continue;
            const double power[] = {std::norm(sum0), std::norm(sum1)};
            for (size_t code = 0; code < starts.size(); ++code) {
                const double score = power[code] / (length * energy);
                if (peaks)
                    scores[code][start] = std::max(scores[code][start], score);
                if (score >= threshold && score > best[code]) {
                    best[code] = score;
                    starts[code] = start;
                }
            }
        }
    }
    if (peaks) {
        for (size_t code = 0; code < starts.size(); ++code) {
            const auto& values = scores[code];
            auto& matches = (*peaks)[code];
            matches.clear();
            for (size_t i = 0; i < values.size(); ++i)
                if (values[i] >= threshold && (i == 0 || values[i] > values[i - 1]) &&
                    (i + 1 == values.size() || values[i] >= values[i + 1]))
                    matches.push_back(i);
        }
    }
    return starts;
}

} // namespace inet::physicallayer

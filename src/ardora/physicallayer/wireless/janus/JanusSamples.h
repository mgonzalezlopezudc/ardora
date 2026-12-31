// SPDX-License-Identifier: LGPL-3.0-or-later
#pragma once

#include "ardora/physicallayer/wireless/janus/JanusSymbols.h"

namespace inet::physicallayer {

inline constexpr int janusSampleRate = 48000;
inline constexpr int janusSamplesPerChip = 300;

// Normalize every preset to 300 samples per reciprocal tone spacing.
// The five standard grids have integral low-edge bin numbers.
struct INET_API JanusSampleGrid {
    int firstBin = 59;
    int spacing = 160;
    int multiplier = 1;

    int rate() const { return spacing * janusSamplesPerChip; }
    int chipSize() const { return multiplier * janusSamplesPerChip; }
    void validate() const;
};

struct JanusSampleOptions {
    bool compensate = true;
    bool track = true;
    bool equalize = false;
    bool blind = false;
    bool adaptive = false;
    JanusSampleGrid grid{};
    bool coherent = false;
    bool pilotValidation = false;
    bool channelTracking = false;
    bool referenceV3 = false;
    bool motionSearch = false;
    bool sparseChannel = false;
    bool dynamicTracking = false;
    bool weakIntegration = false;
    bool weakPilot = false;
    bool chatRecovery = false;
    int maxEchoes = 1;
};

struct JanusSampleResult {
    std::vector<uint8_t> bytes;
    double onset = 0;
    double scale = 1;
    double finalScale = 1;
    int hits = 0;
    double quality = 0;
    double coherence = 0;
    int channelUpdates = 0;
};

// Real passband. Amplitudes are peak values per emitted chip. Rate variation
// is the peak fractional deviation of one sinusoidal cycle over the frame.
INET_API void addJanusSamples(std::vector<double>& samples, const JanusSymbols& symbols,
        const std::vector<double>& amplitudes, double onset, double scale, double variation, JanusSampleGrid grid = {});

struct JanusSearchResult {
    std::vector<JanusSampleResult> locks;
    double threshold = 0;
    int projections = 0;
};

// One autonomous scan spans 66 chips. The original recording search remains
// available for unbounded offline input.
INET_API JanusSearchResult scanJanusPreambles(const std::vector<double>& samples,
        const JanusSampleOptions& options, int maxHypotheses, double threshold, bool adaptive, bool staged);

INET_API JanusSampleResult searchJanusPreamble(const std::vector<double>& samples, const JanusSampleOptions& options);
INET_API JanusSampleResult demodulateJanusSamples(const std::vector<double>& samples,
        int chips, const JanusSampleOptions& options, JanusSampleResult lock);

// Blind mode scans the recording. With chips=0, infer generic chat or reference v3 class 016-00 cargo length
// from the baseline and return only the baseline for other applications.
INET_API JanusSampleResult receiveJanusSamples(const std::vector<double>& samples,
        int chips, const JanusSampleOptions& options);

} // namespace inet::physicallayer

// SPDX-License-Identifier: LGPL-3.0-or-later
#pragma once

#include "ardora/physicallayer/wireless/janus/JanusSamples.h"

namespace inet::physicallayer {

// Subtract a previously validated frame from the recording in place. The
// caller must validate the complete application frame, including any cargo.
// A positive delay limit (at most 128 samples) fits a stationary multipath
// channel; zero retains the per-chip cancellation model.
INET_API bool cancelJanusSamples(std::vector<double>& samples,
        const JanusSampleResult& decoded, const JanusSampleOptions& options, int maxDelaySamples = 0);

} // namespace inet::physicallayer

// SPDX-License-Identifier: LGPL-3.0-or-later
#pragma once

#include <vector>
#include "inet/common/INETDefs.h"

namespace inet::physicallayer {

// A real passband, receiver-time-varying FIR. The caller supplies enough
// trailing zeros to retain the response beyond the original signal.
class INET_API JanusSampleChannel
{
  private:
    std::vector<double> times;
    std::vector<double> delays;
    std::vector<std::vector<double>> gains;

  public:
    // CSV header: time_s,delay_s,gain. Every snapshot has the same strictly
    // increasing nonnegative delays; snapshots have strictly increasing times.
    // An empty path disables the channel. A failed load leaves it unchanged.
    void load(const char *file);
    bool empty() const { return times.empty(); }
    double tailSeconds() const { return delays.empty() ? 0 : delays.back(); }
    void apply(std::vector<double>& samples, double sampleRate, double firstSampleTimeSeconds) const;
};

} // namespace inet::physicallayer

// SPDX-License-Identifier: LGPL-3.0-or-later
#pragma once

#include <deque>
#include "inet/common/packet/Packet.h"
#include "ardora/physicallayer/wireless/janus/JanusSamples.h"
#include "ardora/physicallayer/wireless/janus/JanusFrontEnd.h"

namespace inet::physicallayer {

// Radio owns the timer and the packet gate. The receiver supplies the
// waveform on demand, including intervals with no active transmission.
class JanusSampleSource
{
  public:
    virtual bool autonomous() const = 0;
    virtual simtime_t sampleInterval() const = 0;
    virtual std::vector<Packet *> pollSamples(simtime_t now, bool listening) = 0;
    virtual double observedPower(simtime_t start, simtime_t end) = 0;
    virtual ~JanusSampleSource() = default;
};

struct INET_API JanusSampleStream {
    struct Pending {
        int64_t first;
        int64_t due;
        JanusSampleResult lock;
        int chips;
        std::vector<uint8_t> subtracted; // At most one residual retry per lock.
    };
    JanusSampleOptions options;
    JanusFrontEndState state;
    std::mt19937 engine;
    double rate = 0;
    double threshold = 0;
    bool cancellation = false;
    int64_t next = 0, search = 0;
    int64_t searches = 0, triggers = 0, rejected = 0, decoded = 0, cancelled = 0;
    std::deque<double> raw, residual;
    std::vector<Pending> pending;

    void append(std::vector<double>& block, const std::vector<double>& noise, const JanusFrontEnd& frontEnd, bool listening);
    std::vector<Packet *> detect();
    double power(int64_t first, int64_t last) const;
};

} // namespace inet::physicallayer

// SPDX-License-Identifier: LGPL-3.0-or-later

#ifndef __INET_ASMCARRIERSENSE_H
#define __INET_ASMCARRIERSENSE_H

#include <algorithm>
#include <array>
#include <cmath>
#include <deque>
#include <memory>

#include "inet/physicallayer/wireless/common/analogmodel/scalar/ScalarNoise.h"
#include "inet/physicallayer/wireless/common/contract/packetlevel/IRadioMedium.h"

namespace inet::vdes::asm_ {

// M.2092-2 Annex 3 §1 selects M.1371-5 Annex 7 §§4.3.1.2–3 for ASM.
class AsmCarrierSense
{
  private:
    using Radio = physicallayer::IRadio;
    using W = units::values::W;

    struct Sample {
        simtime_t end;
        W power;
    };

    std::array<std::deque<Sample>, 2> history;
    simtime_t lastSample;

    static auto receivedPower(const Radio *radio, simtime_t start, simtime_t end)
    {
        using namespace physicallayer;
        const auto medium = radio->getMedium();
        const auto position = radio->getAntenna()->getMobility()->getCurrentPosition();
        const std::unique_ptr<const IListening> listening(radio->getReceiver()->createListening(radio, start, end, position, position));
        const std::unique_ptr<const IInterference> interference(medium->computeInterference(radio, listening.get()));
        const std::unique_ptr<const INoise> noise(medium->getAnalogModel()->computeNoise(listening.get(), interference.get()));
        return check_and_cast<const ScalarNoise *>(noise.get())->getPower();
    }

    // Half-open intervals exclude signals that start at the closing boundary.
    static math::Interval<simtime_t> interval(simtime_t start, simtime_t end)
    {
        return math::Interval<simtime_t>(math::Point<simtime_t>(start), math::Point<simtime_t>(end), 0b1, 0b0, 0b0);
    }

  public:
    static simtime_t windowStart(simtime_t slotStart) { return slotStart + SimTime(833, SIMTIME_US); }
    static simtime_t windowEnd(simtime_t slotStart) { return slotStart + SimTime(1979, SIMTIME_US); }

    void reset(simtime_t now)
    {
        for (auto& samples : history)
            samples.clear();
        lastSample = now;
    }

    void sample(const std::array<const Radio *, 2>& receivers, simtime_t now)
    {
        if (now <= lastSample)
            return;
        for (size_t channel = 0; channel < receivers.size(); ++channel) {
            auto& samples = history[channel];
            const auto power = receivedPower(receivers[channel], lastSample, now);
            // INET scalar power is piecewise constant. A newer, lower level
            // outlives every larger level it replaces in the rolling minimum.
            power->partition(interval(lastSample, now), [&](const auto& part, const auto *function) {
                const auto end = std::get<0>(part.getUpper());
                if (end <= std::get<0>(part.getLower()))
                    return;
                const auto level = function->getValue(part.getLower());
                while (!samples.empty() && samples.back().power >= level)
                    samples.pop_back();
                samples.push_back({end, level});
            });
            while (!samples.empty() && samples.front().end <= now - SimTime(60))
                samples.pop_front();
        }
        lastSample = now;
    }

    bool isBusy(int channel, const Radio *receiver, simtime_t slotStart) const
    {
        const auto& samples = history[channel];
        if (samples.empty() || receiver->getRadioMode() != Radio::RADIO_MODE_RECEIVER)
            return true;
        // M.1371-5 §4.3.1.3 specifies +10 dB, with limits of −107 and −7 dBm.
        const auto threshold = std::clamp(samples.front().power.get() * 10, std::pow(10.0, -13.7), std::pow(10.0, -3.7));
        const auto start = windowStart(slotStart);
        const auto end = windowEnd(slotStart);
        return receivedPower(receiver, start, end)->getMax(interval(start, end)).get() > threshold;
    }
};

} // namespace inet::vdes::asm_

#endif

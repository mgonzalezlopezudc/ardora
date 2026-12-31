// SPDX-License-Identifier: LGPL-3.0-or-later
#include "ardora/physicallayer/wireless/janus/JanusSampleChannel.h"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <sstream>
#include <string>
#include <omnetpp.h>

namespace inet::physicallayer {

void JanusSampleChannel::load(const char *file)
{
    if (!file || !*file) {
        times.clear(); delays.clear(); gains.clear();
        return;
    }
    std::ifstream input(file);
    if (!input)
        throw omnetpp::cRuntimeError("Cannot open JANUS sample channel '%s'", file);
    std::string line;
    if (!std::getline(input, line) || (line != "time_s,delay_s,gain" && line != "time_s,delay_s,gain\r"))
        throw omnetpp::cRuntimeError("Invalid JANUS sample channel header in '%s'", file);
    std::vector<double> newTimes, newDelays;
    std::vector<std::vector<double>> newGains;
    size_t row = 1;
    auto finishSnapshot = [&]() {
        if (!newGains.empty() && newGains.back().size() != newDelays.size())
            throw omnetpp::cRuntimeError("Incomplete JANUS sample channel snapshot in '%s'", file);
    };
    while (std::getline(input, line)) {
        ++row;
        std::istringstream parser(line);
        double time, delay, gain;
        char comma1, comma2;
        if (!(parser >> time >> comma1 >> delay >> comma2 >> gain) || comma1 != ',' || comma2 != ',' ||
                !std::isfinite(time) || !std::isfinite(delay) || !std::isfinite(gain) || delay < 0)
            throw omnetpp::cRuntimeError("Invalid JANUS sample channel row %zu in '%s'", row, file);
        parser >> std::ws;
        if (!parser.eof())
            throw omnetpp::cRuntimeError("Invalid JANUS sample channel row %zu in '%s'", row, file);
        if (newTimes.empty() || time != newTimes.back()) {
            finishSnapshot();
            if (!newTimes.empty() && time <= newTimes.back())
                throw omnetpp::cRuntimeError("JANUS sample channel times must increase in '%s'", file);
            newTimes.push_back(time);
            newGains.emplace_back();
        }
        size_t index = newGains.back().size();
        if (newTimes.size() == 1) {
            if (!newDelays.empty() && delay <= newDelays.back())
                throw omnetpp::cRuntimeError("JANUS sample channel delays must increase in '%s'", file);
            newDelays.push_back(delay);
        }
        else if (index >= newDelays.size() || delay != newDelays[index])
            throw omnetpp::cRuntimeError("JANUS sample channel delay grids differ in '%s'", file);
        newGains.back().push_back(gain);
    }
    if (input.bad() || newTimes.empty())
        throw omnetpp::cRuntimeError("Empty or unreadable JANUS sample channel '%s'", file);
    finishSnapshot();
    times.swap(newTimes); delays.swap(newDelays); gains.swap(newGains);
}

void JanusSampleChannel::apply(std::vector<double>& samples, double sampleRate, double firstSampleTimeSeconds) const
{
    if (!std::isfinite(sampleRate) || sampleRate <= 0 || !std::isfinite(firstSampleTimeSeconds))
        throw omnetpp::cRuntimeError("Invalid JANUS sample channel sample rate or start time");
    if (empty() || samples.empty())
        return;
    const auto input = samples;
    size_t snapshot = 0;
    for (size_t n = 0; n < samples.size(); ++n) {
        double time = firstSampleTimeSeconds + n / sampleRate;
        while (snapshot + 1 < times.size() && time >= times[snapshot + 1])
            ++snapshot;
        double weight = snapshot + 1 < times.size() && time > times[snapshot]
                ? (time - times[snapshot]) / (times[snapshot + 1] - times[snapshot]) : 0;
        double value = 0;
        for (size_t k = 0; k < delays.size(); ++k) {
            double position = static_cast<double>(n) - delays[k] * sampleRate;
            if (position <= -1 || position >= input.size())
                continue;
            auto left = static_cast<long long>(std::floor(position));
            double fraction = position - left;
            double x0 = left >= 0 ? input[left] : 0;
            double x1 = left + 1 >= 0 && static_cast<size_t>(left + 1) < input.size() ? input[left + 1] : 0;
            double gain = gains[snapshot][k];
            if (weight != 0)
                gain += weight * (gains[snapshot + 1][k] - gain);
            value += gain * (x0 + fraction * (x1 - x0));
        }
        samples[n] = value;
    }
}

} // namespace inet::physicallayer

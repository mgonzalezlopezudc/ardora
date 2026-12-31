// SPDX-License-Identifier: LGPL-3.0-or-later

#include "ardora/physicallayer/wireless/ais/AisTransmitter.h"

#include <array>

#include "ardora/linklayer/ais/AisFrameCodec.h"
#include "inet/mobility/contract/IMobility.h"
#include "inet/physicallayer/wireless/common/contract/packetlevel/SignalTag_m.h"
#include "inet/physicallayer/wireless/generic/GenericTransmission.h"

namespace inet::physicallayer {

Define_Module(AisTransmitter);

AisGmskSamples::AisGmskSamples(const std::vector<bool>& levels, int rate, W power) :
    TransmissionSampleModel(0, 0, levels.size() * rate, 9600 * rate, new std::vector<W>(levels.size() * rate, power))
{
    // M.1371-6 Table 3. Filter the NRZI levels with a unit-area Gaussian
    // (BT = 0.4) before integrating frequency with modulation index 0.5.
    const double sigma = std::sqrt(std::log(2.0)) * rate / (2 * M_PI * 0.4);
    const int radius = std::ceil(4 * sigma);
    std::vector<double> taps;
    double sum = 0;
    for (int j = -radius; j <= radius; ++j) {
        taps.push_back(std::exp(-0.5 * j * j / (sigma * sigma)));
        sum += taps.back();
    }
    const int sampleCount = getDataSampleLength();
    const auto phaseIncrement = [&](int i) {
        double frequency = 0;
        for (int j = -radius; j <= radius; ++j)
            if (i + j >= 0 && i + j < sampleCount)
                frequency += taps[j + radius] * (levels[(i + j) / rate] ? 1 : -1);
        return M_PI * 0.5 * frequency / (sum * rate);
    };

    // At BT = 0.4 the filter reaches at most two bits on either side.
    // Reuse increments for identical five-bit patterns, keeping phase continuous.
    std::array<std::vector<double>, 32> increments;
    double phase = 0;
    envelope.reserve(sampleCount);
    for (int bit = 0; bit < static_cast<int>(levels.size()); ++bit) {
        const int first = bit * rate;
        if (bit < 2 || bit + 2 >= static_cast<int>(levels.size())) {
            // The filter is truncated at the ends of the burst.
            for (int i = first; i < first + rate; ++i) {
                envelope.push_back(std::polar(1.0, phase));
                phase += phaseIncrement(i);
            }
            continue;
        }
        unsigned pattern = 0;
        for (int j = -2; j <= 2; ++j)
            pattern = pattern * 2 + levels[bit + j];
        auto& steps = increments[pattern];
        if (steps.empty()) {
            steps.reserve(rate);
            for (int i = first; i < first + rate; ++i)
                steps.push_back(phaseIncrement(i));
        }
        for (double step : steps) {
            envelope.push_back(std::polar(1.0, phase));
            phase += step;
        }
    }
}

const ITransmission *AisTransmitter::createTransmission(const IRadio *radio, const Packet *packet, simtime_t startTime) const
{
    const auto band = packet->getTag<SignalBandReq>();
    const auto power = packet->getTag<SignalPowerReq>();
    const auto ramp = ais::aisBitTime(par("rampUpBits").intValue());
    const auto duration = ais::aisBitTime(packet->getDataLength().get<b>());
    auto mobility = radio->getAntenna()->getMobility();
    const auto position = mobility->getCurrentPosition();
    const auto orientation = mobility->getCurrentAngularPosition();
    const auto rate = par("samplesPerBit").intValue();
    if (rate < 0 || rate > 256)
        throw cRuntimeError("AIS samplesPerBit must be between 0 and 256");
    std::unique_ptr<AisGmskSamples> samples;
    if (rate)
        samples = std::make_unique<AisGmskSamples>(packet->peekDataAsBits()->getBits(), rate, power->getPower());
    auto analog = getAnalogModel()->createAnalogModel(ramp, SIMTIME_ZERO, duration,
        band->getCenterFrequency(), band->getBandwidth(), power->getPower());
    return new GenericTransmission(radio, packet, startTime, startTime + ramp + duration,
        ramp, SIMTIME_ZERO, duration, position, position, orientation, orientation,
        nullptr, nullptr, nullptr, samples.release(), analog);
}

} // namespace inet::physicallayer

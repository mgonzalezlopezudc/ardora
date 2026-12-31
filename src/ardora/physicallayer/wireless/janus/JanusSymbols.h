// SPDX-License-Identifier: LGPL-3.0-or-later

#ifndef __ARDORA_JANUSSYMBOLS_H
#define __ARDORA_JANUSSYMBOLS_H

#include "inet/common/geometry/common/Coord.h"
#include "inet/physicallayer/wireless/common/radio/bitlevel/SignalSymbolModel.h"
#include "ardora/physicallayer/wireless/janus/JanusPhyProfile.h"

namespace inet::physicallayer {

// INET's symbol interface covers header and data. Keep the acquisition
// sequence separately so the PHY header remains empty.
class INET_API JanusSymbols : public TransmissionSymbolModel
{
  private:
    struct Tone : ISymbol {
        uint8_t bin;
        explicit Tone(uint8_t bin) : bin(bin) {}
    };
    std::vector<uint8_t> preamble;
    bool tapered;
    Coord velocity;

    // Integral of the squared rising half-cosine over a normalized chip.
    static double edgeEnergy(double t)
    {
        const double phase = M_PI * t / 0.025;
        return 0.375 * t + 0.025 / M_PI * (std::sin(2 * phase) / 16 - std::sin(phase) / 2);
    }

    static double accumulatedEnergy(double t)
    {
        if (t <= 0.025)
            return edgeEnergy(t);
        if (t >= 0.975)
            return 0.96875 - edgeEnergy(1 - t);
        return t - 0.015625;
    }

  public:
    JanusSymbols(const std::vector<uint8_t>& bins, double rate, bool tapered = false, Coord velocity = Coord::ZERO) :
        TransmissionSymbolModel(0, rate, bins.size() - janus::preambleChips, rate, nullptr, nullptr, nullptr),
        preamble(bins.begin(), bins.begin() + janus::preambleChips), tapered(tapered), velocity(velocity)
    {
        auto data = new std::vector<const ISymbol *>();
        symbols = data; // SignalSymbolModel owns the vector and its entries.
        data->reserve(dataSymbolLength);
        for (size_t i = preamble.size(); i < bins.size(); ++i)
            data->push_back(new Tone(bins[i]));
    }

    const Coord& getSourceVelocity() const { return velocity; }

    // ANEP-87 A v2 §2.1.9. Phase runs from 0 to 1 within each chip.
    double amplitude(double phase) const
    {
        const double edge = std::min(phase, 1 - phase);
        return !tapered || edge >= 0.025 ? 1 : 0.5 * (1 - std::cos(M_PI * edge / 0.025));
    }

    double meanPowerFactor(double begin, double end) const
    {
        return tapered ? (accumulatedEnergy(end) - accumulatedEnergy(begin)) / (end - begin) : 1;
    }

    uint8_t getBin(size_t chip) const
    {
        return chip < preamble.size() ? preamble[chip] :
            static_cast<const Tone *>(symbols->at(chip - preamble.size()))->bin;
    }
};

} // namespace inet::physicallayer

#endif

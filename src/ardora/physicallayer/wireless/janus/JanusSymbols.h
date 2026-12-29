// SPDX-License-Identifier: LGPL-3.0-or-later

#ifndef __ARDORA_JANUSSYMBOLS_H
#define __ARDORA_JANUSSYMBOLS_H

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

  public:
    JanusSymbols(const std::vector<uint8_t>& bins, double rate) :
        TransmissionSymbolModel(0, rate, bins.size() - janus::preambleChips, rate, nullptr, nullptr, nullptr),
        preamble(bins.begin(), bins.begin() + janus::preambleChips)
    {
        auto data = new std::vector<const ISymbol *>();
        symbols = data; // SignalSymbolModel owns the vector and its entries.
        data->reserve(dataSymbolLength);
        for (size_t i = preamble.size(); i < bins.size(); ++i)
            data->push_back(new Tone(bins[i]));
    }

    uint8_t getBin(size_t chip) const
    {
        return chip < preamble.size() ? preamble[chip] :
            static_cast<const Tone *>(symbols->at(chip - preamble.size()))->bin;
    }
};

} // namespace inet::physicallayer

#endif

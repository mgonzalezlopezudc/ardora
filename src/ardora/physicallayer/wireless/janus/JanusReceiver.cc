// SPDX-License-Identifier: LGPL-3.0-or-later

#include "ardora/physicallayer/wireless/janus/JanusCargo.h"
#include "ardora/physicallayer/wireless/janus/JanusSymbols.h"
#include "inet/physicallayer/wireless/common/analogmodel/dimensional/DimensionalNoise.h"
#include "inet/physicallayer/wireless/common/analogmodel/dimensional/DimensionalReceptionAnalogModel.h"
#include "inet/physicallayer/wireless/common/radio/packetlevel/ReceptionDecision.h"
#include "inet/physicallayer/wireless/common/radio/packetlevel/ReceptionResult.h"
#include "inet/physicallayer/wireless/generic/GenericReceiver.h"

namespace inet::physicallayer {

namespace {

// The medium supplies a band-wide power density. Concentrate each JANUS
// chip's received energy in its selected rectangular slot. Non-JANUS
// interference and background noise already have their own spectra.
struct Burst
{
    const IReception *reception;
    const DimensionalReceptionAnalogModel *analog;
    const JanusSymbols *symbols;
    int count;
    Hz width;
    Hz low;

    explicit Burst(const IReception *rx) :
        reception(rx),
        analog(check_and_cast<const DimensionalReceptionAnalogModel *>(rx->getAnalogModel())),
        symbols(dynamic_cast<const JanusSymbols *>(rx->getTransmission()->getSymbolModel())),
        count(symbols ? janus::preambleChips + symbols->getDataSymbolLength() : 1),
        width(analog->getBandwidth() / 26.0),
        low(analog->getCenterFrequency() - analog->getBandwidth() / 2.0) {}

    simtime_t boundary(int i) const
    {
        return reception->getStartTime() + reception->getDuration() * (double(i) / count);
    }

    Hz lowerEdge(int i) const { return low + width * symbols->getBin(i); }

    double energy(simtime_t start, simtime_t end, Hz lower, Hz upper) const
    {
        auto first = std::max(start, reception->getStartTime());
        auto last = std::min(end, reception->getEndTime());
        if (last <= first)
            return 0;
        if (!symbols)
            return analog->getPower()->getIntegral({{simsec(first), lower}, {simsec(last), upper}, 3, 0, 0}).get();
        // Begin one chip early to include a rounded boundary. Clip both
        // dimensions, including when interferers run at another chip rate.
        int index = std::max(0, int((first - reception->getStartTime()) / reception->getDuration() * count) - 1);
        double total = 0;
        for (; index < count && boundary(index) < last; ++index) {
            const auto begin = std::max(first, boundary(index));
            const auto finish = std::min(last, boundary(index + 1));
            const auto left = std::max(lower, lowerEdge(index));
            const auto right = std::min(upper, lowerEdge(index) + width);
            if (begin < finish && left < right)
                total += 26 * analog->getPower()->getIntegral({{simsec(begin), left}, {simsec(finish), right}, 3, 0, 0}).get();
        }
        return total;
    }
};

struct JanusDecision : ReceptionDecision
{
    const std::vector<uint8_t> decoded;
    JanusDecision(const IReception *rx, bool possible, bool attempted, std::vector<uint8_t> bytes) :
        ReceptionDecision(rx, IRadioSignal::SIGNAL_PART_WHOLE, possible, attempted, !bytes.empty()), decoded(std::move(bytes)) {}
};

} // namespace

class JanusReceiver : public GenericReceiver
{
  private:
    bool chipDecoding = false;

    std::vector<uint8_t> decode(const IReception *rx, const IInterference *interference) const
    {
        const Burst signal(rx);
        std::vector<Burst> others;
        for (auto arrival : *interference->getInterferingReceptions())
            others.emplace_back(arrival);
        auto background = check_and_cast_nullable<const DimensionalNoise *>(interference->getBackgroundNoise());
        std::vector<uint8_t> bins(signal.count);
        for (int i = 0; i < signal.count; ++i) {
            const auto start = signal.boundary(i);
            const auto end = signal.boundary(i + 1);
            const auto low = signal.lowerEdge(i);
            const auto high = low + signal.width;
            double noise = background ? background->getPower()->getIntegral({{simsec(start), low}, {simsec(end), high}, 3, 0, 0}).get() : 0;
            for (const auto& other : others)
                noise += other.energy(start, end, low, high);
            const double wanted = signal.energy(start, end, low, high);
            bins[i] = ignoreInterference || wanted > noise * snirThreshold ? signal.symbols->getBin(i) : 255;
        }
        auto bytes = janus::correctJanusFrame(bins);
        if (!bytes.empty() || signal.count == janus::baselineChips)
            return bytes;
        bins.resize(janus::baselineChips);
        return janus::correctJanusFrame(bins);
    }

  protected:
    void initialize(int stage) override
    {
        GenericReceiver::initialize(stage);
        if (stage == INITSTAGE_LOCAL)
            chipDecoding = par("chipDecoding");
    }

  public:
    bool computeIsReceptionPossible(const IListening *listening, const IReception *rx, IRadioSignal::SignalPart part) const override
    {
        if (dynamic_cast<const JanusSymbols *>(rx->getTransmission()->getSymbolModel())) {
            auto radio = getParentModule();
            auto band = check_and_cast<const DimensionalReceptionAnalogModel *>(rx->getAnalogModel());
            const Hz bandwidth(radio->par("bandwidth"));
            if (band->getCenterFrequency() != Hz(radio->par("centerFrequency")) || band->getBandwidth() != bandwidth ||
                rx->getTransmission()->getPreambleDuration() != janus::janusChipDuration(bandwidth, janus::preambleChips) * radio->par("chipMultiplier").intValue())
                return false;
        }
        return GenericReceiver::computeIsReceptionPossible(listening, rx, part);
    }

    const IReceptionDecision *computeReceptionDecision(const IListening *listening, const IReception *rx,
            IRadioSignal::SignalPart part, const IInterference *interference, const ISnir *snir) const override
    {
        if (!chipDecoding || !dynamic_cast<const JanusSymbols *>(rx->getTransmission()->getSymbolModel()))
            return GenericReceiver::computeReceptionDecision(listening, rx, part, interference, snir);
        if (part != IRadioSignal::SIGNAL_PART_WHOLE)
            throw cRuntimeError("JANUS chip decoding requires whole-signal reception");
        const bool possible = computeIsReceptionPossible(listening, rx, part);
        const bool attempted = possible && computeIsReceptionAttempted(listening, rx, part, interference);
        return new JanusDecision(rx, possible, attempted, attempted ? decode(rx, interference) : std::vector<uint8_t>{});
    }

    const IReceptionResult *computeReceptionResult(const IListening *listening, const IReception *rx,
            const IInterference *interference, const ISnir *snir, const std::vector<const IReceptionDecision *> *decisions) const override
    {
        auto base = GenericReceiver::computeReceptionResult(listening, rx, interference, snir, decisions);
        auto decision = dynamic_cast<const JanusDecision *>(decisions->at(0));
        if (!decision || !decision->isReceptionSuccessful())
            return base;
        // A unique path supplies the received bytes. The MAC still verifies
        // both CRCs. Keep a failed cargo block distinct from a short frame.
        auto packet = base->getPacket()->dup();
        auto bytes = decision->decoded;
        if (packet->getDataLength() > B(8)) {
            bytes = janus::encodeJanusTones(bytes);
            bytes.resize(packet->getDataLength().get<B>(), 255);
        }
        packet->eraseAll();
        packet->insertAtBack(makeShared<BytesChunk>(bytes));
        auto copy = new std::vector<const IReceptionDecision *>(*decisions);
        delete base;
        return new ReceptionResult(rx, copy, packet);
    }
};

Define_Module(JanusReceiver);

} // namespace inet::physicallayer

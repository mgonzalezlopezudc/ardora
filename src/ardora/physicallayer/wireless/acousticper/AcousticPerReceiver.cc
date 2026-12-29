// SPDX-License-Identifier: LGPL-3.0-or-later

#include "ardora/physicallayer/wireless/acousticper/AcousticPerMedium.h"
#include "ardora/physicallayer/wireless/acousticimport/ChannelSha256.h"
#include <fstream>
#include <iterator>
#include "ardora/physicallayer/wireless/acousticper/AcousticPerReceiver.h"
#include "ardora/physicallayer/wireless/acousticper/AcousticPerTransmission.h"
#include "inet/physicallayer/wireless/common/analogmodel/dimensional/DimensionalSnir.h"
#include "inet/physicallayer/wireless/common/contract/packetlevel/INarrowbandSignalAnalogModel.h"
#include "inet/physicallayer/wireless/common/contract/packetlevel/SignalTag_m.h"
#include "inet/physicallayer/wireless/common/radio/packetlevel/ReceptionResult.h"

namespace inet::physicallayer {

/**
 * @ingroup maritime_acoustic
 *
 * Keeps the outcome of a whole-signal packet error trial with the reception decision.
 */
class AcousticPerDecision : public ReceptionDecision
{
  public:
    const double prediction;
    AcousticPerDecision(const IReception *reception, IRadioSignal::SignalPart part, bool possible, bool attempted, bool successful, double prediction) :
        ReceptionDecision(reception, part, possible, attempted, successful), prediction(prediction) {}
};

Define_Module(AcousticPerReceiver);

void AcousticPerReceiver::initialize(int stage)
{
    GenericReceiver::initialize(stage);
    if (stage == INITSTAGE_LOCAL) {
        profile = std::make_unique<AcousticPerProfile>(resolveResourcePath(par("metadataFile")).c_str());
        if (profile->profileId != par("profileId").stringValue() || profile->payloadBits != b(par("payloadLength")).get() ||
            (!profile->phasedTiming && profile->bitrate != bps(par("profileBitrate")).get()) ||
            profile->statistic != par("snirStatistic").stringValue())
            throw cRuntimeError("Acoustic PER receiver configuration does not match profile metadata");
        if (par("twoBandBpsk") && (profile->profileId != "bpsk-136" || profile->frameBits != 136 ||
                profile->payloadBits != 40 || profile->bitrate != 13600 || profile->statistic != "mean" ||
                profile->centerFrequencyHz != 11520 || profile->bandwidthHz != 4160))
            throw cRuntimeError("Expected the bpsk-136 whole-frame profile for twoBandBpsk");
        auto tablePath = resolveResourcePath(par("tableFile"));
        if (profile->qualifiedFieldProfile) {
            auto analog = getSubmodule("analogModel");
            if (!analog || !analog->hasPar("defaultSensitivity") ||
                    analog->par("defaultSensitivity").doubleValueInUnit("dBm") != profile->sensitivityDbm)
                throw cRuntimeError("Qualified JANUS PER sensitivity does not match the receiver");
            std::ifstream input(tablePath, std::ios::binary);
            if (!input)
                throw cRuntimeError("Cannot open qualified JANUS PER table");
            std::string bytes((std::istreambuf_iterator<char>(input)), std::istreambuf_iterator<char>());
            if (channelimport::sha256(bytes) != profile->tableSha256)
                throw cRuntimeError("Qualified JANUS PER table digest mismatch");
        }
        table = std::make_unique<AcousticPerTable>(tablePath.c_str());
    }
}

void AcousticPerReceiver::finish()
{
    recordScalar("PER attempts", attemptCount);
    recordScalar("PER failures", failureCount);
    recordScalar("PER outside table range", outOfRangeCount);
}

bool AcousticPerReceiver::computeIsReceptionPossible(const IListening *listening, const IReception *reception, IRadioSignal::SignalPart part) const
{
    auto transmission = dynamic_cast<const AcousticPerTransmission *>(reception->getTransmission());
    auto band = transmission ? dynamic_cast<const INarrowbandSignalAnalogModel *>(transmission->getAnalogModel()) : nullptr;
    if (!transmission || transmission->getProfileId() != par("profileId").stringValue() ||
        transmission->getPayloadLength() != b(par("payloadLength")) ||
        transmission->getPacket()->getDataLength() != b(profile->frameBits) ||
        !band || band->getCenterFrequency().get() != profile->centerFrequencyHz || band->getBandwidth().get() != profile->bandwidthHz ||
        transmission->getPreambleDuration() != profile->preambleDuration ||
        transmission->getHeaderDuration() != profile->headerDuration ||
        transmission->getDataDuration() != profile->dataDuration ||
        transmission->getDuration() != profile->preambleDuration + profile->headerDuration + profile->dataDuration)
        return false;
    return GenericReceiver::computeIsReceptionPossible(listening, reception, part);
}

bool AcousticPerReceiver::computeIsReceptionSuccessful(const IListening *, const IReception *, IRadioSignal::SignalPart, const IInterference *, const ISnir *) const
{
    throw cRuntimeError("Acoustic PER outcome must be queried from its paired medium");
}

const IReceptionDecision *AcousticPerReceiver::computeReceptionDecision(const IListening *, const IReception *, IRadioSignal::SignalPart, const IInterference *, const ISnir *) const
{
    throw cRuntimeError("Acoustic PER outcome must be queried from its paired medium");
}

const IReceptionDecision *AcousticPerReceiver::commitDecision(const IListening *listening, const IReception *reception, IRadioSignal::SignalPart part, const IInterference *interference, const ISnir *snir) const
{
    auto radio = reception->getReceiverRadio();
    auto perMedium = dynamic_cast<const AcousticPerMedium *>(radio->getMedium());
    if (!perMedium || !perMedium->isAuthorized(radio, reception->getTransmission()) || part != IRadioSignal::SIGNAL_PART_WHOLE)
        throw cRuntimeError("Unauthorized acoustic PER outcome computation");
    bool possible = computeIsReceptionPossible(listening, reception, part);
    bool attempted = possible && computeIsReceptionAttempted(listening, reception, part, interference);
    double prediction = NaN;
    bool success = false;
    if (attempted) {
        if (par("twoBandBpsk")) {
            auto spectrum = check_and_cast<const DimensionalSnir *>(snir)->getSnir();
            auto band = [&](double low, double high) {
                math::Interval<simsec, Hz> interval({simsec(reception->getStartTime()), Hz(low)},
                        {simsec(reception->getEndTime()), Hz(high)}, 0b11, 0, 0);
                return table->lookup(spectrum->getMean(interval));
            };
            auto lower = band(9440, 11520);
            auto upper = band(11520, 13600);
            // Each band carries half the bits of the flat AWGN calibration frame.
            // Independent bit errors give half-frame success sqrt(1 - PER).
            // Rationalize 1 - sqrt(success) so a small interior PER still draws once.
            double p = lower.first, q = upper.first;
            double success = std::sqrt((1 - p) * (1 - q));
            prediction = p == q ? p : success < 0.5 ? 1 - success : (p + (1 - p) * q) / (1 + success);
            outOfRangeCount += lower.second || upper.second;
        }
        else {
            auto value = table->lookup(profile->statistic == "min" ? snir->getMin() : snir->getMean());
            if (profile->qualifiedFieldProfile && value.second)
                throw cRuntimeError("Qualified JANUS PER SNIR outside calibrated domain");
            prediction = value.first;
            outOfRangeCount += value.second;
        }
        attemptCount++;
        success = prediction == 0 || (prediction != 1 && getRNG(0)->doubleRand() >= prediction);
        failureCount += !success;
    }
    return new AcousticPerDecision(reception, part, possible, attempted, success, prediction);
}

const IReceptionResult *AcousticPerReceiver::computeReceptionResult(const IListening *listening, const IReception *reception, const IInterference *interference, const ISnir *snir, const std::vector<const IReceptionDecision *> *decisions) const
{
    auto decision = check_and_cast<const AcousticPerDecision *>(decisions->at(0));
    auto base = GenericReceiver::computeReceptionResult(listening, reception, interference, snir, decisions);
    auto packet = base->getPacket()->dup();
    auto copiedDecisions = new std::vector<const IReceptionDecision *>(*decisions);
    delete base;
    auto tag = packet->addTagIfAbsent<ErrorRateInd>();
    tag->setPacketErrorRate(decision->prediction);
    tag->setBitErrorRate(NaN);
    tag->setSymbolErrorRate(NaN);
    return new ReceptionResult(reception, copiedDecisions, packet);
}

} // namespace inet::physicallayer

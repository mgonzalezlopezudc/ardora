// SPDX-License-Identifier: LGPL-3.0-or-later

#include "ardora/physicallayer/wireless/vdes/VdesCoSiteRadio.h"

#include <algorithm>

#include "ardora/physicallayer/wireless/vdes/VdeSatBulletinDetector.h"
#include "ardora/physicallayer/wireless/vdes/VdesModeReq_m.h"
#include "inet/physicallayer/wireless/common/analogmodel/scalar/ScalarReceptionAnalogModel.h"
#include "inet/physicallayer/wireless/common/contract/packetlevel/IInterference.h"

#include "inet/physicallayer/wireless/common/signal/WirelessSignal.h"

namespace inet::physicallayer {

Define_Module(VdesCoSiteRadio);

void VdesCoSiteRadio::initialize(int stage)
{
    AisTunableRadio::initialize(stage);
    if (stage == INITSTAGE_LOCAL) {
        coordinator = check_and_cast<const IVdesOwnTransmissionState *>(getModuleByPath(par("transmissionCoordinatorModule")));
        const auto value = par("vdesService").intValue();
        if (value < 0 || value > 3)
            throw cRuntimeError("Invalid VDES reception service");
        service = static_cast<IVdesOwnTransmissionState::Service>(value);
        const double threshold = par("bulletinCorrelation");
        if (!(threshold >= 0 && threshold <= 1))
            throw cRuntimeError("Invalid bulletin correlation threshold");
        coSiteDrop = registerSignal("coSiteDrop");
    }
}

std::optional<uint8_t> VdesCoSiteRadio::observeTraining(const ITransmission *transmission)
{
    const auto wanted = medium->getReception(this, transmission);
    const auto band = check_and_cast<const ScalarReceptionAnalogModel *>(wanted->getAnalogModel());
    // Reconstruct just the carrier-corrected training sequences from
    // overlapping arrivals. Scalar receptions supply power and delay,
    // but no phase, noise samples or payload waveform.
    constexpr int chips = 384;
    std::vector<std::complex<double>> capture(3 * chips);
    const auto add = [&](const IReception *arrival) {
        const auto tx = arrival->getTransmission();
        const auto packet = tx->getPacket();
        const auto mode = packet ? packet->findTag<VdesModeReq>() : nullptr;
        if (!mode || (mode->getLinkId() != 25 && mode->getLinkId() != 32))
            return false;
        const auto analog = check_and_cast<const ScalarReceptionAnalogModel *>(arrival->getAnalogModel());
        if (analog->getCenterFrequency() != band->getCenterFrequency() || analog->getBandwidth() != band->getBandwidth())
            return false;
        const auto offset = std::lround((arrival->getStartTime() - wanted->getStartTime()).dbl() * 4200 * 8);
        if (std::abs(offset) >= chips)
            return false;
        const auto transmitter = check_and_cast<const cModule *>(tx->getTransmitterRadio()->getTransmitter());
        const auto sequence = vdeSatTrainingSequence(transmitter->par("satelliteSpreadingCode").intValue());
        const auto amplitude = std::sqrt(analog->getPower().get());
        for (int i = 0; i < chips; ++i)
            capture[chips + offset + i] += amplitude * sequence[i];
        return true;
    };
    if (!add(wanted))
        return std::nullopt;
    const auto interference = medium->getInterference(this, transmission);
    for (const auto arrival : *interference->getInterferingReceptions())
        add(arrival);
    // Resolve distinct delays even when two satellites reuse a code.
    // The correlator receives only the composite chip stream.
    std::array<std::vector<size_t>, 2> matches;
    const auto peaks = detectVdeSatBulletins(capture, par("bulletinCorrelation").doubleValue(), {0}, &matches);
    for (int code = 0; code < 2; ++code)
        for (auto start : matches[code])
            emit(registerSignal(code ? "bulletinSS1Offset" : "bulletinSS0Offset"), intval_t(start) - chips);
    emit(registerSignal("bulletinCodes"), (peaks[0] ? 1L : 0L) | (peaks[1] ? 2L : 0L));

    // The capture includes one training length before the attempted burst.
    // Peaks at other delays belong to different arrivals.
    const bool ss0 = std::find(matches[0].begin(), matches[0].end(), chips) != matches[0].end();
    const bool ss1 = std::find(matches[1].begin(), matches[1].end(), chips) != matches[1].end();
    if (ss0 == ss1)
        return std::nullopt;
    return ss1 ? 1 : 0;
}

void VdesCoSiteRadio::sendUp(Packet *packet)
{
    if (receptionCode)
        packet->addTag<VdeSatTrainingInd>()->setCode(*receptionCode);
    AisTunableRadio::sendUp(packet);
}

void VdesCoSiteRadio::endReception(cMessage *timer)
{
    if (std::find(attemptedReceptionTimers.begin(), attemptedReceptionTimers.end(), timer) != attemptedReceptionTimers.end()) {
        const auto signal = check_and_cast<const WirelessSignal *>(timer->getControlInfo());
        const auto arrival = signal->getArrival();
        if (coordinator->impairsReception(service, arrival->getStartTime(), arrival->getEndTime())) {
            abortReception(timer);
            emit(coSiteDrop, 1L);
        }
        else if (service == IVdesOwnTransmissionState::Service::SAT && par("bulletinCorrelation").doubleValue() > 0)
            receptionCode = observeTraining(signal->getTransmission());
    }
    // INET delivers the completed packet synchronously through sendUp().
    AisTunableRadio::endReception(timer);
    receptionCode.reset();
}

} // namespace inet::physicallayer

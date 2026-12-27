// SPDX-License-Identifier: LGPL-3.0-or-later

#include <algorithm>
#include <cmath>
#include <complex>
#include <fstream>
#include <vector>

#include "ardora/physicallayer/wireless/acoustic/AcousticPathLoss.h"
#include "inet/common/math/Functions.h"
#include "inet/common/Simsignals.h"
#include "inet/common/packet/Packet.h"
#include "inet/physicallayer/wireless/common/contract/packetlevel/SignalTag_m.h"
#include "inet/physicallayer/wireless/common/analogmodel/dimensional/DimensionalMediumAnalogModel.h"
#include "inet/physicallayer/wireless/common/analogmodel/dimensional/DimensionalSignalAnalogModel.h"
#include "inet/physicallayer/wireless/common/base/packetlevel/PropagationBase.h"
#include "inet/physicallayer/wireless/common/signal/Arrival.h"

namespace inet::physicallayer {

namespace {

struct Ray
{
    m length;
    simtime_t delay;
    double retainedPower;
};

class MultipathArrival : public Arrival
{
  public:
    const std::vector<Ray> rays;

    MultipathArrival(const ITransmission *tx, const Coord& position, const Quaternion& orientation,
                    std::vector<Ray> rays, simtime_t lastDelay) :
        Arrival(rays.front().delay, lastDelay, tx->getStartTime() + rays.front().delay, tx->getEndTime() + lastDelay,
                tx->getPreambleDuration(), tx->getHeaderDuration(), tx->getDataDuration(), position, position, orientation, orientation),
        rays(std::move(rays))
    {}
};

} // namespace

class AcousticMultipathAnalogModel : public DimensionalMediumAnalogModel
{
  public:
    virtual const Ptr<const IFunction<WpHz, Domain<simsec, Hz>>> computeReceptionPower(
            const IRadio *radio, const ITransmission *tx, const IArrival *arrival) const override
    {
        const auto *paths = check_and_cast<const MultipathArrival *>(arrival);
        const auto *loss = check_and_cast<const AcousticPathLoss *>(radio->getMedium()->getPathLoss());
        const auto *signal = check_and_cast<const DimensionalSignalAnalogModel *>(tx->getAnalogModel());
        const auto *radioModule = check_and_cast<const cModule *>(radio);
        const auto *mediumModule = check_and_cast<const cModule *>(radio->getMedium());
        const auto rxGain = radio->getAntenna()->getGain();
        const auto *txGain = tx->getTransmitterAntennaGain();
        if (radioModule->par("separateReceptionParts").boolValue() ||
            loss->par("enableDopplerPenalty").boolValue() || mediumModule->getSubmodule("obstacleLoss") ||
            rxGain->getMinGain() != 1 || rxGain->getMaxGain() != 1 ||
            txGain->getMinGain() != 1 || txGain->getMaxGain() != 1)
            throw cRuntimeError("Acoustic multipath requires whole reception, unity gains, and no Doppler or obstacles");
        std::vector<Ptr<const IFunction<WpHz, Domain<simsec, Hz>>>> powers;
        double totalGain = 0;
        for (const auto& ray : paths->rays) {
            double gain = ray.retainedPower * loss->computeDistancePathLoss(
                    radio->getMedium()->getPropagation()->getPropagationSpeed(), signal->getCenterFrequency(), ray.length);
            totalGain += gain;
            auto shift = Point<simsec, Hz>(simsec(ray.delay), Hz(0));
            auto shifted = makeShared<DomainShiftedFunction<WpHz, Domain<simsec, Hz>>>(signal->getPower(), shift);
            auto attenuation = makeShared<ConstantFunction<double, Domain<simsec, Hz>>>(gain);
            powers.push_back(shifted->multiply(attenuation));
        }
        if (totalGain > 1)
            throw cRuntimeError("Summed multipath gain exceeds one, outside the far-field approximation");
        return makeShared<SummedFunction<WpHz, Domain<simsec, Hz>>>(powers);
    }
};

Define_Module(AcousticMultipathAnalogModel);

class AcousticMultipathPropagation : public PropagationBase
{
  protected:
    struct ReplayFrame {
        std::vector<double> phase;
        std::vector<std::pair<double, double>> taps;
    };
    std::vector<ReplayFrame> replay;
    simtime_t replayStart, replayPeriod;
    bool compensateReplayPhase = false;
    double surfaceZ = 0;
    double bottomDepth = 0;
    double surfacePower = 0;
    double bottomPower = 0;

    virtual void initialize(int stage) override
    {
        PropagationBase::initialize(stage);
        if (stage == INITSTAGE_LOCAL) {
            surfaceZ = par("surfaceZ");
            bottomDepth = par("bottomDepth");
            surfacePower = par("surfacePower");
            bottomPower = par("bottomPower");
            replayStart = par("replayStart");
            replayPeriod = par("replayPeriod");
            compensateReplayPhase = par("compensateReplayPhase");
            const char *replayFile = par("replayFile");
            if (*replayFile) {
                if (replayPeriod <= SIMTIME_ZERO)
                    throw cRuntimeError("Replay period must be positive");
                std::ifstream input(replayFile);
                if (!input)
                    throw cRuntimeError("Cannot open acoustic replay file %s", replayFile);
                int n, count;
                while (input >> n) {
                    if (!(input >> count))
                        throw cRuntimeError("Truncated replay frame header");
                    if (n < 2 || n > 10000 || count < 1 || count > 10000)
                        throw cRuntimeError("Invalid replay frame dimensions");
                    ReplayFrame frame;
                    frame.phase.resize(2 * n + 1);
                    for (auto& value : frame.phase)
                        if (!(input >> value) || !std::isfinite(value))
                            throw cRuntimeError("Invalid replay phase");
                    double sum = 0, previous = -1;
                    for (int i = 0; i < count; ++i) {
                        double delay, power;
                        if (!(input >> delay >> power) || !std::isfinite(delay) || !std::isfinite(power) || delay < previous || delay < 0 || power < 0)
                            throw cRuntimeError("Invalid replay tap");
                        frame.taps.emplace_back(delay, power);
                        previous = delay;
                        sum += power;
                    }
                    if (!std::isfinite(sum) || sum > 1.000000001 || frame.taps.front().first != 0)
                        throw cRuntimeError("Replay taps must start at zero and sum to at most one");
                    replay.push_back(std::move(frame));
                }
                if (!input.eof() || replay.empty())
                    throw cRuntimeError("Invalid or empty acoustic replay file");
            }
            if (!std::isfinite(surfaceZ) || !std::isfinite(bottomDepth) || bottomDepth <= 0 ||
                !std::isfinite(propagationSpeed.get()) || propagationSpeed <= mps(0) ||
                !(surfacePower >= 0 && surfacePower <= 1 && bottomPower >= 0 && bottomPower <= 1))
                throw cRuntimeError("Expected finite water depth and sound speed and reflection power fractions in [0,1]");
        }
    }

  public:
    virtual const IArrival *computeArrival(const ITransmission *tx, IMobility *mobility) const override
    {
        if (!dynamic_cast<const AcousticMultipathAnalogModel *>(tx->getMedium()->getAnalogModel()))
            throw cRuntimeError("Acoustic multipath propagation requires AcousticMultipathAnalogModel");
        const Coord start = tx->getStartPosition();
        const Coord end = mobility->getCurrentPosition();
        for (auto position : {start, end})
            if (!(position.z < surfaceZ && position.z > surfaceZ - bottomDepth))
                throw cRuntimeError("Multipath endpoints must be inside the water column");
        std::vector<Ray> rays;
        simtime_t lastDelay = SIMTIME_ZERO;
        if (!replay.empty()) {
            const simtime_t offset = tx->getStartTime() - replayStart;
            if (offset < SIMTIME_ZERO)
                throw cRuntimeError("Transmission precedes replay");
            const auto index = static_cast<size_t>(std::llround((offset / replayPeriod)));
            if (index >= replay.size() || offset != replayPeriod * index)
                throw cRuntimeError("Transmission outside replay samples");
            const auto& frame = replay[index];
            const size_t n = (frame.phase.size() - 1) / 2;
            const double step = compensateReplayPhase ? (frame.phase[n] - frame.phase[0]) / n : 0;
            std::complex<double> sum(0, 0);
            for (size_t i = 0; i < n; ++i)
                sum += std::polar(1.0, frame.phase[n + i] - step * i);
            const double retention = std::norm(sum / static_cast<double>(n));
            const m length(start.distance(end));
            const simtime_t baseDelay = (length / propagationSpeed).get<s>();
            for (const auto& tap : frame.taps) {
                const simtime_t delay = baseDelay + SimTime(tap.first);
                rays.push_back({length, delay, tap.second * retention});
                lastDelay = delay;
            }
            if (lastDelay - rays.front().delay >= tx->getDuration())
                throw cRuntimeError("Replay spread must be shorter than the transmitted frame");
            arrivalComputationCount++;
            return new MultipathArrival(tx, end, mobility->getCurrentAngularPosition(), std::move(rays), lastDelay);
        }
        auto addRay = [&](double imageZ, double fraction) {
            if (fraction == 0)
                return;
            m length(Coord(start.x, start.y, imageZ).distance(end));
            simtime_t delay = (length / propagationSpeed).get<s>();
            rays.push_back({length, delay, fraction});
            lastDelay = std::max(lastDelay, delay);
        };
        addRay(start.z, 1);
        addRay(2 * surfaceZ - start.z, surfacePower);
        addRay(2 * (surfaceZ - bottomDepth) - start.z, bottomPower);
        if (lastDelay - rays.front().delay >= tx->getDuration())
            throw cRuntimeError("Multipath spread must be shorter than the transmitted frame");
        arrivalComputationCount++;
        return new MultipathArrival(tx, end, mobility->getCurrentAngularPosition(), std::move(rays), lastDelay);
    }
};

Define_Module(AcousticMultipathPropagation);

class AcousticMultipathMeasurement : public cSimpleModule, public cListener
{
  protected:
    simsignal_t peakSignal = SIMSIGNAL_NULL;
    simsignal_t meanSignal = SIMSIGNAL_NULL;
    simsignal_t decodedSignal = SIMSIGNAL_NULL;

    virtual void initialize() override
    {
        peakSignal = registerSignal("peakSnir");
        meanSignal = registerSignal("meanSnir");
        decodedSignal = registerSignal("decoded");
        auto observedRadio = getModuleByPath(par("radioModule").stringValue());
        observedRadio->subscribe(packetSentToUpperSignal, this);
    }

    virtual void receiveSignal(cComponent *, simsignal_t, cObject *object, cObject *) override
    {
        auto packet = check_and_cast<Packet *>(object);
        auto snir = packet->getTag<SnirInd>();
        emit(peakSignal, snir->getMaximumSnir());
        emit(meanSignal, snir->getAverageSnir());
        emit(decodedSignal, !packet->hasBitError());
    }
};

Define_Module(AcousticMultipathMeasurement);

} // namespace inet::physicallayer

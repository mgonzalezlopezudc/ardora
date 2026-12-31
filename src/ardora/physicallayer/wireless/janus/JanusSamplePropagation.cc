// SPDX-License-Identifier: LGPL-3.0-or-later
#include "ardora/physicallayer/wireless/janus/JanusSymbols.h"
#include "inet/common/math/Functions.h"
#include "inet/physicallayer/wireless/common/analogmodel/dimensional/DimensionalMediumAnalogModel.h"
#include "inet/physicallayer/wireless/common/analogmodel/dimensional/DimensionalSignalAnalogModel.h"
#include "inet/physicallayer/wireless/common/propagation/ConstantSpeedPropagation.h"
#include "ardora/physicallayer/wireless/janus/JanusSampleArrival.h"

namespace inet::physicallayer {

// INET uses this envelope for sensitivity, overlap and carrier sensing.
// Preserve mean direct-path PSD within the rescheduled interval. The sample
// receiver applies individual paths, including their signs and delays.
class JanusSampleMediumAnalogModel : public DimensionalMediumAnalogModel
{
  public:
    const Ptr<const IFunction<WpHz, Domain<simsec, Hz>>> computeReceptionPower(
            const IRadio *radio, const ITransmission *tx, const IArrival *arrival) const override
    {
        auto power = DimensionalMediumAnalogModel::computeReceptionPower(radio, tx, arrival);
        auto timed = dynamic_cast<const JanusSampleArrival *>(arrival);
        if (!timed || (timed->scale == 1 && timed->tail == SIMTIME_ZERO))
            return power;
        auto analog = check_and_cast<const DimensionalSignalAnalogModel *>(tx->getAnalogModel());
        const auto start = arrival->getStartTime();
        const Hz width = analog->getBandwidth() / 26;
        const Hz low = analog->getCenterFrequency() - analog->getBandwidth() / 2;
        std::vector<Ptr<const IFunction<WpHz, Domain<simsec, Hz>>>> slots;
        for (int i = 0; i < 26; ++i) {
            const auto left = low + width * i;
            const auto right = left + width;
            auto mean = power->getMean({{simsec(start), left}, {simsec(start + tx->getDuration()), right}, 3, 0, 0});
            slots.push_back(makeShared<Boxcar2DFunction<WpHz, simsec, Hz>>(simsec(start),
                    simsec(arrival->getEndTime()), left, right, mean));
        }
        return makeShared<SummedFunction<WpHz, Domain<simsec, Hz>>>(slots);
    }
};
Define_Module(JanusSampleMediumAnalogModel);

class JanusSamplePropagation : public ConstantSpeedPropagation
{
  public:
    const IArrival *computeArrival(const ITransmission *tx, IMobility *mobility) const override
    {
        auto symbols = dynamic_cast<const JanusSymbols *>(tx->getSymbolModel());
        if (!symbols)
            return ConstantSpeedPropagation::computeArrival(tx, mobility);
        if (!dynamic_cast<const JanusSampleMediumAnalogModel *>(tx->getMedium()->getAnalogModel()))
            throw cRuntimeError("JANUS sample propagation requires JanusSampleMediumAnalogModel");
        ++arrivalComputationCount;
        const auto position = mobility->getCurrentPosition();
        auto direction = position - tx->getStartPosition();
        const double range = direction.length();
        if (range > 0)
            direction.normalize();
        // Constant radial velocities frozen at emission. Solve for the
        // intercept of the leading edge and the separation of the two edges.
        const double c = propagationSpeed.get();
        const double source = symbols->getSourceVelocity() * direction;
        const double receiver = mobility->getCurrentVelocity() * direction;
        const simtime_t tail = par("tailDuration");
        if (!(std::abs(source) < c && std::abs(receiver) < c) || tail < SIMTIME_ZERO)
            throw cRuntimeError("Invalid JANUS sample propagation speed, velocity or tail duration");
        const double scale = (c - receiver) / (c - source);
        const simtime_t delay = range / (c - receiver);
        const simtime_t duration = tx->getDuration() / scale;
        if (delay + duration < tx->getDuration())
            throw cRuntimeError("JANUS radial model cannot cross endpoints during a frame");
        return new JanusSampleArrival(tx, delay, duration, scale, tail, position, mobility->getCurrentAngularPosition());
    }
};
Define_Module(JanusSamplePropagation);

} // namespace inet::physicallayer

// SPDX-License-Identifier: LGPL-3.0-or-later

#include "inet/common/math/Functions.h"
#include "inet/physicallayer/wireless/common/analogmodel/scalar/ScalarMediumAnalogModel.h"
#include "inet/physicallayer/wireless/common/analogmodel/scalar/ScalarReceptionAnalogModel.h"
#include "inet/physicallayer/wireless/common/radio/packetlevel/BandListening.h"

namespace inet::physicallayer {

class AisScalarMediumAnalogModel : public ScalarMediumAnalogModel
{
  public:
    using ScalarMediumAnalogModel::computeNoise;
    virtual const INoise *computeNoise(const IListening *listening, const IInterference *interference) const override;
};

Define_Module(AisScalarMediumAnalogModel);

const INoise *AisScalarMediumAnalogModel::computeNoise(const IListening *listening, const IInterference *interference) const
{
    const auto& receptions = *interference->getInterferingReceptions();
    const auto band = check_and_cast<const BandListening *>(listening);
    const auto frequency = band->getCenterFrequency();
    const auto bandwidth = band->getBandwidth();
    if (receptions.empty()) {
        // Isotropic scalar background is a single pulse. INET otherwise
        // expands it into a map of power changes for every idle sample.
        const auto background = dynamic_cast<const ScalarNoise *>(interference->getBackgroundNoise());
        if (background && background->getCenterFrequency() == frequency && background->getBandwidth() <= bandwidth) {
            const auto start = background->getStartTime();
            const auto end = background->getEndTime();
            const auto power = background->getPower().get();
            using Pulse = math::Boxcar1DFunction<W, simtime_t>;
            if (start < end && typeid(*power) == typeid(Pulse) && power->isNonZero({start, end, 0b1, 0b0, 0b0})) {
                // Clip to the declared background interval, just like addNoise().
                const auto level = power->getValue(start);
                if (std::isfinite(level.get()))
                    return new ScalarNoise(start, end, frequency, bandwidth, makeShared<Pulse>(start, end, level));
            }
        }
    }
    if (interference->getBackgroundNoise() || receptions.size() < 2)
        return ScalarMediumAnalogModel::computeNoise(listening, interference);

    simtime_t start = SimTime::getMaxTime(), end = 0;
    std::map<simtime_t, W> powers;
    std::map<simtime_t, int> countChanges;
    for (auto reception : receptions) {
        const auto signal = check_and_cast<const ScalarReceptionAnalogModel *>(reception->getAnalogModel());
        if (frequency != signal->getCenterFrequency() || bandwidth < signal->getBandwidth()) {
            if (!ignorePartialInterference)
                return ScalarMediumAnalogModel::computeNoise(listening, interference);
            continue;
        }
        addReception(reception, start, end, powers);
        ++countChanges[reception->getStartTime()];
        --countChanges[reception->getEndTime()];
    }

    // Adding and subtracting unequal powers can leave a residue of either sign.
    // Count simultaneous starts and ends together. No power threshold can
    // distinguish a weak, still active interferer from cancellation error.
    int active = 0;
    W power(0);
    for (auto& [time, delta] : powers) {
        active += countChanges.at(time);
        power = active == 0 ? W(0) : power + delta;
        delta = power;
    }
    powers[math::getLowerBound<simtime_t>()] = W(0);
    powers[math::getUpperBound<simtime_t>()] = W(0);
    auto function = makeShared<math::Interpolated1DFunction<W, simtime_t>>(powers, &math::LeftInterpolator<simtime_t, W>::singleton);
    return new ScalarNoise(start, end, frequency, bandwidth, function);
}

} // namespace inet::physicallayer

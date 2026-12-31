// SPDX-License-Identifier: LGPL-3.0-or-later
#include "ardora/physicallayer/wireless/janus/JanusSymbols.h"
#include "inet/common/math/Functions.h"
#include "inet/physicallayer/wireless/common/analogmodel/dimensional/DimensionalMediumAnalogModel.h"
#include "inet/physicallayer/wireless/common/analogmodel/dimensional/DimensionalSignalAnalogModel.h"
#include "inet/physicallayer/wireless/common/propagation/ConstantSpeedPropagation.h"
#include "ardora/physicallayer/wireless/janus/JanusSampleArrival.h"
#include "ardora/physicallayer/wireless/janus/JanusSampleRays.h"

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
        const double c = propagationSpeed.get();
        const auto sourcePosition = tx->getStartPosition();
        const auto sourceVelocity = symbols->getSourceVelocity();
        const auto receiverVelocity = mobility->getCurrentVelocity();
        const std::string profileFile = par("soundSpeedProfile").stringValue();
        const std::string attenuationFile = par("frequencyAttenuation").stringValue();
        const std::string raysFile = par("importedRays").stringValue();
        const bool broadband = !profileFile.empty() || !attenuationFile.empty() || !raysFile.empty();
        if (broadband) {
            // These inputs describe a static channel; combining them with the
            // moving/image solver would imply geometry that was never traced.
            if (par("continuousMotion").boolValue() || par("surfaceReflection").boolValue() ||
                    par("bottomReflectionCoefficient").doubleValue() != 0 ||
                    sourceVelocity.length() != 0 || receiverVelocity.length() != 0)
                throw cRuntimeError("JANUS broadband tables require stationary endpoints and no image rays");
            if (!raysFile.empty() && (!profileFile.empty() || !attenuationFile.empty()))
                throw cRuntimeError("JANUS imported rays already include their travel times and attenuation");
            const double length = tx->getDuration().dbl();
            const double range = (position - sourcePosition).length();
            const double tail = par("tailDuration").doubleValue();
            if (!(length > 0) || !std::isfinite(length) || !std::isfinite(range) ||
                    !std::isfinite(tail) || tail < 0 || !(c > 0) || !std::isfinite(c))
                throw cRuntimeError("Invalid JANUS broadband geometry or tail");
            std::vector<JanusSampleRay> rays;
            double first, last;
            if (!raysFile.empty()) {
                auto imported = janusReadRays(raysFile.c_str());
                first = imported.front().delay;
                last = imported.back().delay;
                if (last > 1000000)
                    throw cRuntimeError("JANUS imported ray delay exceeds the supported bound");
                for (auto& path : imported) {
                    JanusSampleRay ray{simtime_t(path.delay) - simtime_t(first), 1, 1, {}};
                    ray.frequencyGain = std::move(path.gain);
                    rays.push_back(std::move(ray));
                }
            }
            else {
                first = profileFile.empty() ? range / c : janusProfileDelay(sourcePosition, position,
                        janusReadCurve(profileFile.c_str(), "depth_m,speed_m_s", true));
                last = first;
                JanusSampleRay ray{SIMTIME_ZERO, 1, 1, {}};
                if (!attenuationFile.empty())
                    ray.attenuation = janusReadCurve(attenuationFile.c_str(), "frequency_hz,attenuation_db_per_km", false);
                ray.pathLength = range;
                rays.push_back(std::move(ray));
            }
            if (!std::isfinite(first) || !std::isfinite(last) || first < 0 || last < first || last > 1000000 || tail > 1000000)
                throw cRuntimeError("Invalid JANUS broadband path delays");
            const simtime_t delay = first;
            const simtime_t rayTail = simtime_t(last) - delay;
            const simtime_t channelTail = tail;
            return new JanusSampleArrival(tx, delay, tx->getDuration(), 1, rayTail + channelTail,
                    channelTail, std::move(rays), position, mobility->getCurrentAngularPosition());
        }
        if (par("continuousMotion").boolValue()) {
            const Coord sourceAcceleration(par("sourceAccelerationX").doubleValue(), par("sourceAccelerationY").doubleValue(), par("sourceAccelerationZ").doubleValue());
            const Coord receiverAcceleration(par("receiverAccelerationX").doubleValue(), par("receiverAccelerationY").doubleValue(), par("receiverAccelerationZ").doubleValue());
            const double amplitude = par("surfaceAmplitude");
            const double period = par("surfacePeriod");
            const double channelSeconds = par("tailDuration").doubleValue();
            if (!(amplitude >= 0 && period > 0 && channelSeconds >= 0) ||
                    !std::isfinite(amplitude) || !std::isfinite(period) || !std::isfinite(channelSeconds))
                throw cRuntimeError("Invalid JANUS moving surface or tail");
            const double omega = 2 * M_PI / period;
            const double length = tx->getDuration().dbl();
            if (!(length > 0))
                throw cRuntimeError("Invalid JANUS frame duration");
            const double requested = par("surfaceReflection").boolValue() ? std::max(1024.0, std::ceil(length / period * 64)) : 1024.0;
            if (requested > 20000)
                throw cRuntimeError("JANUS moving surface varies too rapidly for the ray table");
            const int steps = int(requested);
            auto solve = [&](double emission, int boundary) {
                return janusMovingRay(sourcePosition, position, sourceVelocity, receiverVelocity,
                        sourceAcceleration, receiverAcceleration, c, emission, tx->getStartTime().dbl(), boundary,
                        boundary == 1 ? par("surfaceHeight").doubleValue() : par("bottomHeight").doubleValue(), amplitude, omega);
            };
            const auto first = solve(0, 0);
            if (!(first.range > 0))
                throw cRuntimeError("JANUS moving ray requires nonzero direct range");
            std::vector<JanusSampleRay> rays;
            double latest = 0;
            auto add = [&](int boundary, double coefficient) {
                if (!std::isfinite(coefficient) || std::abs(coefficient) > 1)
                    throw cRuntimeError("Invalid JANUS reflection coefficient");
                if (coefficient == 0)
                    return;
                JanusSampleRay ray{SIMTIME_ZERO, 1, coefficient, {}};
                for (int i = 0; i <= steps; ++i) {
                    const double emission = length * i / steps;
                    const auto point = solve(emission, boundary);
                    const double arrival = point.arrival - first.arrival;
                    if (!(point.range > 0) || arrival < -1e-10 ||
                            (!ray.points.empty() && arrival <= ray.points.back().arrival))
                        throw cRuntimeError("Invalid or nonmonotonic JANUS moving ray");
                    ray.points.push_back({emission, std::max(0.0, arrival), coefficient * first.range / point.range});
                }
                ray.delay = ray.points.front().arrival;
                ray.amplitude = ray.points.front().amplitude;
                ray.scale = length / (ray.points.back().arrival - ray.points.front().arrival);
                latest = std::max(latest, ray.points.back().arrival);
                rays.push_back(std::move(ray));
            };
            add(0, 1);
            if (par("surfaceReflection").boolValue())
                add(1, par("surfaceReflectionCoefficient").doubleValue());
            add(-1, par("bottomReflectionCoefficient").doubleValue());
            const double directDuration = rays.front().points.back().arrival;
            const double scale = length / directDuration;
            const simtime_t delay = first.arrival;
            const simtime_t duration = directDuration;
            const simtime_t channelTail = channelSeconds;
            const simtime_t rayTail = std::max(0.0, latest - directDuration);
            if (delay + duration < tx->getDuration())
                throw cRuntimeError("JANUS moving model cannot cross endpoints during a frame");
            return new JanusSampleArrival(tx, delay, duration, scale, rayTail + channelTail,
                    channelTail, std::move(rays), position, mobility->getCurrentAngularPosition());
        }
        const auto direct = janusRayTiming(sourcePosition, position, sourceVelocity, receiverVelocity, c);
        const simtime_t channelTail = par("tailDuration");
        if (channelTail < SIMTIME_ZERO)
            throw cRuntimeError("Invalid JANUS sample propagation tail duration");
        const simtime_t delay = direct.delay;
        const simtime_t duration = tx->getDuration() / direct.scale;
        if (delay + duration < tx->getDuration())
            throw cRuntimeError("JANUS radial model cannot cross endpoints during a frame");
        std::vector<JanusSampleRay> rays{{SIMTIME_ZERO, direct.scale, 1}};
        simtime_t rayTail = SIMTIME_ZERO;
        auto reflect = [&](const JanusRayTiming& reflected, double coefficient) {
            if (!std::isfinite(coefficient) || std::abs(coefficient) > 1 ||
                    reflected.range == 0 || reflected.delay < direct.delay)
                throw cRuntimeError("Invalid JANUS reflected ray coefficient, geometry or arrival order");
            if (coefficient == 0)
                return;
            const simtime_t offset = reflected.delay - direct.delay;
            const simtime_t reflectedDuration = tx->getDuration() / reflected.scale;
            rayTail = std::max(rayTail, offset + reflectedDuration - duration);
            rays.push_back({offset, reflected.scale, coefficient * direct.range / reflected.range});
        };
        if (par("surfaceReflection").boolValue()) {
            const double amplitude = par("surfaceAmplitude");
            const double period = par("surfacePeriod");
            if (!(amplitude >= 0 && period > 0) || !std::isfinite(amplitude) || !std::isfinite(period))
                throw cRuntimeError("Invalid JANUS surface amplitude or period");
            const double omega = 2 * M_PI / period;
            const double phase = omega * tx->getStartTime().dbl();
            const double height = par("surfaceHeight").doubleValue() + amplitude * std::sin(phase);
            reflect(janusSurfaceRayTiming(sourcePosition, position, sourceVelocity, receiverVelocity,
                    c, height, amplitude * omega * std::cos(phase)), par("surfaceReflectionCoefficient"));
        }
        if (par("bottomReflectionCoefficient").doubleValue() != 0) {
            const double height = par("bottomHeight");
            if (sourcePosition.z < height || position.z < height)
                throw cRuntimeError("JANUS bottom reflection requires endpoints above the seabed");
            auto image = sourcePosition;
            image.z = 2 * height - sourcePosition.z;
            auto velocity = sourceVelocity;
            velocity.z = -velocity.z;
            reflect(janusRayTiming(image, position, velocity, receiverVelocity, c), par("bottomReflectionCoefficient"));
        }
        return new JanusSampleArrival(tx, delay, duration, direct.scale, rayTail + channelTail,
                channelTail, std::move(rays), position, mobility->getCurrentAngularPosition());
    }
};
Define_Module(JanusSamplePropagation);

} // namespace inet::physicallayer

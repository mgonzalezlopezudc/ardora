// SPDX-License-Identifier: LGPL-3.0-or-later

#include "ardora/applications/ranging/runtime/RuntimePositionAdapter.h"

#include <cmath>

#include "ardora/applications/ranging/exchange/RuntimeRangePositionEstimator.h"
#include "ardora/applications/underwaterrouting/UnderwaterForwarder.h"

namespace inet {

namespace {
constexpr int64_t MAX_VBF_COORDINATE_MM = 100000000;
} // namespace

Define_Module(RuntimePositionAdapter);

void RuntimePositionAdapter::initialize(int stage)
{
    RuntimeEstimateAdapterBase::initialize(stage);
    if (stage == INITSTAGE_LOCAL) {
        if (par("estimatorModule").stdstringValue().empty() ||
            par("forwarderModule").stdstringValue().empty())
            throw cRuntimeError("Invalid runtime position adapter configuration");
    }
    else if (stage == INITSTAGE_TRANSPORT_LAYER)
        bindForwarder("positionAdapterModule", "useLivePosition", "vbfEstimateFrame", "position");
}

std::optional<std::array<int64_t, 3>> RuntimePositionAdapter::convertPosition(const std::array<double, 3>& estimateMeters)
{
    std::array<int64_t, 3> result = {};
    for (size_t i = 0; i < 3; i++) {
        const double meters = estimateMeters[i];
        if (!std::isfinite(meters) || std::abs(meters) > MAX_VBF_COORDINATE_MM / 1000.0)
            return std::nullopt;
        result[i] = std::llround(meters * 1000.0);
    }
    return result;
}

void RuntimePositionAdapter::synchronize()
{
    auto estimator = getEstimator();
    auto forwarder = getForwarder();
    const auto result = estimator->getResult();
    if (result.status == RuntimeRangePositionEstimator::Status::VALID && result.position && result.expiry) {
        const auto positionMm = convertPosition(*result.position);
        if (positionMm) {
            forwarder->updateLivePosition(*positionMm, *result.expiry);
            return;
        }
    }
    forwarder->withdrawLivePosition();
}

void RuntimePositionAdapter::withdrawEstimate()
{
    if (auto forwarder = findForwarder())
        forwarder->withdrawLivePosition();
}

void RuntimePositionAdapter::handleMessageWhenUp(cMessage *message)
{
    throw cRuntimeError("Unexpected runtime position adapter message '%s'", message->getName());
}

} // namespace inet

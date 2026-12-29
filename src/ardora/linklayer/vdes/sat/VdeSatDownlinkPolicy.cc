// SPDX-License-Identifier: LGPL-3.0-or-later

#include "ardora/linklayer/vdes/sat/VdeSatDownlinkPolicy.h"

#include <cmath>

namespace inet::vdes::sat {

void VdeSatReportTransport::enqueue(const VdeSatReport& report, simtime_t delay, double errorDb)
{
    if (delay < SIMTIME_ZERO || !std::isfinite(errorDb))
        throw cRuntimeError("Expected nonnegative report delay and finite power error");
    auto& queued = pending.emplace(report.observed + delay, report)->second;
    queued.watts *= std::pow(10., errorDb / 10);
    if (!std::isfinite(queued.watts))
        throw cRuntimeError("Reported terrestrial power is not finite");
}

std::optional<simtime_t> VdeSatReportTransport::nextDelivery() const
{
    if (pending.empty())
        return std::nullopt;
    return pending.begin()->first;
}

VdeSatReport VdeSatReportTransport::pop()
{
    auto report = pending.begin()->second;
    pending.erase(pending.begin());
    return report;
}

bool VdeSatReportHistory::insert(const VdeSatReport& report, double floorWatts)
{
    const bool late = latest && report.observed < latest->observed;
    if (!late) {
        if (latest && latest->observed != report.observed)
            previous = latest;
        latest = report;
    }
    else if (!previous || report.observed > previous->observed)
        previous = report;
    if ((!report.decoded || report.watts < floorWatts) && (!veto || report.observed > veto->observed))
        veto = report;
    return late;
}

namespace {

class ConstantPolicy : public VdeSatDownlinkPolicy
{
    const bool shared;

  public:
    explicit ConstantPolicy(bool shared) : shared(shared) {}
    bool needsReports() const override { return false; }
    VdeSatDownlinkDecision decide(const VdeSatDownlinkContext&) const override
    {
        return {shared, shared ? "fixed" : "exclusive"};
    }
};

class FeedbackPolicy : public VdeSatDownlinkPolicy
{
  public:
    VdeSatDownlinkDecision decide(const VdeSatDownlinkContext& context) const override
    {
        if (context.monitors.empty() || context.floorWatts <= 0 || context.lifetime <= SIMTIME_ZERO)
            return {false, "unconfigured"};
        const auto cutoff = context.now - context.lifetime;
        for (const auto& [id, history] : context.monitors) {
            if (!history.latest)
                return {false, "silent", id};
            if (history.latest->observed <= cutoff)
                return {false, "stale", id};
            if (history.veto && history.veto->observed > cutoff)
                return {false, history.veto->decoded ? "weak" : "failed", id};
        }
        return {true, "strong"};
    }
};

class PredictivePolicy : public FeedbackPolicy
{
  public:
    VdeSatDownlinkDecision decide(const VdeSatDownlinkContext& context) const override
    {
        auto decision = FeedbackPolicy::decide(context);
        if (!decision.share)
            return decision;
        for (const auto& [id, history] : context.monitors) {
            if (!history.previous || context.now - history.previous->observed >= context.lifetime)
                return {false, "insufficientHistory", id};
            const auto& last = *history.latest;
            const auto& prior = *history.previous;
            // Do not bank on further improvement. Project only declining power,
            // including elapsed observation age in the forecast interval.
            const double changeDb = std::min(0., 10 * std::log10(last.watts / prior.watts));
            const double elapsed = (context.now - last.observed).dbl() + context.horizon.dbl();
            const double projectedDb = 10 * std::log10(last.watts / context.floorWatts) +
                changeDb * elapsed / (last.observed - prior.observed).dbl();
            if (projectedDb < context.marginDb)
                return {false, "forecastRisk", id};
        }
        return {true, "forecastClear"};
    }
};

} // namespace

std::unique_ptr<VdeSatDownlinkPolicy> VdeSatDownlinkPolicy::create(const std::string& name)
{
    if (name == "exclusive" || name == "fixed")
        return std::make_unique<ConstantPolicy>(name == "fixed");
    if (name == "feedback")
        return std::make_unique<FeedbackPolicy>();
    if (name == "predictive")
        return std::make_unique<PredictivePolicy>();
    std::unique_ptr<cObject> object(createOne(name.c_str()));
    auto policy = check_and_cast<VdeSatDownlinkPolicy *>(object.get());
    object.release();
    return std::unique_ptr<VdeSatDownlinkPolicy>(policy);
}

} // namespace inet::vdes::sat

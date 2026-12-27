// SPDX-License-Identifier: LGPL-3.0-or-later
#include "ardora/applications/oceanaccess/OceanPeer.h"

#include "ardora/applications/oceanaccess/MuSyncFit.h"
#include <algorithm>
#include <cmath>
#include <set>
#include "inet/clock/model/SettableClock.h"

namespace inet {

class MuSync : public OceanPeer, private MuSyncFit
{
    enum Timer { ROUND, PROBE, REPLY, PUBLISH, EXPIRE };
    SettableClock *clock = nullptr;
    std::set<int> children;
    std::map<int, std::vector<Exchange>> history;
    std::map<int, Fit> publications;
    std::map<int, Fit> clusterFits;
    int parentId = 0, count = 0, probe = 0, updates = 0, expiries = 0, rejected = 0;
    uint32_t round = 0, applied = 0;
    uint64_t request = 0, previous = 0;
    double sentAt = 0, arrivedAt = 0, compensation = 0, lastResidual = 0;
    simtime_t period, spacing, turnaround, publicationSpacing, lifetime;
    bool valid = false, collecting = false;

    double local() const { return CLOCKTIME_AS_SIMTIME(clock->getClockTime()).dbl(); }

    void estimate()
    {
        collecting = false;
        for (auto child : children) {
            auto fit = estimateFit(history[child]);
            if (fit.rate >= .99 && fit.rate <= 1.01 && fit.residual <= par("residualLimit").doubleValue()
                    && std::abs(fit.offset) < 1e9) {
                publications[child] = fit;
                emit(registerSignal("fitResidual"), fit.residual);
                continue;
            }
            rejected++;
        }
    }

    void start() override
    {
        clock = check_and_cast<SettableClock *>(getModuleByPath("^.clock"));
        parentId = par("parentId");
        count = par("samples");
        period = par("period");
        spacing = par("spacing");
        lifetime = par("lifetime");
        turnaround = par("turnaround");
        publicationSpacing = par("publicationSpacing");
        for (int child : cStringTokenizer(par("children")).asIntVector())
            if (child < 1 || child > 255 || child == id || child == parentId || !children.insert(child).second)
                throw cRuntimeError("Invalid MU-Sync cluster membership");
        if (parentId < 0 || parentId > 255 || parentId == id || count < 3 || count > 10000 ||
            spacing <= turnaround || turnaround <= SIMTIME_ZERO || lifetime <= SIMTIME_ZERO ||
            publicationSpacing <= SIMTIME_ZERO || period <= spacing * count + publicationSpacing * int(children.size()) ||
            par("residualLimit").doubleValue() <= 0 || par("residualLimit").doubleValue() > 4)
            throw cRuntimeError("Invalid MU-Sync schedule or fit bounds");
        valid = !parentId;
        if (!children.empty())
            at(ROUND, simTime() + SimTime(par("firstRound")));
    }

    void abortRound()
    {
        cancel(PROBE);
        cancel(PUBLISH);
        collecting = false;
        publications.clear();
    }

    void tick(int kind) override
    {
        if (kind == ROUND) {
            at(ROUND, simTime() + period);
            round++;
            if (!valid || round == par("silenceRound").intValue())
                return;
            probe = 0;
            history.clear();
            collecting = true;
            at(PROBE, simTime());
        }
        else if (kind == PROBE) {
            if (probe == count) {
                estimate();
                if (!publications.empty())
                    at(PUBLISH, simTime());
                return;
            }
            sentAt = local();
            request = (uint64_t(round) << 32) | ++probe;
            transmit(MU_REF, 0, request, std::llround(sentAt * 1e9));
            at(PROBE, simTime() + spacing);
        }
        else if (kind == REPLY)
            transmit(MU_REPLY, parentId, previous, std::llround(arrivedAt * 1e9), std::llround(local() * 1e9));
        else if (kind == PUBLISH) {
            auto [child, fit] = *publications.begin();
            publications.erase(child);
            transmit(MU_FIT, child, (uint64_t(round) << 32) | uint32_t(std::ceil(fit.residual * 1e9)),
                     std::llround(fit.rate * 1e12), uint64_t(std::llround(fit.offset * 1e9)));
            if (!publications.empty())
                at(PUBLISH, simTime() + publicationSpacing);
        }
        else if (kind == EXPIRE) {
            valid = false;
            expiries++;
            clusterFits.clear();
            abortRound();
            emit(registerSignal("clockFitReady"), false);
        }
    }

    void accept(const Frame& f) override
    {
        if (f.type == MU_REF && f.source == parentId && f.a > previous && (f.a >> 32) > applied) {
            previous = f.a;
            arrivedAt = local();
            if (uint32_t(f.a) != par("dropProbe").intValue())
                at(REPLY, simTime() + turnaround);
        }
        else if (f.type == MU_REPLY && collecting && f.destination == id && children.count(f.source) && f.a == request) {
            auto& series = history[f.source];
            if (series.empty() || sentAt > series.back().t1)
                series.push_back({sentAt, f.b * 1e-9, f.c * 1e-9, local()});
        }
        else if (f.type == MU_FIT && f.source == parentId && (f.a >> 32) == (previous >> 32)) {
            Fit fit{f.b * 1e-12, static_cast<int64_t>(f.c) * 1e-9, uint32_t(f.a) * 1e-9};
            if (fit.residual > par("residualLimit").doubleValue())
                return;
            clusterFits[f.destination] = fit;
            if (f.destination != id || (f.a >> 32) <= applied)
                return;
            double corrected = (local() - fit.offset) / fit.rate;
            double rate = (1 + compensation / 1e6) / fit.rate;
            if (corrected < 0 || corrected > SimTime::getMaxTime().dbl() || rate < .5 || rate > 2)
                return;
            // Do not mix samples from opposite sides of a clock step in a downstream fit.
            abortRound();
            applied = f.a >> 32;
            compensation = (rate - 1) * 1e6;
            clock->setClockTime(SIMTIME_AS_CLOCKTIME(SimTime(corrected)), ppm(compensation), false);
            lastResidual = fit.residual;
            updates++;
            valid = true;
            at(EXPIRE, simTime() + lifetime);
            emit(registerSignal("clockFitReady"), true);
        }
    }

    void finish() override
    {
        recordScalar("updates", updates);
        recordScalar("expiries", expiries);
        recordScalar("rejectedFits", rejected);
        recordScalar("ready", valid);
        recordScalar("clusterFits", clusterFits.size());
        recordScalar("lastResidual", lastResidual);
        // Only the evaluator can read simulation time as clock truth.
        recordScalar("errorAtStop", local() - simTime().dbl());
        recordScalar("compensationPpm", compensation);
        OceanPeer::finish();
    }
};

Define_Module(MuSync);

} // namespace inet

// SPDX-License-Identifier: LGPL-3.0-or-later

#include "ardora/applications/oceanaccess/OceanPeer.h"

#include <array>
#include <cmath>

#include "inet/clock/contract/IClock.h"

namespace inet {

// Two exchanges only: the reference replies at reception, so T2 == T3.
class LiveSync : public OceanPeer
{
    enum Timer { PROBE, HOLDOUT };
    IClock *clock = nullptr;
    simsignal_t clockFitReady = registerSignal("clockFitReady");
    std::array<double, 2> t1{}, t2{}, t4{};
    int probes = 0, replies = 0;
    double slope = 0, intercept = 0;

    double local() const { return CLOCKTIME_AS_SIMTIME(clock->getClockTime()).dbl(); }

    void start() override
    {
        clock = check_and_cast<IClock *>(getModuleByPath("^.clock"));
        if (id == 2) {
            at(PROBE, SimTime(1));
            at(HOLDOUT, SimTime(15));
        }
    }

    void tick(int kind) override
    {
        if (kind == PROBE) {
            t1[probes] = local();
            auto stamp = std::llround(t1[probes] * 1e9);
            transmit(QUERY, 1, ++probes, stamp);
            if (probes == 1)
                at(PROBE, SimTime(7));
        }
        else if (replies == 2) {
            double estimate = slope * local() + intercept;
            EV_INFO << "LIVE holdout " << simTime() << " " << estimate << endl;
            recordScalar("holdoutError", estimate - simTime().dbl());
        }
    }

    void accept(const Frame& f) override
    {
        if (id == 1 && f.type == QUERY && f.destination == id)
            transmit(RESPONSE, f.source, f.a, std::llround(local() * 1e9));
        else if (id == 2 && f.type == RESPONSE && f.source == 1 && f.destination == id &&
                 f.a == static_cast<uint64_t>(probes) && replies == probes - 1 &&
                 !(par("dropFirst").boolValue() && probes == 1)) {
            int i = replies++;
            t2[i] = f.b * 1e-9;
            t4[i] = local();
            if (replies == 2) {
                // MU-Sync equation 2, immediate response: estimate each one-way
                // delay from the round trip, then remove it from T1.
                double d0 = (t4[0] - t1[0]) / 2;
                double d1 = (t4[1] - t1[1]) / 2;
                double x0 = t1[0] + d0, x1 = t1[1] + d1;
                if (x1 <= x0 || t2[1] <= t2[0])
                    throw cRuntimeError("Invalid synchronization timestamps");
                slope = (t2[1] - t2[0]) / (x1 - x0);
                intercept = t2[0] - slope * x0;
                emit(clockFitReady, true);
                EV_INFO << "LIVE fit " << slope << " " << intercept << endl;
            }
        }
    }

    void finish() override
    {
        recordScalar("replies", replies);
        OceanPeer::finish();
    }
};

Define_Module(LiveSync);

} // namespace inet

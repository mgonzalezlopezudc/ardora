// SPDX-License-Identifier: LGPL-3.0-or-later

#include "ardora/applications/oceanaccess/OceanPeer.h"

#include <array>
#include <cmath>

#include "ardora/physicallayer/wireless/janus/JanusChannelObservation.h"
#include "inet/clock/contract/IClock.h"
#include "inet/common/Simsignals.h"

namespace inet {

class TimedPeer : public OceanPeer, public cListener
{
    using cListener::finish;
    enum Timer { SEND_BEACON, PROBE, REPLY, RELEASE, SOUND, WINDOW, SEND_REPORT };
    IClock *oscillatorClock = nullptr;
    physicallayer::IRadio *radio = nullptr;
    std::array<double, 3> reference{}, client{};
    int beacons = 0, probes = 0, updates = 0, triggers = 0, withheld = 0;
    double rate = 1, offset = 0, expiry = 0, request = 0;
    bool synchronized = false, awaiting = false, queued = false, fallback = false, above = false;
    bool reportValid = false;
    uint64_t stamp = 0, mappedStamp = 0;
    uint8_t requester = 0;
    uint64_t sequence = 0;
    simtime_t window, listenEnd, txStart, txEnd, previousTxEnd;

    double local() const { return CLOCKTIME_AS_SIMTIME(oscillatorClock->getClockTime()).dbl(); }
    bool valid() const { return !synchronized || id == 1 || (updates && local() < expiry); }
    static uint64_t ns(double seconds) { return std::llround(seconds * 1e9); }

    void start() override
    {
        oscillatorClock = check_and_cast<IClock *>(getModuleByPath("^.clock"));
        synchronized = par("synchronize");
        window = par("window");
        if (SimTime(par("clockQuantum").doubleValue()) <= 0 || (synchronized && id > 5) || par("lifetime").doubleValue() <= 0 ||
            par("exchanges").intValue() < 1 || par("exchanges").intValue() > 3 ||
            par("lostReply").intValue() < 0 || par("lostReply").intValue() > 3 ||
            par("extraOutbound").doubleValue() < 0 || par("extraOutbound").doubleValue() > 0.1 ||
            par("arrival").doubleValue() < 0 || par("fallbackArrival").doubleValue() < 0 ||
            par("uncertainty").doubleValue() < 0 || par("delayBound").doubleValue() < 0 ||
            par("guard").doubleValue() < 0 || par("pulseTime").doubleValue() < 0 ||
            par("listenTime").doubleValue() < 0 || window <= 0 || window > 1 || par("threshold").doubleValue() <= 0)
            throw cRuntimeError("Invalid clock, arrival or hydrophone parameters");
        queued = par("arrival").doubleValue() > 0;
        if (synchronized && id == 1)
            at(SEND_BEACON, SimTime(1));
        if (queued && valid())
            scheduleSlot();
        if (par("pulseTime").doubleValue() > 0)
            at(SOUND, par("pulseTime"));
        if (par("listenTime").doubleValue() > 0) {
            auto module = getModuleByPath("^.wlan[0].radio");
            radio = check_and_cast<physicallayer::IRadio *>(module);
            module->subscribe(transmissionStartedSignal, this);
            simtime_t startTime = par("listenTime");
            listenEnd = startTime + 1;
            at(WINDOW, startTime + window);
        }
    }

    void receiveSignal(cComponent *, simsignal_t, cObject *object, cObject *) override
    {
        if (!active)
            return;
        auto tx = check_and_cast<const physicallayer::ITransmission *>(object);
        previousTxEnd = txEnd;
        txStart = tx->getStartTime();
        txEnd = tx->getEndTime();
    }

    void sample()
    {
        auto begin = simTime() - window;
        // A transmission starting at the right boundary belongs to the next
        // window. The previous transmission may still overlap this one.
        auto lastEnd = txStart < simTime() ? txEnd : previousTxEnd;
        if (lastEnd <= begin) {
            double power = janus::measureJanusChannelPower(*radio, begin, simTime()).get();
            bool high = power >= par("threshold").doubleValue();
            if (high && !above) {
                auto reading = local();
                // An unsynchronized sender may use a local slot, but has no reference mapping.
                bool mapped = id == 1 || (synchronized && valid());
                EV_INFO << "OCEAN detection " << simTime() << " " << int(id) << " " << ns(reading)
                        << " " << power << " " << mapped << endl;
                if (++triggers == 1) {
                    stamp = ns(reading);
                    reportValid = mapped;
                    mappedStamp = reportValid ? ns((reading - offset) / rate) : 0;
                    if (!par("suppressReport").boolValue())
                        at(SEND_REPORT, listenEnd + SimTime(id));
                }
            }
            above = high;
        }
        else
            above = false;
        if (simTime() + window <= listenEnd)
            at(WINDOW, simTime() + window);
    }

    void scheduleSlot()
    {
        // A refresh supersedes the old submission even when the new target has passed.
        cancel(RELEASE);
        auto guard = std::max(par("guard").doubleValue(), 2 * par("uncertainty").doubleValue());
        auto arrival = fallback ? par("fallbackArrival").doubleValue() : par("arrival").doubleValue();
        double target = (arrival + guard - par("delayBound").doubleValue()) * rate + offset;
        if (target <= local()) {
            miss();
            return;
        }
        // INET requires an integral clock tick even if the fitted target falls between ticks.
        // Round up on the configured nominal grid without reading the oscillator drift.
        simtime_t quantum = par("clockQuantum");
        auto ticks = SimTime(target).raw();
        auto remainder = ticks % quantum.raw();
        auto rounded = SimTime::fromRaw(ticks + (remainder ? quantum.raw() - remainder : 0));
        at(RELEASE, oscillatorClock->computeSimTimeFromClockTime(SIMTIME_AS_CLOCKTIME(rounded)));
    }

    void miss()
    {
        withheld++;
        if (!fallback && par("fallbackArrival").doubleValue() > 0) {
            fallback = true;
            if (valid())
                scheduleSlot();
        }
        else
            queued = false;
    }

    void tick(int kind) override
    {
        switch (kind) {
            case SEND_BEACON:
                transmit(BEACON, 0, ++beacons, ns(local()));
                if (beacons < 4)
                    at(SEND_BEACON, simTime() + (beacons == 3 ? 9 : 2));
                break;
            case PROBE:
                request = local();
                awaiting = true;
                transmit(QUERY, 1, ++probes, ns(request));
                if (probes < par("exchanges").intValue())
                    at(PROBE, simTime() + 6);
                break;
            case REPLY:
                transmit(RESPONSE, requester, sequence, ns(local()));
                requester = 0;
                break;
            case RELEASE:
                if (valid()) {
                    transmit(SLOT, 1, id);
                    queued = false;
                }
                else
                    miss();
                break;
            case SOUND:
                transmit(PULSE);
                break;
            case WINDOW:
                sample();
                break;
            case SEND_REPORT:
                transmit(REPORT, 1, stamp, mappedStamp, ns(window.dbl()) * 2 + reportValid);
                break;
        }
    }

    void fit()
    {
        // Least squares on three (reference departure, local arrival) pairs.
        // Constant serialization and propagation change the intercept only.
        auto x = (reference[0] + reference[1] + reference[2]) / 3;
        auto y = (client[0] + client[1] + client[2]) / 3;
        double xy = 0, xx = 0;
        for (int i = 0; i < 3; i++) {
            xy += (reference[i] - x) * (client[i] - y);
            xx += (reference[i] - x) * (reference[i] - x);
        }
        if (!(xx > 0 && xy > 0))
            throw cRuntimeError("Singular beacon fit");
        rate = xy / xx;
        at(PROBE, simTime() + SimTime(100 + (id - 2) * 2000, SIMTIME_MS));
    }

    void accept(const Frame& f) override
    {
        if (!synchronized)
            return;
        if (f.type == BEACON && f.source == 1 && f.a == static_cast<uint64_t>(beacons + 1) && beacons < 3) {
            if (beacons && (f.b * 1e-9 <= reference[beacons - 1] || local() <= client[beacons - 1])) {
                malformed++;
                return;
            }
            reference[beacons] = f.b * 1e-9;
            client[beacons] = local();
            if (++beacons == 3)
                fit();
        }
        else if (f.type == BEACON && f.source == 1 && f.a == 4) {
            recordScalar("holdoutLocal", local());
            recordScalar("holdoutValid", valid());
            if (valid())
                recordScalar("holdoutMapped", (local() - offset) / rate);
        }
        else if (id == 1 && f.type == QUERY && f.destination == id && !requester) {
            requester = f.source;
            sequence = f.a;
            at(REPLY, simTime() + par("extraOutbound").doubleValue());
        }
        else if (f.type == RESPONSE && f.source == 1 && f.destination == id && awaiting &&
                f.a == static_cast<uint64_t>(probes) && probes != par("lostReply").intValue()) {
            awaiting = false;
            offset = (request + local()) / 2 - rate * (f.b * 1e-9);
            expiry = local() + par("lifetime").doubleValue();
            updates++;
            if (queued)
                scheduleSlot();
        }
    }

    void finish() override
    {
        if (oscillatorClock)
            recordScalar("localSeconds", local());
        recordScalar("estimatedRate", rate);
        recordScalar("estimatedOffset", offset);
        recordScalar("updates", updates);
        recordScalar("withheld", withheld);
        recordScalar("triggers", triggers);
        OceanPeer::finish();
    }
};

Define_Module(TimedPeer);

} // namespace inet

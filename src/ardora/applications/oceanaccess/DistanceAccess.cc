// SPDX-License-Identifier: LGPL-3.0-or-later

#include "ardora/applications/oceanaccess/OceanPeer.h"

namespace inet {

// No-ACK DACAP experiment above the immediate, unslotted modem.
class DistanceAccess : public OceanPeer
{
    enum Timer { OFFER, TIMEOUT, RELEASE, FORGET };
    enum State { IDLE, WAIT_CTS, WAIT_DATA, WAIT_RELEASE } state = IDLE;
    simtime_t limit, minimum, margin, airtime, requested, cleared, blockedUntil;
    uint8_t partner = 0, target = 0;
    int attempts = 0, deferrals = 0, timeouts = 0, accepted = 0;
    uint64_t pending = 0;

    void start() override
    {
        limit = par("maxDelay");
        minimum = par("minHandshake");
        margin = par("interferenceMargin");
        airtime = par("airtime");
        if (limit <= 0 || minimum <= 0 || minimum > 2 * limit || margin < 0 || margin > limit ||
            airtime <= 0 || par("target").intValue() < 0 || par("target").intValue() > 255 ||
            par("target").intValue() == id || par("offerTime").doubleValue() < 0)
            throw cRuntimeError("Invalid distance access timing or target");
        target = par("target").intValue();
        if (target)
            at(OFFER, par("offerTime"));
    }

    void retry()
    {
        cancel(TIMEOUT);
        cancel(RELEASE);
        state = IDLE;
        if (attempts < 2 && par("retry").boolValue())
            at(OFFER, simTime() + 7 * limit + SimTime(intuniform(0, 10), SIMTIME_MS));
    }

    void tick(int kind) override
    {
        if (kind == OFFER) {
            if (simTime() < blockedUntil) {
                at(OFFER, blockedUntil);
                return;
            }
            if (state == WAIT_DATA) {
                at(OFFER, cleared + 6 * limit + 3 * airtime);
                return;
            }
            transmit(RTS, target, ++attempts);
            state = WAIT_CTS;
            requested = simTime();
            at(TIMEOUT, requested + 2 * (limit + airtime));
        }
        else if (kind == TIMEOUT) {
            EV_INFO << "OCEAN timeout " << simTime() << " " << int(id) << " " << attempts << endl;
            timeouts++;
            retry();
        }
        else if (kind == RELEASE) {
            transmit(DATA, target, attempts);
            state = IDLE;
        }
        else {
            EV_INFO << "OCEAN forget " << simTime() << " " << int(id) << " " << pending << endl;
            state = IDLE;
        }
    }

    void accept(const Frame& f) override
    {
        if (f.type == RTS && state == WAIT_DATA && f.source != partner &&
            simTime() < cleared + 2 * limit - minimum) {
            transmit(WARNING, partner, pending);
            cancel(FORGET);
            state = IDLE;
        }
        else if (f.type == RTS && f.destination == id && state == IDLE) {
            partner = f.source;
            pending = f.a;
            cleared = simTime();
            transmit(CTS, partner, pending);
            state = WAIT_DATA;
            at(FORGET, cleared + 6 * limit + 3 * airtime);
        }
        else if (f.type == CTS && state == WAIT_CTS && f.destination == id && f.source == target
                && f.a == static_cast<uint64_t>(attempts)) {
            if (par("loseFirstCts").boolValue() && attempts == 1)
                return;
            cancel(TIMEOUT);
            auto delay = (simTime() - requested - 2 * airtime) / 2;
            if (delay < 0 || delay > limit)
                throw cRuntimeError("Measured delay outside configured DACAP range");
            auto t1 = (minimum - std::min({margin, airtime, 2 * limit - minimum})) / 2;
            auto wait = delay < t1 ? minimum - 2 * delay : 2 * (delay + margin) - minimum;
            state = WAIT_RELEASE;
            at(RELEASE, simTime() + std::max(wait, 2 * margin + SimTime::fromRaw(1)));
        }
        else if ((state == WAIT_CTS || state == WAIT_RELEASE) &&
                ((f.type == WARNING && f.destination == id && f.source == target && f.a == static_cast<uint64_t>(attempts))
                || (f.type == CTS && f.destination != id && simTime() < requested + minimum))) {
            deferrals++;
            retry();
        }
        else if (f.type == DATA && state == WAIT_DATA && f.destination == id && f.source == partner && f.a == pending) {
            cancel(FORGET);
            state = IDLE;
            accepted++;
        }
        else if (state == IDLE) {
            if (f.type == RTS || f.type == CTS)
                blockedUntil = simTime() + 4 * limit + 3 * airtime;
            else if (f.type == DATA)
                blockedUntil = simTime();
        }
    }

    void finish() override
    {
        recordScalar("deferrals", deferrals);
        recordScalar("timeouts", timeouts);
        recordScalar("dataReceived", accepted);
        OceanPeer::finish();
    }
};

Define_Module(DistanceAccess);

} // namespace inet

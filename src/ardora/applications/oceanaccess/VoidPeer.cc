// SPDX-License-Identifier: LGPL-3.0-or-later

#include "ardora/applications/oceanaccess/OceanPeer.h"

namespace inet {

// A single outstanding sample with a bounded two-hop escape search.
class VoidPeer : public OceanPeer
{
    enum Timer { DISCOVER, OFFER, TIMEOUT };
    struct Neighbor { uint64_t depth; simtime_t expires; };
    std::map<uint8_t, Neighbor> neighbors;
    uint64_t depth = 0;
    bool seen = false, recovering = false, delivered = false;
    simtime_t searchStart;

    void start() override
    {
        if (par("depthMm").intValue() < 0 || par("lifetime").doubleValue() <= 0 ||
            par("helloTime").doubleValue() < 0 || par("offerTime").doubleValue() < 0)
            throw cRuntimeError("Invalid depth or discovery timing");
        depth = par("depthMm").intValue();
        at(DISCOVER, par("helloTime"));
        if (par("origin").boolValue())
            at(OFFER, par("offerTime"));
    }

    bool fresh(uint8_t peer) const
    {
        auto it = neighbors.find(peer);
        return it != neighbors.end() && it->second.expires > simTime();
    }

    uint8_t best(uint64_t ceiling) const
    {
        uint8_t next = 0;
        for (auto& [peer, info] : neighbors)
            if (fresh(peer) && info.depth < ceiling) {
                ceiling = info.depth;
                next = peer;
            }
        return next;
    }

    void forward(uint64_t origin, uint64_t budget, uint8_t forced = 0)
    {
        seen = true;
        if (!budget)
            return;
        auto next = forced ? forced : best(depth);
        if (next && fresh(next))
            transmit(SAMPLE, next, origin, budget - 1);
        else if (par("origin").boolValue()) {
            recovering = true;
            searchStart = simTime();
            transmit(ESCAPE, 0, depth);
            at(TIMEOUT, simTime() + SimTime(300, SIMTIME_MS));
        }
    }

    void tick(int kind) override
    {
        if (kind == DISCOVER)
            transmit(HELLO, 0, depth);
        else if (kind == OFFER)
            forward(id, 3);
        else {
            recovering = false;
            recordScalar("searchTimeout", 1);
        }
    }

    void accept(const Frame& f) override
    {
        if (f.type == HELLO)
            neighbors[f.source] = {f.a, simTime() + par("lifetime").doubleValue()};
        else if (f.type == ESCAPE && fresh(f.source) && depth >= f.a) {
            if (auto exit = best(f.a))
                transmit(PATH, f.source, exit, neighbors.at(exit).depth);
        }
        else if (f.type == PATH && f.destination == id && recovering && fresh(f.source) && f.b < depth) {
            cancel(TIMEOUT);
            recovering = false;
            recordScalar("searchSeconds", (simTime() - searchStart).dbl());
            transmit(SAMPLE, f.source, id, 2, f.a);
        }
        else if (f.type == SAMPLE && f.destination == id && !seen) {
            if (par("sink").boolValue()) {
                seen = delivered = true;
                recordScalar("deliverySeconds", simTime().dbl());
            }
            else
                forward(f.a, f.b, f.c);
        }
    }

    void finish() override
    {
        recordScalar("unique", delivered);
        OceanPeer::finish();
    }
};

Define_Module(VoidPeer);

} // namespace inet

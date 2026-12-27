// SPDX-License-Identifier: LGPL-3.0-or-later

#include "ardora/applications/oceanaccess/OceanPeer.h"

#include <cmath>
#include <set>

#include "inet/power/contract/IEpEnergyStorage.h"

namespace inet {

// Two samples with bounded duplicate suppression, not a complete routing stack.
class LiveRoute : public OceanPeer
{
    enum Timer { ADVERTISE, OFFER, DUPLICATE, SECOND };
    struct Neighbor {
        unsigned depth, energy, rank;
        simtime_t expiry;
    };
    std::map<uint8_t, Neighbor> neighbors;
    power::IEpEnergyStorage *storage = nullptr;
    unsigned depth = 0, rank = 255, advertisements = 0;
    std::set<uint64_t> seen;
    int forwarded = 0, delivered = 0;
    double firstEnergy = 0;
    bool vapr = false;

    void start() override
    {
        depth = par("depthM").intValue();
        vapr = par("policy").stdstringValue() == "vapr";
        storage = check_and_cast<power::IEpEnergyStorage *>(getModuleByPath("^.energyStorage"));
        if (depth > 65535 || par("lifetime").doubleValue() <= 0 ||
            (par("policy").stdstringValue() != "vapr" && par("policy").stdstringValue() != "eedbr"))
            throw cRuntimeError("Invalid live route configuration");
        if (par("sink").boolValue())
            rank = 0;
        at(ADVERTISE, SimTime(1) + SimTime(id * 200, SIMTIME_MS));
        if (par("origin").boolValue())
            at(OFFER, SimTime(6));
    }

    void tick(int kind) override
    {
        if (kind == ADVERTISE) {
            if (vapr && !par("sink").boolValue()) {
                rank = 255;
                for (auto& [peer, n] : neighbors)
                    if (n.expiry > simTime() && n.rank < 254)
                        rank = std::min(rank, n.rank + 1);
            }
            // Advertisements carry centijoules, rounded down, from the storage.
            double residual = storage->getResidualEnergyCapacity().get();
            if (!advertisements)
                firstEnergy = residual;
            if (residual < 0 || residual >= 655.36)
                throw cRuntimeError("Residual energy outside advertisement range");
            auto energy = static_cast<unsigned>(std::floor(residual * 100));
            uint64_t payload = (uint64_t(depth) << 24) | (uint64_t(energy) << 8) | rank;
            transmit(HELLO, 0, payload);
            if (++advertisements < 4)
                at(ADVERTISE, simTime() + 1);
        }
        else {
            auto sequence = kind == SECOND ? 2 : 1;
            forward(sequence, 3);
            if (kind == OFFER) {
                at(SECOND, simTime() + 1);
                if (par("duplicate").boolValue())
                    at(DUPLICATE, simTime() + SimTime(500, SIMTIME_MS));
            }
        }
    }

    void forward(uint64_t sequence, uint64_t budget)
    {
        seen.insert(sequence);
        uint8_t best = 0;
        for (auto& [peer, n] : neighbors) {
            if (n.expiry <= simTime() || (vapr ? n.rank >= rank : n.depth >= depth))
                continue;
            if (!best || (vapr ? n.rank < neighbors.at(best).rank : n.energy > neighbors.at(best).energy))
                best = peer;
        }
        if (best && budget) {
            transmit(SAMPLE, best, sequence, budget - 1);
            forwarded++;
        }
    }

    void accept(const Frame& f) override
    {
        if (f.type == HELLO)
            neighbors[f.source] = {unsigned((f.a >> 24) & 65535), unsigned((f.a >> 8) & 65535),
                                   unsigned(f.a & 255), simTime() + par("lifetime").doubleValue()};
        else if (f.type == SAMPLE && f.destination == id && !seen.count(f.a)) {
            if (par("sink").boolValue()) {
                seen.insert(f.a);
                delivered++;
            }
            else
                forward(f.a, f.b);
        }
    }

    void finish() override
    {
        recordScalar("rank", rank);
        recordScalar("forwarded", forwarded);
        recordScalar("delivered", delivered);
        recordScalar("firstEnergyJ", firstEnergy);
        recordScalar("finalEnergyJ", storage->getResidualEnergyCapacity().get());
        OceanPeer::finish();
    }
};

Define_Module(LiveRoute);

} // namespace inet

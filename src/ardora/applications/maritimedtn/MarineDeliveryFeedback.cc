// SPDX-License-Identifier: LGPL-3.0-or-later
#include <map>
#include <memory>

#include "ardora/applications/maritime/MarineObservationCodec.h"
#include "inet/common/packet/Packet.h"

namespace inet {

class MarineDeliveryFeedback : public cSimpleModule, public cListener
{
  private:
    using cListener::finish;
    using cListener::receiveSignal;

    std::string role;
    uint32_t sourceId = 0, firstSourceId = 0, secondSourceId = 0;
    simtime_t maxAge;
    std::map<std::pair<uint32_t, uint64_t>, simtime_t> seen;
    int64_t accepted = 0, duplicates = 0, expired = 0, rejected = 0;

    virtual void initialize() override
    {
        role = par("role").stdstringValue();
        auto readId = [this](const char *name) {
            const auto value = par(name).intValue();
            if (value <= 0 || value > UINT32_MAX)
                throw cRuntimeError("Invalid delivery feedback %s", name);
            return static_cast<uint32_t>(value);
        };
        if (role == "endpoint")
            sourceId = readId("sourceId");
        else if (role == "relay") {
            firstSourceId = readId("firstSourceId");
            secondSourceId = readId("secondSourceId");
        }
        maxAge = par("maxAge");
        if (maxAge <= SIMTIME_ZERO || (role != "origin" && role != "relay" && role != "endpoint") ||
            (role == "relay" && firstSourceId == secondSourceId))
            throw cRuntimeError("Invalid delivery feedback configuration");
        if (role == "origin")
            getModuleByPath(par("agentModule"))->subscribe("deliveredBundle", this);
    }

    void accept(Packet *packet)
    {
        std::unique_ptr<Packet> owner(packet);
        simtime_t creation;
        auto header = MarineObservationCodec::readHeader(*packet, MarineObservationCodec::MAX_IPV4_PAYLOAD_BYTES,
                                                         simTime(), creation);
        if (!header || maxAge > SimTime::getMaxTime() - creation ||
            (role == "endpoint" && header->getSourceId() != sourceId) ||
            (role == "relay" && header->getSourceId() != firstSourceId && header->getSourceId() != secondSourceId)) {
            ++rejected;
            return;
        }
        if (simTime() - creation >= maxAge) {
            ++expired;
            return;
        }
        for (auto it = seen.begin(); it != seen.end();)
            if (it->second <= simTime())
                it = seen.erase(it);
            else
                ++it;
        const auto key = std::make_pair(header->getSourceId(), header->getSequence());
        if (!seen.emplace(key, creation + maxAge).second) {
            ++duplicates;
            return;
        }
        ++accepted;
        if (role == "relay")
            send(owner.release(), "out", header->getSourceId() == firstSourceId ? 0 : 1);
        else if (role == "origin")
            send(owner.release(), "out", 0);
    }

    virtual void receiveSignal(cComponent *, simsignal_t, cObject *value, cObject *) override
    {
        Enter_Method_Silent();
        accept(check_and_cast<Packet *>(value)->dup());
    }
    virtual void handleMessage(cMessage *message) override { accept(check_and_cast<Packet *>(message)); }
    virtual void finish() override
    {
        recordScalar("accepted", accepted);
        recordScalar("duplicates", duplicates);
        recordScalar("expired", expired);
        recordScalar("rejected", rejected);
    }
};

Define_Module(MarineDeliveryFeedback);

} // namespace inet

// SPDX-License-Identifier: LGPL-3.0-or-later

#ifndef __INET_ASMSOCKETTESTSUPPORT_H
#define __INET_ASMSOCKETTESTSUPPORT_H

#include "AsmCheck.h"
#include "ardora/linklayer/vdes/asm/AsmSocket.h"
#include "inet/common/packet/Packet.h"

namespace inet::vdes::test {

using namespace asm_;

struct AsmEndpoint : AsmSocket::Callback
{
    AsmSocket socket;
    std::vector<std::pair<uint64_t, AsmServiceResult>> outcomes;
    std::vector<Ptr<const Chunk>> deliveries;
    std::vector<simtime_t> deliveryTimes;

    virtual void socketBound(AsmServiceResult result) override { ASM_CHECK(result == ASM_SUCCESS); }
    virtual void socketClosed() override {}
    virtual void broadcastCompleted(uint64_t id, AsmServiceResult result) override { outcomes.emplace_back(id, result); }
    virtual void broadcastReceived(const Packet& packet) override
    {
        deliveries.push_back(packet.peekData());
        deliveryTimes.push_back(simTime());
    }
};

template<typename Message>
void verifyPayload(const Message& received, uint16_t identifier, const std::vector<uint8_t>& data)
{
    if (received.getApplicationId() != identifier || received.getPayloadBitsArraySize() != data.size() * 8)
        throw cRuntimeError("Wrong ASM application ID or payload length");
    for (size_t i = 0; i < received.getPayloadBitsArraySize(); i++)
        if (received.getPayloadBits(i) != bool(data[i / 8] & (0x80 >> (i % 8))))
            throw cRuntimeError("Wrong ASM payload bit %zu", i);
}

} // namespace inet::vdes::test

#endif

// SPDX-License-Identifier: LGPL-3.0-or-later
#pragma once

#include "../ProtocolCheck.h"
#include "inet/common/packet/Packet.h"
#include "inet/networklayer/common/L3AddressResolver.h"
#include "inet/networklayer/common/L3AddressTag_m.h"
#include "inet/transportlayer/common/L4PortTag_m.h"

inline void checkGatewayTags(const inet::Packet *packet, const char *source, int sourcePort, const char *destination, int destinationPort)
{
    const auto addresses = packet->getTag<inet::L3AddressInd>();
    const auto ports = packet->getTag<inet::L4PortInd>();
    PROTOCOL_CHECK(addresses->getSrcAddress() == inet::L3AddressResolver().resolve(source));
    PROTOCOL_CHECK(addresses->getDestAddress() == inet::L3AddressResolver().resolve(destination));
    PROTOCOL_CHECK(ports->getSrcPort() == sourcePort && ports->getDestPort() == destinationPort);
}

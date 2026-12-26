// SPDX-License-Identifier: LGPL-3.0-or-later
#pragma once

#include "ardora/linklayer/ais/AisFrameCodec.h"
#include "inet/common/ProtocolTag_m.h"
#include "inet/physicallayer/wireless/common/contract/packetlevel/SignalTag_m.h"

namespace inet::aistest {

inline void setFrameTags(Packet *packet, Hz frequency, W power = W(12.5))
{
    packet->addTag<PacketProtocolTag>()->setProtocol(&ais::aisFrameProtocol);
    auto band = packet->addTag<SignalBandReq>();
    band->setCenterFrequency(frequency);
    band->setBandwidth(Hz(25000));
    packet->addTag<SignalPowerReq>()->setPower(power);
}

} // namespace inet::aistest

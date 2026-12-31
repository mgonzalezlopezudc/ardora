// SPDX-License-Identifier: LGPL-3.0-or-later
#pragma once

#include <map>
#include <optional>
#include "ardora/linklayer/janus/JanusHeaderSerializer.h"

namespace inet::janus {

// Raw field codes preserve sentinels. AIS coordinates are absolute integer
// steps at this interface, including those transmitted as relative offsets.
struct JanusAnnexMessage
{
    int user = 0;
    int type = 0;
    std::map<std::string, int64_t> fields;
    std::string text;
    std::vector<uint8_t> opaque; // Complete encoded body before CRC for external coding/encryption.
    int reservationIndex = -1;
    bool mobile = false;
    bool receive = true;
    bool forward = false;
    int version = janusPacketVersion;
};

INET_API std::unique_ptr<Packet> encodeAnnexD(const JanusAnnexMessage& message, simtime_t baseline);
INET_API std::optional<JanusAnnexMessage> decodeAnnexD(const Packet& packet, simtime_t baseline, bool acceptLegacy = false);
INET_API uint16_t janusCargoCrc(const uint8_t *data, size_t length);
INET_API int janusChatLength(int exponent, int count);
INET_API int janusAisDepthCode(double metres);
INET_API int janusAisSpeedCode(double knots);

} // namespace inet::janus

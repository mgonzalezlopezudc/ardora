// SPDX-License-Identifier: LGPL-3.0-or-later
#pragma once

#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <vector>

#include "ardora/linklayer/vdes/asm/AsmFrameCodec.h"
#include "ardora/linklayer/vdes/sat/VdeSatFrameCodec.h"
#include "ardora/linklayer/vdes/ter/VdeTerDataFragment_m.h"
#include "ardora/linklayer/vdes/ter/VdeTerFrameCodec.h"

namespace inet::vdes::test {

namespace information_vectors {

inline uint8_t payloadOctet(int linkId, std::size_t offset)
{
    return static_cast<uint8_t>(0xb3u + linkId + 0x5du * offset + (offset >> 3));
}

template<typename Message>
void setPayload(Message& message, int linkId, std::size_t size)
{
    message.setPayloadArraySize(size);
    for (std::size_t i = 0; i < size; ++i)
        message.setPayload(i, payloadOctet(linkId, i));
}

} // namespace information_vectors

inline std::vector<uint8_t> expectedInformation(int linkId)
{
    // M.2092-2 Tables 7–11 give information block lengths. The literal
    // prefixes use the MAC field layouts below. Only the application
    // stimulus is shared with the production codec input.
    // The CRC octets were computed by polynomial long division as specified
    // in A2-1.2.5. For n CRC bits, the dividend is (data << n) XOR
    // (initial state << number of data bits), where data includes MAC fill.
    const auto block = [linkId](std::vector<uint8_t> prefix, std::size_t payloadBytes,
                           std::initializer_list<uint8_t> fill, std::initializer_list<uint8_t> crc) {
        for (std::size_t i = 0; i < payloadBytes; ++i)
            prefix.push_back(information_vectors::payloadOctet(linkId, i));
        prefix.insert(prefix.end(), fill);
        prefix.insert(prefix.end(), crc);
        return prefix;
    };
    switch (linkId) {
        case 1: // Table 28. Type 2 broadcast, 288 application bits including the identifier.
            return block({0x25, 0x68, 0x3a, 0xde, 0x68, 0xa9, 0x20, 0x4c, 0xa7}, 34,
                         {0x00}, {0xb2, 0x46, 0x52, 0x4e});
        case 4: // Table 28. Satellite broadcast at the full 864-bit application limit.
            return block({0x25, 0x68, 0x3a, 0xde, 0x68, 0xab, 0x60, 0x4c, 0xa7}, 106,
                         {}, {0x1e, 0x31, 0x19, 0x0a});
        case 2:
        case 3:
        case 6:
        case 7: {
            // Message 4 with just the application identifier.
            std::vector<uint8_t> data{0x41, 0xc0, 0x3a, 0xde, 0x68, 0xa9, 0xd6, 0xf3, 0x45, 0x88, 0x10, 0x4c, 0xa7};
            switch (linkId) {
                case 2: data.resize(108); return block(data, 0, {}, {0x9d, 0x82, 0xd9, 0x90});
                case 3: data.resize(172); return block(data, 0, {}, {0x0b, 0x2e, 0x1d, 0x3f});
                case 6: data.resize(80); return block(data, 0, {}, {0x26, 0x5e, 0x45, 0x4e});
                default: data.resize(128); return block(data, 0, {}, {0x35, 0xee, 0x2c, 0xf7});
            }
        }
        case 11: // Table 46. Bulletin board end fragment.
            return block({0x16, 0x00, 0x31, 0x07, 0x5b, 0xcd, 0x15, 0x2a, 0x13, 0x57, 0x03}, 38,
                         {0x51}, {0x7f, 0x8a, 0x30, 0xd0});
        case 17: // Table 40. Acknowledged short data.
            return block({0x5c, 0x00, 0xe5, 0x07, 0x5b, 0xcd, 0x15, 0x00, 0x3a, 0xde, 0x68, 0xb1, 0x03}, 216,
                         {0x51}, {0x40, 0x14, 0xc6, 0x5d});
        case 19: // Table 51. End fragment with continued resource usage.
            return block({0x4c, 0x02, 0xb9, 0x07, 0x5b, 0xcd, 0x15, 0x00, 0x3a, 0xde, 0x68, 0xb1, 0x05, 0xfe, 0x01}, 682,
                         {0x51}, {0x0d, 0x6a, 0x8f, 0xd8});
        case 20: // Table 74. Fixed-size paging response exercises fill and the CRC-16 exception.
            return block({0x15, 0x07, 0x5b, 0xcd, 0x15, 0x21, 0x37}, 0,
                         {0x23, 0x23, 0x23}, {0x71, 0x31});
        case 21: // Table 77. Uplink start fragment with remaining fragment count.
            return block({0x1e, 0x00, 0x54, 0x07, 0x5b, 0xcd, 0x15, 0x37, 0xa5, 0x3a, 0xde, 0x68, 0xb1, 0x01, 0x23}, 72,
                         {0x23}, {0xb2, 0x95, 0x40, 0x71});
        case 25: // Table 78. Downlink continuation fragment.
            return block({0x1f, 0x02, 0x4d, 0x3a, 0xde, 0x68, 0xb1, 0x37, 0x5a, 0x07, 0x5b, 0xcd, 0x15, 0x01, 0x43}, 577,
                         {0x23}, {0xc2, 0x0a, 0xe1, 0x7e});
        case 28: // Table 79. Downlink end fragment.
            return block({0x20, 0x0a, 0x48, 0x3a, 0xde, 0x68, 0xb1, 0x37, 0x5a, 0x07, 0x5b, 0xcd, 0x15, 0x01, 0x44}, 2620,
                         {0x23}, {0x09, 0x21, 0x91, 0xa0});
        case 32: // Table 85. Unacknowledged short downlink.
            return block({0x10, 0x00, 0x1f, 0x37, 0x3a, 0xde, 0x68, 0xb1, 0x07, 0x5b, 0xcd, 0x15}, 22,
                         {0x23}, {0x02, 0x1e, 0x50, 0x9e});
        default:
            throw cRuntimeError("No VDES information vector for Link ID %d", linkId);
    }
}

inline Ptr<BytesChunk> encodedFrame(int linkId)
{
    using information_vectors::payloadOctet;
    using information_vectors::setPayload;
    constexpr uint32_t shipId = 123456789;
    constexpr uint32_t peerId = 987654321;
    constexpr uint8_t satelliteId = 0x37;
    const auto satelliteFragment = [&](uint8_t type, uint8_t sessionId, uint32_t source,
                                       uint32_t destination, uint16_t index, std::size_t payloadBytes) {
        auto fragment = makeShared<sat::VdeSatFragment>();
        fragment->setMessageType(type);
        fragment->setSourceId(source);
        fragment->setSatelliteId(satelliteId);
        fragment->setSessionId(sessionId);
        fragment->setDestinationId(destination);
        fragment->setIndex(index);
        setPayload(*fragment, linkId, payloadBytes);
        fragment->setChunkLength(B(15 + payloadBytes));
        return sat::encodeVdeSatFrame(linkId, fragment);
    };
    switch (linkId) {
        case 1:
        case 4: {
            const size_t bits = linkId == 4 ? 848 : 272;
            auto message = makeShared<asm_::AsmBroadcastMessage>();
            message->setMessageId(2);
            message->setRepeatIndicator(2);
            message->setSessionId(0x2d);
            message->setSourceId(shipId);
            message->setApplicationId(0x4ca7);
            message->setPayloadBitsArraySize(bits);
            for (std::size_t i = 0; i < bits; ++i)
                message->setPayloadBits(i, (payloadOctet(linkId, i / 8) & (0x80 >> (i % 8))) != 0);
            message->setChunkLength(b(72 + bits));
            return asm_::encodeAsmFrame(linkId, message);
        }
        case 2:
        case 3:
        case 6:
        case 7: {
            auto message = makeShared<asm_::AsmIndividualMessage>();
            message->setSessionId(56);
            message->setSourceId(shipId);
            message->setDestinationId(peerId);
            message->setApplicationId(0x4ca7);
            message->setChunkLength(b(104));
            return asm_::encodeAsmDeliveryFrame(linkId, message);
        }
        case 11: {
            auto message = makeShared<ter::VdeTerTbbContinuation>();
            message->setMessageType(22);
            message->setSourceId(shipId);
            message->setControllerId(0x2a);
            message->setVersion(0x1357);
            message->setFragmentNumber(3);
            setPayload(*message, linkId, 38);
            message->setChunkLength(B(49));
            return ter::encodeVdeTerFrame(linkId, message);
        }
        case 17: {
            auto message = makeShared<ter::VdeTerShortData>();
            message->setMessageType(92);
            message->setSourceId(shipId);
            message->setDestinationId(peerId);
            message->setRetransmissionNumber(3);
            setPayload(*message, linkId, 216);
            message->setChunkLength(B(229));
            return ter::encodeVdeTerFrame(linkId, message);
        }
        case 19: {
            auto message = makeShared<ter::VdeTerDataFragment>();
            message->setMessageType(76);
            message->setSourceId(shipId);
            message->setDestinationId(peerId);
            message->setFragmentCount(5);
            message->setFramePosition(5);
            message->setFragmentNumber(0xfe);
            message->setContinueResource(true);
            setPayload(*message, linkId, 682);
            message->setChunkLength(B(697));
            return ter::encodeVdeTerFrame(linkId, message);
        }
        case 20: {
            auto message = makeShared<sat::VdeSatPageResponse>();
            message->setShipId(shipId);
            message->setCapabilities(0x21);
            message->setDownlinkCqi(0x37);
            return sat::encodeVdeSatFrame(linkId, message);
        }
        case 21:
            return satelliteFragment(30, 0xa5, shipId, peerId, 0x0123, 72);
        case 25:
            return satelliteFragment(31, 0x5a, peerId, shipId, 0x0143, 577);
        case 28:
            return satelliteFragment(32, 0x5a, peerId, shipId, 0x0144, 2620);
        case 32: {
            auto message = makeShared<sat::VdeSatShortDownlink>();
            message->setMessageType(16);
            message->setSatelliteId(satelliteId);
            message->setSourceId(peerId);
            message->setShipId(shipId);
            setPayload(*message, linkId, 22);
            message->setChunkLength(B(34));
            return sat::encodeVdeSatFrame(linkId, message);
        }
        default:
            throw cRuntimeError("No VDES information vector for Link ID %d", linkId);
    }
}

} // namespace inet::vdes::test

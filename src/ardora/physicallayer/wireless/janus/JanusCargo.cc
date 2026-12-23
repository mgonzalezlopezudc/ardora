// SPDX-License-Identifier: LGPL-3.0-or-later

#include "ardora/physicallayer/wireless/janus/JanusCargo.h"

#include "ardora/linklayer/janus/JanusIntervals.h"
#include "ardora/physicallayer/wireless/janus/JanusPhyProfile.h"

namespace inet::janus {

const Protocol janusToneProtocol("janusTones", "JANUS frequency slots");

Ptr<const JanusHeader> validateJanusChat(const Packet& packet, simtime_t baselineDuration)
{
    if (packet.getDataLength() < B(11) || packet.getDataLength() > B(488) || packet.getDataLength().get<b>() % 8)
        return nullptr;
    Ptr<const JanusHeader> header;
    try {
        header = packet.peekAtFront<JanusHeader>(b(64));
    }
    catch (const cRuntimeError&) {
        return nullptr;
    }
    if (header->getVersion() != janusPacketVersion || header->getClassUserId() != 11 ||
        header->getApplicationType() != 2 || computeJanusCrc(*header) != header->getCrc())
        return nullptr;
    const auto schedule = decodeJanusSchedule(*header);
    const auto data = header->getApplicationData();
    if (!schedule || schedule->repeat || (data & 7) || ((data >> 11) & 255) == 255)
        return nullptr;
    // ANEP-87 A v2, Table XXIX. The length includes the two CRC bytes.
    constexpr int bases[] = {0, 32, 96, 224};
    const int exponent = (data >> 24) & 3;
    const int size = bases[exponent] + ((1 + int((data >> 19) & 31)) << exponent);
    if (packet.getDataLength() != B(8 + size) || schedule->interval < baselineDuration / 11 * (size + 1))
        return nullptr;
    const auto bytes = packet.peekDataAsBytes();
    // Table XXIX specifies the polynomial. This profile uses a zero
    // initial register, MSB first, with the high byte transmitted first.
    uint16_t crc = 0;
    for (int i = 8; i < 8 + size - 2; ++i) {
        crc ^= uint16_t(bytes->getByte(i)) << 8;
        for (int j = 0; j < 8; ++j)
            crc = (crc << 1) ^ ((crc & 0x8000) ? 0x8005 : 0);
    }
    return bytes->getByte(6 + size) == (crc >> 8) && bytes->getByte(7 + size) == (crc & 255) ? header : nullptr;
}

namespace {

// ANEP-87 A v2 §§2.1.3–4, 2.1.6 and 2.1.8.
constexpr uint32_t preamble = 0xaec7cd20;
constexpr int generators[] = {0x1af, 0x11d};

int parity(int bits)
{
    int result = 0;
    for (; bits; bits &= bits - 1)
        result ^= 1;
    return result;
}

int depth(int length)
{
    for (int d = 2; ; ++d) {
        if (d * d <= length || length % d == 0)
            continue;
        int divisor = 2;
        while (divisor * divisor <= d && d % divisor != 0)
            ++divisor;
        if (divisor * divisor > d)
            return d;
    }
}

int tonePair(int chip)
{
    const int row = (chip / 12) % 156;
    const int column = (1 << (1 + chip % 12)) % 13;
    return ((1 + row / 13) * column + row % 13 * column * column) % 13;
}

} // namespace

std::vector<uint8_t> encodeJanusTones(const std::vector<uint8_t>& frame)
{
    if (frame.size() <= 8 || frame.size() > 488)
        throw cRuntimeError("Invalid JANUS cargo frame length");
    std::vector<uint8_t> tones;
    auto append = [&](int bit) { tones.push_back(2 * tonePair(tones.size()) + bit); };
    for (int bit = 31; bit >= 0; --bit)
        append((preamble >> bit) & 1);
    auto encodeBlock = [&](size_t begin, size_t end) {
        int state = 0;
        std::vector<uint8_t> coded(16, 0); // Eight leading zero bits, rate 1/2.
        for (size_t i = begin; i < end; ++i)
            for (int bit = 7; bit >= 0; --bit) {
                state = ((state << 1) | ((frame[i] >> bit) & 1)) & 511;
                for (int generator : generators)
                    coded.push_back(parity(state & generator));
            }
        const int stride = depth(coded.size());
        for (size_t i = 0; i < coded.size(); ++i)
            append(coded[(i * stride) % coded.size()]);
    };
    encodeBlock(0, 8);
    encodeBlock(8, frame.size());
    return tones;
}

std::vector<uint8_t> recoverJanusFrame(const std::vector<uint8_t>& tones)
{
    if (tones.size() < baselineChips + 32 || tones.size() > baselineChips + 481 * 16 || tones.size() % 16)
        return {};
    for (size_t i = 0; i < tones.size(); ++i)
        if (tones[i] / 2 != tonePair(i) ||
            (i < preambleChips && (tones[i] & 1u) != ((preamble >> (31 - i)) & 1u)))
            return {};
    std::vector<uint8_t> bytes;
    auto recoverBlock = [&](int begin, int end) {
        const int length = end - begin;
        const int stride = depth(length);
        std::vector<uint8_t> coded(length);
        for (int i = 0; i < length; ++i)
            coded[(i * stride) % length] = tones[begin + i] & 1;
        int state = 0;
        for (int i = 0; i < length; i += 2) {
            // g1 has a unit constant term, so the first parity and the
            // preceding eight bits determine this bit. Check g2 separately.
            state = (state << 1) & 511;
            state |= coded[i] ^ parity(state & generators[0]);
            if (parity(state & generators[1]) != coded[i + 1] || (i < 16 && state != 0))
                return false;
            if (i >= 16 && i % 16 == 14)
                bytes.push_back(state & 255);
        }
        return true;
    };
    if (!recoverBlock(preambleChips, baselineChips) || !recoverBlock(baselineChips, tones.size()))
        return {};
    return bytes;
}

} // namespace inet::janus

// SPDX-License-Identifier: LGPL-3.0-or-later

#include "ardora/physicallayer/wireless/janus/JanusCargo.h"

#include <algorithm>

#include "ardora/linklayer/janus/JanusIntervals.h"
#include "ardora/physicallayer/wireless/janus/JanusPhyProfile.h"

namespace inet::janus {

const Protocol janusToneProtocol("janusTones", "JANUS frequency slots");

static int chatLength(int exponent, int count)
{
    constexpr int bases[] = {0, 32, 96, 224};
    return bases[exponent] + ((count + 1) << exponent);
}

// Table XXIX specifies the polynomial. This profile uses a zero initial
// register, MSB first, with the high byte transmitted first.
static uint16_t chatCrc(const uint8_t *data, size_t length)
{
    uint16_t crc = 0;
    for (size_t i = 0; i < length; ++i) {
        crc ^= uint16_t(data[i]) << 8;
        for (int bit = 0; bit < 8; ++bit)
            crc = (crc << 1) ^ ((crc & 0x8000) ? 0x8005 : 0);
    }
    return crc;
}

std::unique_ptr<Packet> makeJanusChat(const std::string& text, uint8_t station, uint8_t destination, bool mobile, simtime_t baselineDuration)
{
    // Table XXIX length includes the CRC. Zero padding fills representable lengths.
    for (unsigned char c : text)
        if (c == 0 || c > 127)
            throw cRuntimeError("JANUS chat requires nonzero 8-bit ASCII characters");
    if (text.empty() || text.size() > 478 || station == 255)
        throw cRuntimeError("JANUS chat requires 1 to 478 characters and a station ID below 255");
    const int needed = text.size() + 2;
    int exponent = -1, count = 0, size = 0;
    for (int e = 0; e < 4 && exponent < 0; ++e)
        for (int x = 0; x < 32; ++x) {
            int candidate = chatLength(e, x);
            if (candidate >= 3 && candidate >= needed) {
                exponent = e;
                count = x;
                size = candidate;
                break;
            }
        }
    if (exponent < 0)
        throw cRuntimeError("JANUS chat text exceeds the 478-byte cargo limit");
    auto header = makeShared<JanusHeader>();
    header->setMobilityFlag(mobile);
    header->setScheduleFlag(true);
    header->setClassUserId(11);
    header->setApplicationType(2);
    // Select the first representable Annex B interval covering the coded
    // cargo. A longer chip duration leaves the reservation table unchanged.
    const auto duration = baselineDuration / 11 * (size + 1);
    int reservation = 0;
    for (; reservation < 128; ++reservation) {
        header->setApplicationData(uint64_t(reservation) << 26);
        auto schedule = decodeJanusSchedule(*header);
        if (schedule && schedule->interval >= duration)
            break;
    }
    if (reservation == 128)
        throw cRuntimeError("JANUS chat cargo cannot fit a reservation");
    uint64_t data = (uint64_t(reservation) << 26) | (uint64_t(exponent) << 24) |
            (uint64_t(count) << 19) | (uint64_t(station) << 11) |
            (uint64_t(destination) << 3);
    header->setApplicationData(data);
    header->setCrc(computeJanusCrc(*header));
    std::vector<uint8_t> cargo(text.begin(), text.end());
    cargo.resize(size - 2, 0);
    auto crc = chatCrc(cargo.data(), cargo.size());
    cargo.push_back(crc >> 8);
    cargo.push_back(crc & 255);
    auto packet = std::make_unique<Packet>("JANUS Generic Text Chat");
    packet->insertAtBack(header);
    packet->insertAtBack(makeShared<BytesChunk>(cargo));
    return packet;
}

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
    const int exponent = (data >> 24) & 3;
    const int size = chatLength(exponent, (data >> 19) & 31);
    if (packet.getDataLength() != B(8 + size) || schedule->interval < baselineDuration / 11 * (size + 1))
        return nullptr;
    const auto bytes = packet.peekDataAsBytes();
    const auto crc = chatCrc(bytes->getBytes().data() + 8, size - 2);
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
    if (frame.size() < 8 || frame.size() > 488)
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
    if (frame.size() > 8)
        encodeBlock(8, frame.size());
    return tones;
}

std::vector<uint8_t> recoverJanusFrame(const std::vector<uint8_t>& tones)
{
    if ((tones.size() != baselineChips && tones.size() < baselineChips + 32) || tones.size() > baselineChips + 481 * 16 || tones.size() % 16)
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
    if (!recoverBlock(preambleChips, baselineChips) || (tones.size() > baselineChips && !recoverBlock(baselineChips, tones.size())))
        return {};
    return bytes;
}

std::vector<uint8_t> correctJanusFrame(const std::vector<uint8_t>& tones)
{
    if ((tones.size() != baselineChips && tones.size() < baselineChips + 32) ||
        tones.size() > baselineChips + 481 * 16 || tones.size() % 16)
        return {};
    for (size_t i = 0; i < tones.size(); ++i) {
        if (i < preambleChips) {
            if (tones[i] / 2 != tonePair(i) || (tones[i] & 1u) != ((preamble >> (31 - i)) & 1u))
                return {};
        }
        else if (tones[i] != 255 && tones[i] / 2 != tonePair(i))
            return {};
    }
    // The usual error-free path needs no trellis allocation.
    auto clean = recoverJanusFrame(tones);
    if (!clean.empty())
        return clean;
    std::vector<uint8_t> bytes;
    auto decodeBlock = [&](int begin, int end) {
        const int length = end - begin;
        const int stride = depth(length);
        std::vector<uint8_t> coded(length);
        for (int i = 0; i < length; ++i)
            coded[(i * stride) % length] = tones[begin + i] == 255 ? 255 : tones[begin + i] & 1;
        // The first eight input bits are fixed to zero, hence their sixteen
        // encoded bits contribute the same metric to every possible path.
        const int steps = (length - 16) / 2;
        constexpr int states = 256;
        constexpr int infinity = 1000000000;
        std::vector<int> metric(states, infinity), nextMetric(states);
        std::vector<uint8_t> count(states, 0), nextCount(states);
        std::vector<uint8_t> predecessor(size_t(steps) * states);
        metric[0] = 0;
        count[0] = 1;
        for (int step = 0; step < steps; ++step) {
            std::fill(nextMetric.begin(), nextMetric.end(), infinity);
            std::fill(nextCount.begin(), nextCount.end(), 0);
            for (int state = 0; state < states; ++state) {
                if (!count[state])
                    continue;
                for (int bit = 0; bit < 2; ++bit) {
                    const int full = (state << 1) | bit;
                    const int target = full & 255;
                    int distance = metric[state];
                    for (int j = 0; j < 2; ++j) {
                        const auto observed = coded[16 + 2 * step + j];
                        distance += observed != 255 && observed != parity(full & generators[j]);
                    }
                    if (distance < nextMetric[target]) {
                        nextMetric[target] = distance;
                        nextCount[target] = count[state];
                        predecessor[size_t(step) * states + target] = state;
                    }
                    else if (distance == nextMetric[target])
                        nextCount[target] = std::min(2, int(nextCount[target]) + int(count[state]));
                }
            }
            metric.swap(nextMetric);
            count.swap(nextCount);
        }
        int best = infinity, state = 0, paths = 0;
        for (int candidate = 0; candidate < states; ++candidate) {
            if (metric[candidate] < best) {
                best = metric[candidate];
                state = candidate;
                paths = count[candidate];
            }
            else if (metric[candidate] == best)
                paths = std::min(2, paths + int(count[candidate]));
        }
        if (paths != 1)
            return false;
        std::vector<uint8_t> decoded(steps / 8, 0);
        for (int step = steps - 1; step >= 0; --step) {
            decoded[step / 8] |= (state & 1) << (7 - step % 8);
            state = predecessor[size_t(step) * states + state];
        }
        bytes.insert(bytes.end(), decoded.begin(), decoded.end());
        return true;
    };
    if (!decodeBlock(preambleChips, baselineChips) ||
        (tones.size() > baselineChips && !decodeBlock(baselineChips, tones.size())))
        return {};
    return bytes;
}

} // namespace inet::janus

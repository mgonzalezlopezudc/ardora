// SPDX-License-Identifier: LGPL-3.0-or-later

#include "ardora/physicallayer/wireless/janus/JanusCargo.h"

#include <algorithm>
#include <array>
#include <optional>

#include "ardora/linklayer/janus/JanusAnnexD.h"
#include "ardora/linklayer/janus/JanusIntervals.h"
#include "ardora/physicallayer/wireless/janus/JanusPhyProfile.h"
#include "inet/common/checksum/Checksum.h"

namespace inet::janus {

const Protocol janusToneProtocol("janusTones", "JANUS frequency slots");

std::unique_ptr<Packet> makeJanusChat(const std::string& text, uint8_t station, uint8_t destination, bool mobile, simtime_t baselineDuration, int version)
{
    JanusAnnexMessage message;
    message.version = version;
    message.user = 11;
    message.type = 2;
    message.mobile = mobile;
    message.text = text;
    message.fields = {{"sender", station}, {"destination", destination}};
    auto packet = encodeAnnexD(message, baselineDuration);
    packet->setName("JANUS Generic Text Chat");
    return packet;
}

Ptr<const JanusHeader> validateJanusChat(const Packet& packet, simtime_t baselineDuration, bool acceptLegacy)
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
    if ((header->getVersion() != janusPacketVersion && !(acceptLegacy && header->getVersion() == 3)) || header->getClassUserId() != 11 ||
        header->getApplicationType() != 2 || computeJanusCrc(*header) != header->getCrc())
        return nullptr;
    const auto schedule = decodeReceivedJanusSchedule(*header, acceptLegacy);
    const auto data = header->getApplicationData();
    if (!schedule || schedule->repeat || (data & 7) || ((data >> 11) & 255) == 255)
        return nullptr;
    // ANEP-87 A v2, Table XXIX. The length includes the two CRC bytes.
    const int exponent = (data >> 24) & 3;
    const int size = janusChatLength(exponent, (data >> 19) & 31);
    if (packet.getDataLength() != B(8 + size) || schedule->interval < baselineDuration / 11 * (size + 1))
        return nullptr;
    const auto bytes = packet.peekDataAsBytes();
    // All-zero cargo has a valid CRC. Require nonempty ASCII followed only
    // by optional zero padding, as in the Annex D plaintext decoder.
    if (!bytes->getByte(8))
        return nullptr;
    bool padding = false;
    for (int i = 8; i < 6 + size; ++i) {
        const auto value = bytes->getByte(i);
        if (value > 127 || (padding && value))
            return nullptr;
        padding = value == 0;
    }
    const auto crc = janusCargoCrc(bytes->getBytes().data() + 8, size - 2);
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

// Follow all paths consistent with the observed data. The forced prefix
// contributes the same distance to every path. A tie rejects the block,
// while no surviving path or too many alternatives requires full Viterbi.
std::optional<std::vector<uint8_t>> decodeErasures(const std::vector<uint8_t>& coded)
{
    struct Path {
        uint8_t state = 0;
        std::vector<uint8_t> bytes;
    };
    std::array<Path, 8> paths;
    size_t count = 1;
    paths[0].bytes.reserve(coded.size() / 16 - 1);
    for (size_t i = 16; i < coded.size(); i += 2) {
        const auto first = coded[i], second = coded[i + 1];
        if (first == 255 && second == 255) {
            if (count > paths.size() / 2)
                return std::nullopt;
            for (size_t j = 0; j < count; ++j) {
                paths[j].state <<= 1;
                paths[j + count] = paths[j];
                paths[j + count].state |= 1;
            }
            count *= 2;
        }
        else {
            // Both generators have a unit constant term. Either surviving
            // parity determines the next bit for a given state.
            for (size_t j = 0; j < count;) {
                const int shifted = paths[j].state << 1;
                const int bit = first == 255 ? second ^ parity(shifted & generators[1])
                                             : first ^ parity(shifted & generators[0]);
                if (first != 255 && second != 255 && second != parity((shifted | bit) & generators[1])) {
                    --count;
                    if (j != count)
                        paths[j] = std::move(paths[count]);
                    continue;
                }
                paths[j++].state = (shifted | bit) & 255;
            }
            if (count == 0)
                return std::nullopt;
        }
        // Keep distinct histories even if they reach the same encoder state.
        if (i % 16 == 14)
            for (size_t j = 0; j < count; ++j)
                paths[j].bytes.push_back(paths[j].state);
    }
    if (count != 1)
        return std::vector<uint8_t>{};
    return std::move(paths[0].bytes);
}

// Signed reliability after deinterleaving. Positive values favor one.
// Hard decisions have unit weight and erasures cost neither branch.
std::vector<uint8_t> viterbi(const std::vector<double>& coded, bool trailingZero = false, bool chat = false)
{
    // In the leading-zero convention the first sixteen coded bits contribute
    // the same metric to every path. The v3 convention instead ends at zero.
    const int offset = trailingZero ? 0 : 16;
    const int steps = (coded.size() - offset) / 2;
    constexpr int states = 256;
    constexpr double infinity = INFINITY;
    std::vector<double> metric(states, infinity), nextMetric(states);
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
                double distance = metric[state];
                for (int j = 0; j < 2; ++j) {
                    const auto observed = coded[offset + 2 * step + j];
                    distance += parity(full & generators[j]) ? std::max(0.0, -observed) : std::max(0.0, observed);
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
    double best = infinity;
    int state = 0, paths = 0;
    for (int candidate = 0; candidate < (trailingZero ? 1 : states); ++candidate) {
        if (metric[candidate] < best) {
            best = metric[candidate];
            state = candidate;
            paths = count[candidate];
        }
        else if (metric[candidate] == best)
            paths = std::min(2, paths + int(count[candidate]));
    }
    if (paths != 1)
        return {};
    auto traceback = [&](int end) {
        std::vector<uint8_t> bytes(steps / 8, 0);
        for (int step = steps - 1; step >= 0; --step) {
            bytes[step / 8] |= (end & 1) << (7 - step % 8);
            end = predecessor[size_t(step) * states + end];
        }
        return bytes;
    };
    auto decoded = traceback(state);
    if (trailingZero)
        decoded.pop_back();
    if (!chat || best == 0)
        return decoded; // Never reinterpret a perfectly received invalid codeword.

    // In v4 the final CRC byte is also the unterminated encoder state.
    // Keep one survivor per state and consider only nearby alternatives.
    const size_t textSize = decoded.size() - 2;
    auto validCrc = [textSize](const std::vector<uint8_t>& bytes) {
        return janusCargoCrc(bytes.data(), textSize) == (bytes[textSize] << 8 | bytes[textSize + 1]);
    };
    if (validCrc(decoded))
        return decoded;
    double mean = 0;
    for (size_t i = offset; i < coded.size(); ++i)
        mean += std::abs(coded[i]);
    mean /= coded.size() - offset;
    std::array<int, states> order;
    for (int i = 0; i < states; ++i)
        order[i] = i;
    constexpr int limit = 8;
    std::partial_sort(order.begin(), order.begin() + limit + 1, order.end(),
            [&](int a, int b) { return metric[a] < metric[b]; });
    std::vector<uint8_t> alternative;
    for (int i = 1; i < limit; ++i) {
        const int end = order[i];
        if (metric[end] - best > mean || metric[end] == metric[order[limit]])
            break;
        if (count[end] != 1)
            continue;
        auto candidate = traceback(end);
        if (!candidate.front() || !validCrc(candidate))
            continue;
        bool padding = false, ascii = true;
        for (size_t j = 0; j < textSize; ++j) {
            if (candidate[j] > 127 || (padding && candidate[j]))
                ascii = false;
            padding |= candidate[j] == 0;
        }
        if (!ascii)
            continue;
        if (!alternative.empty())
            return decoded; // Ambiguous evidence.
        alternative = std::move(candidate);
    }
    if (!alternative.empty())
        return alternative;
    return decoded;
}

} // namespace

static std::vector<uint8_t> decodeSoftBlock(const std::vector<double>& metrics, bool trailingZero, bool chat = false)
{
    std::vector<double> coded(metrics.size());
    const int stride = depth(metrics.size());
    for (size_t i = 0; i < metrics.size(); ++i)
        coded[(i * stride) % metrics.size()] = metrics[i];
    return viterbi(coded, trailingZero, chat);
}

std::vector<uint8_t> decodeJanusSoftBlock(const std::vector<double>& metrics)
{
    if (metrics.size() < 32 || metrics.size() > 481 * 16 || metrics.size() % 16)
        return {};
    return decodeSoftBlock(metrics, false);
}

std::vector<uint8_t> decodeJanusSoftChat(const std::vector<double>& metrics)
{
    if (metrics.size() < 4 * 16 || metrics.size() > 481 * 16 || metrics.size() % 16)
        return {};
    return decodeSoftBlock(metrics, false, true);
}

std::vector<uint8_t> decodeJanusV3SoftBaseline(const std::vector<double>& metrics)
{
    if (metrics.size() != encodedDataChips)
        return {};
    return decodeSoftBlock(metrics, true);
}

std::vector<uint8_t> decodeJanusV3SoftCargo(const std::vector<double>& metrics)
{
    if (metrics.size() < 32 || metrics.size() > 481 * 16 || metrics.size() % 16)
        return {};
    return decodeSoftBlock(metrics, true);
}

int janusV3CargoSize(const std::vector<uint8_t>& header)
{
    if (header.size() < 8 || header[0] >> 4 != 3 || header[1] != 16 ||
        header[2] >> 2 != 0 || generic_crc8(header.data(), 7, 0x07, 0, false, false, 0) != header[7])
        return -1;
    const unsigned index = header[6] & 63;
    return index == 0 ? 0 : index < 4 ? 1 << (index - 1) : 8 * (index - 3);
}

int janusTonePair(int chip)
{
    return tonePair(chip);
}

int janusPreambleBin(int chip)
{
    return 2 * tonePair(chip) + ((preamble >> (31 - chip)) & 1);
}

static std::vector<uint8_t> encodeTones(const std::vector<uint8_t>& frame, bool trailingZero)
{
    if (frame.size() < 8 || frame.size() > 488)
        throw cRuntimeError("Invalid JANUS cargo frame length");
    std::vector<uint8_t> tones;
    auto append = [&](int bit) { tones.push_back(2 * tonePair(tones.size()) + bit); };
    for (int bit = 31; bit >= 0; --bit)
        append((preamble >> bit) & 1);
    auto encodeBlock = [&](size_t begin, size_t end) {
        int state = 0;
        // The reference v3 modem flushes the trellis with eight zeros.
        // The default framing prefixes eight zeros at rate 1/2.
        std::vector<uint8_t> coded(trailingZero ? 0 : 16, 0);
        for (size_t i = begin; i < end + trailingZero; ++i) {
            const int byte = i == end ? 0 : frame[i];
            for (int bit = 7; bit >= 0; --bit) {
                state = ((state << 1) | ((byte >> bit) & 1)) & 511;
                for (int generator : generators)
                    coded.push_back(parity(state & generator));
            }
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

std::vector<uint8_t> encodeJanusTones(const std::vector<uint8_t>& frame)
{
    return encodeTones(frame, false);
}

std::vector<uint8_t> encodeJanusV3BaselineTones(const std::vector<uint8_t>& frame)
{
    if (frame.size() != 8 || (frame[0] >> 4) != 3)
        throw cRuntimeError("Expected a JANUS version 3 baseline");
    return encodeTones(frame, true);
}

std::vector<uint8_t> encodeJanusV3Tones(const std::vector<uint8_t>& frame)
{
    const int cargoSize = janusV3CargoSize(frame);
    if (cargoSize < 0 || frame.size() != size_t(8 + cargoSize))
        throw cRuntimeError("Invalid JANUS v3 class 016-00 frame or cargo length");
    return encodeTones(frame, true);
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
    std::vector<uint8_t> bytes;
    auto decodeBlock = [&](int begin, int end) {
        const int length = end - begin;
        const int stride = depth(length);
        std::vector<uint8_t> coded(length);
        for (int i = 0; i < length; ++i)
            coded[(i * stride) % length] = tones[begin + i] == 255 ? 255 : tones[begin + i] & 1;
        if (auto direct = decodeErasures(coded)) {
            if (direct->empty())
                return false;
            bytes.insert(bytes.end(), direct->begin(), direct->end());
            return true;
        }
        std::vector<double> metrics(length);
        for (int i = 0; i < length; ++i)
            metrics[i] = coded[i] == 255 ? 0 : coded[i] ? 1 : -1;
        auto decoded = viterbi(metrics);
        if (decoded.empty())
            return false;
        bytes.insert(bytes.end(), decoded.begin(), decoded.end());
        return true;
    };
    if (!decodeBlock(preambleChips, baselineChips) ||
        (tones.size() > baselineChips && !decodeBlock(baselineChips, tones.size())))
        return {};
    return bytes;
}

} // namespace inet::janus

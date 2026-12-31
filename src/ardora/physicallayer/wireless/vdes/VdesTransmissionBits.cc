// SPDX-License-Identifier: LGPL-3.0-or-later

#include "ardora/physicallayer/wireless/vdes/VdesTransmissionBits.h"

#include <array>
#include <memory>
#include <string>

namespace inet::physicallayer {

namespace {

// M.2092-2 Tables 4–6. Each six-character data mask selects X,Y0,Y1
// then X',Y'0,Y'1. Table 4 selects a separate Table 6 tail pattern.
struct TurboCode
{
    int link;
    int blocks;
    int k1;
    int k2;
    std::array<int, 8> primes;
    std::string_view data;
    std::string_view tailId;
};

constexpr auto half = "110000100010";
constexpr auto third = "110010";
constexpr auto quarter = "111001110011";
constexpr auto threeQuarters = "101000100000100000100000100000100001";
constexpr TurboCode codes[] = {
    {4, 1, 4, 238, {113, 31, 59, 163, 29, 181, 101, 11}, threeQuarters, "8a"},
    {5, 1, 2, 144, {47, 17, 233, 127, 239, 139, 199, 163}, threeQuarters, "8b"},
    {6, 1, 2, 336, {37, 101, 191, 149, 79, 131, 229, 31}, threeQuarters, "8b"},
    {7, 1, 4, 264, {23, 31, 167, 223, 59, 113, 47, 211}, threeQuarters, "8b"},
    {11, 1, 2, 216, {127, 191, 241, 5, 83, 109, 107, 179}, half, "6a"},
    {17, 1, 6, 312, {211, 61, 227, 239, 181, 79, 73, 193}, half, "6a"},
    {19, 1, 16, 351, {137, 101, 223, 41, 67, 131, 61, 47}, threeQuarters, "8"},
    {20, 1, 2, 48, {37, 83, 211, 61, 107, 101, 149, 167}, quarter, "2a"},
    {21, 1, 2, 368, {139, 17, 241, 47, 109, 11, 29, 163}, "100000100000100000110010", "7a"},
    {25, 1, 12, 398, {31, 37, 43, 47, 53, 59, 61, 67}, half, "6a"},
    {28, 4, 16, 330, {31, 37, 43, 47, 53, 59, 61, 67}, quarter, "2b"},
    {32, 1, 2, 156, {37, 79, 29, 139, 151, 97, 181, 157}, quarter, "2e"},
    {33, 1, 8, 535, {59, 37, 157, 167, 239, 83, 163, 29}, third, "4a"},
    {34, 2, 16, 260, {163, 157, 149, 137, 197, 47, 241, 251}, third, {}},
};

struct Constituent
{
    const bool second;
    VdesTransmissionBits::EncoderTrace *trace;
    bool d1 = false, d2 = false, d3 = false;

    std::array<bool, 3> clock(bool input, bool terminate = false)
    {
        // Figure 8. Feeding back the two taps shifts zero into stage one.
        const bool x = terminate ? d2 ^ d3 : input;
        const bool next = x ^ d2 ^ d3;
        const bool y0 = next ^ d1 ^ d3;
        const bool y1 = y0 ^ d2;
        d3 = d2;
        d2 = d1;
        d1 = next;
        const std::array<bool, 3> outputs{x, y0, y1};
        if (trace)
            trace->push_back({second, terminate, outputs, {d1, d2, d3}});
        return outputs;
    }
};

void encodeBlock(BitVector& out, BitVector& interleaved, const BitVector& in, int start, int length,
        const TurboCode& code, VdesTransmissionBits::EncoderTrace *trace)
{
    Constituent first{false, trace}, second{true, trace};
    const int k2 = code.k2;
    for (int s = 0; s < length; ++s) {
        // A2-1.2.4.3, with both input and output indexed from zero.
        const int m = s % 2;
        const int i = s / (2 * k2);
        const int j = (s / 2) % k2;
        const int t = (19 * i + 1) % (code.k1 / 2);
        const int c = (code.primes[t % 8] * j + 21 * m) % k2;
        const int permuted = 2 * t + c * code.k1 + 1 - m;
        const auto upper = first.clock(in.getBit(start + s));
        const bool source = in.getBit(start + permuted);
        interleaved.appendBit(source);
        const auto lower = second.clock(source);
        const auto mask = code.data.substr((6 * s) % code.data.size(), 6);
        for (int bit = 0; bit < 6; ++bit)
            if (mask[bit] == '1')
                out.appendBit(bit < 3 ? upper[bit] : lower[bit - 3]);
    }
    VdesTransmissionBits::TurboTail tail;
    for (size_t period = 0; period < tail.size(); ++period)
        tail[period] = (period < 3 ? first : second).clock(false, true);
    // Table 4 note (2): Link 34 terminates the trellises but transmits
    // no tail bits at either block boundary.
    if (!code.tailId.empty())
        VdesTransmissionBits::appendTurboTail(out, code.tailId, tail);
}

void appendHeader(BitVector& out, uint8_t link)
{
    // Tables 1–3. Each training symbol uses two identical QPSK bits.
    for (char bit : std::string_view("1" "1111100110101" "0000011001010"))
        out.appendBit(bit == '1', 2);
    VdesTransmissionBits::appendLinkId(out, link);
}

BitVector unpack(const VdesPhyMode& mode, const std::vector<uint8_t>& frame, bool hasLinkPrefix)
{
    // A standalone FEC profile does not supply burst timing or modulation.
    if (mode.informationBytes != getVdesPhyMode(mode.linkId).informationBytes ||
            frame.size() != size_t(mode.informationBytes + hasLinkPrefix))
        throw cRuntimeError("Unexpected VDES information block size");
    BitVector input;
    for (size_t byte = hasLinkPrefix; byte < frame.size(); ++byte)
        for (int bit = 7; bit >= 0; --bit)
            input.appendBit((frame[byte] >> bit) & 1);
    return input;
}

} // namespace

void VdesTransmissionBits::appendTurboTail(BitVector& out, std::string_view patternId, const TurboTail& tail)
{
    // Table 6 gives copy counts for six outputs per clock. Omit the
    // inactive branch's three zero columns, retaining X, Y0, Y1 in order.
    static constexpr struct {
        std::string_view id;
        std::string_view copies;
    } patterns[] = {
        {"0",  "311311311311311311"},
        {"1",  "311311211211211311"},
        {"2",  "211211211211211211"},
        {"2a", "111111111111111111"},
        {"2b", "111111110111111110"},
        {"2c", "110110110110110110"},
        {"2d", "110100100110100100"},
        {"2e", "211211210211211200"},
        {"3",  "111211211211111111"},
        {"4",  "210210210210210210"},
        {"4a", "210210200210210010"},
        {"5",  "111111101111111101"},
        {"6",  "110110110110110110"},
        {"6a", "110110100110110100"},
        {"6b", "110100100110100100"},
        {"7",  "100101101100101100"},
        {"7a", "110100100110100100"},
        {"7b", "110110110110110110"},
        {"8",  "101101101101101101"},
        {"8a", "101101101101101100"},
        {"8b", "101101100101101100"},
        {"9",  "110100100110100100"},
    };
    for (const auto& pattern : patterns) {
        if (pattern.id != patternId)
            continue;
        size_t index = 0;
        for (const auto& clock : tail)
            for (bool bit : clock)
                out.appendBit(bit, pattern.copies[index++] - '0');
        return;
    }
    throw cRuntimeError("Unknown VDES turbo tail pattern '%s'", std::string(patternId).c_str());
}

uint32_t VdesTransmissionBits::appendLinkId(BitVector& out, unsigned int linkId)
{
    if (linkId >= 64)
        throw cRuntimeError("VDES Link ID %u exceeds six bits", linkId);
    // M.2092-2 Table 2, D0 first. Apply the fixed mask after row selection.
    constexpr uint32_t rows[] = {0x82e9e996, 0x41d5d555, 0x23b33333, 0x130f8f0f, 0x087f00ff, 0x04007fff};
    uint32_t word = 0;
    for (int i = 0; i < 6; ++i)
        if (linkId & (32u >> i))
            word ^= rows[i];
    const uint32_t scrambled = word ^ 0xc2e28e4fu;
    for (int i = 31; i >= 0; --i)
        out.appendBit((scrambled >> i) & 1);
    return word;
}

VdesTransmissionBits::Encoding VdesTransmissionBits::encodeData(int link, const BitVector& in, EncoderTrace *trace)
{
    if (trace)
        trace->clear();
    Encoding result;
    auto& out = result.coded;
    if (link >= 1 && link <= 3) {
        if (in.getSize() != 8u * getVdesPhyMode(link).informationBytes)
            throw cRuntimeError("Wrong information length for VDES Link ID %d", link);
        out = in;
        out.appendBit(false, 10);
    }
    else {
        for (const auto& code : codes)
            if (link == code.link) {
                const int length = code.k1 * code.k2;
                if (in.getSize() != static_cast<unsigned>(length * code.blocks))
                    throw cRuntimeError("Wrong information length for VDES Link ID %d", link);
                for (int block = 0; block < code.blocks; ++block)
                    encodeBlock(out, result.interleaved, in, block * length, length, code, trace);
                break;
            }
        if (!out.getSize())
            throw cRuntimeError("No turbo code for VDES Link ID %d", link);
        if (link == 19)
            out.appendBit(false, 8); // Table 8 channel fill after termination
    }
    return result;
}

VdesTransmissionBits::VdesTransmissionBits(const VdesPhyMode& mode, const std::vector<uint8_t>& frame, bool hasLinkPrefix) :
    VdesTransmissionBits(mode, frame, hasLinkPrefix, nullptr)
{
}

VdesTransmissionBits::VdesTransmissionBits(const VdesPhyMode& mode, const std::vector<uint8_t>& frame, bool hasLinkPrefix,
        EncoderTrace *trace) :
    VdesTransmissionBits(mode, unpack(mode, frame, hasLinkPrefix), trace)
{
}

VdesTransmissionBits::VdesTransmissionBits(const VdesPhyMode& mode, const BitVector& input, EncoderTrace *trace) :
    VdesTransmissionBits(mode, input, encodeData(mode.linkId, input, trace))
{
}

VdesTransmissionBits::VdesTransmissionBits(const VdesPhyMode& mode, const BitVector& input, const Encoding& result) :
    TransmissionBitModel(b(mode.linkId < 20 ? 86 : 0), bps(mode.linkId < 20 ? 2 * mode.symbolRate : 0),
        b(result.coded.getSize()), bps(mode.symbolRate * (mode.linkId == 19 ? 4 : mode.linkId >= 25 ? 1 : 2)),
        nullptr, nullptr, nullptr, nullptr),
    information(input), encoding(result)
{
    auto output = std::make_unique<BitVector>();
    if (mode.linkId < 20)
        appendHeader(*output, mode.linkId);
    // Figure 9, stage 1 at the high end. Reset once per packet, including
    // packets composed of several independently terminated turbo blocks.
    unsigned state = 0b100101010000000;
    for (unsigned i = 0; i < encoding.coded.getSize(); ++i) {
        const unsigned feedback = (state ^ (state >> 1)) & 1;
        output->appendBit(encoding.coded.getBit(i) ^ feedback);
        state = (state >> 1) | (feedback << 14);
    }
    bits = output.release();
}

} // namespace inet::physicallayer

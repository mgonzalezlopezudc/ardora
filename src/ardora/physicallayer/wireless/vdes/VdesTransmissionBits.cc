// SPDX-License-Identifier: LGPL-3.0-or-later

#include "ardora/physicallayer/wireless/vdes/VdesTransmissionBits.h"

#include <array>
#include <memory>
#include <string_view>

namespace inet::physicallayer {

namespace {

// M.2092-2 Tables 4–6. Each six-character data mask selects X,Y0,Y1
// then X',Y'0,Y'1. Each tail digit counts copies from the active encoder.
struct TurboCode
{
    int link;
    int blocks;
    int k1;
    std::array<int, 8> primes;
    std::string_view data;
    std::string_view tail;
};

constexpr auto half = "110000100010";
constexpr auto quarter = "111001110011";
constexpr auto threeQuarters = "101000100000100000100000100000100001";
constexpr auto tail6a = "110110100110110100";
constexpr auto tail8b = "101101100101101100";
constexpr TurboCode codes[] = {
    {4, 1, 4, {113, 31, 59, 163, 29, 181, 101, 11}, threeQuarters, "101101101101101100"},
    {5, 1, 2, {47, 17, 233, 127, 239, 139, 199, 163}, threeQuarters, tail8b},
    {6, 1, 2, {37, 101, 191, 149, 79, 131, 229, 31}, threeQuarters, tail8b},
    {7, 1, 4, {23, 31, 167, 223, 59, 113, 47, 211}, threeQuarters, tail8b},
    {11, 1, 2, {127, 191, 241, 5, 83, 109, 107, 179}, half, tail6a},
    {17, 1, 6, {211, 61, 227, 239, 181, 79, 73, 193}, half, tail6a},
    {19, 1, 16, {137, 101, 223, 41, 67, 131, 61, 47}, threeQuarters, "101101101101101101"},
    {20, 1, 2, {37, 83, 211, 61, 107, 101, 149, 167}, quarter, "111111111111111111"},
    {21, 1, 2, {139, 17, 241, 47, 109, 11, 29, 163}, "100000100000100000110010", "110100100110100100"},
    {25, 1, 12, {31, 37, 43, 47, 53, 59, 61, 67}, half, tail6a},
    {28, 4, 16, {31, 37, 43, 47, 53, 59, 61, 67}, quarter, "111111110111111110"},
    {32, 1, 2, {37, 79, 29, 139, 151, 97, 181, 157}, quarter, "211211210211211200"},
};

using Branch = VdesTransmissionBits::ConstituentClock::Branch;
using ConstituentTrace = VdesTransmissionBits::ConstituentTrace;

struct Constituent
{
    Branch branch;
    ConstituentTrace *trace;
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
        const std::array<bool, 3> output{x, y0, y1};
        if (trace)
            trace->push_back({branch, terminate, output, {d1, d2, d3}});
        return output;
    }
};

void encodeBlock(BitVector& out, BitVector& interleaved, const BitVector& in, int start, int length,
    const TurboCode& code, ConstituentTrace *trace)
{
    Constituent first{Branch::FIRST, trace}, second{Branch::SECOND, trace};
    const int k2 = length / code.k1;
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
    for (int period = 0; period < 6; ++period) {
        const auto tail = (period < 3 ? first : second).clock(false, true);
        for (int bit = 0; bit < 3; ++bit)
            out.appendBit(tail[bit], code.tail[3 * period + bit] - '0');
    }
}

void appendHeader(BitVector& out, uint8_t link)
{
    // Tables 1 and 7: Link 4 is ASM-SAT. Both 27-symbol sequences use 00/11 labels.
    const std::string_view training = link == 4 ? "010001010010010000000110011" : "1" "1111100110101" "0000011001010";
    for (char bit : training)
        out.appendBit(bit == '1', 2);
    const uint32_t word = VdesTransmissionBits::encodeLinkId(link) ^ 0xc2e28e4f;
    for (int i = 31; i >= 0; --i)
        out.appendBit((word >> i) & 1);
}

BitVector unpack(const VdesPhyMode& mode, const std::vector<uint8_t>& frame, bool hasLinkPrefix)
{
    if (frame.size() != size_t(mode.informationBytes + hasLinkPrefix))
        throw cRuntimeError("Unexpected VDES information block size");
    BitVector input;
    for (size_t byte = hasLinkPrefix; byte < frame.size(); ++byte)
        for (int bit = 7; bit >= 0; --bit)
            input.appendBit((frame[byte] >> bit) & 1);
    return input;
}

} // namespace

uint32_t VdesTransmissionBits::encodeLinkId(uint8_t linkId)
{
    // M.2092-2 Table 2, rows D0 through D5 in wire order.
    constexpr uint32_t rows[] = {0x82e9e996, 0x41d5d555, 0x23b33333, 0x130f8f0f, 0x087f00ff, 0x04007fff};
    uint32_t word = 0;
    for (int i = 0; i < 6; ++i)
        if (linkId & (32 >> i))
            word ^= rows[i];
    return word;
}

VdesTransmissionBits::Encoding VdesTransmissionBits::encodeData(int link, const BitVector& in, ConstituentTrace *trace)
{
    Encoding result;
    auto& out = result.coded;
    if (link <= 3) {
        out = in;
        out.appendBit(false, 10);
    }
    else {
        for (const auto& code : codes)
            if (link == code.link) {
                const int length = in.getSize() / code.blocks;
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
    ConstituentTrace *trace) :
    VdesTransmissionBits(mode, unpack(mode, frame, hasLinkPrefix), trace)
{
}

VdesTransmissionBits::VdesTransmissionBits(const VdesPhyMode& mode, const BitVector& input, ConstituentTrace *trace) :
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

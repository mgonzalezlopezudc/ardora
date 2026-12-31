// SPDX-License-Identifier: LGPL-3.0-or-later

#include "ardora/physicallayer/wireless/vdes/VdesTransmissionBits.h"

#include <array>
#include <memory>
#include <string_view>

namespace inet::physicallayer {

namespace {

using TurboCode = VdesTransmissionBits::TurboCode;

// M.2092-2 Table 4. Links 8–10 use the suggested defaults in note 1.
constexpr std::array<int, 8> commonPrimes{31, 37, 43, 47, 53, 59, 61, 67};
constexpr TurboCode codes[] = {
    {4, 1, 4, 238, {113, 31, 59, 163, 29, 181, 101, 11}, "8", "8a"},
    {5, 1, 2, 144, {47, 17, 233, 127, 239, 139, 199, 163}, "8", "8b"},
    {6, 1, 2, 336, {37, 101, 191, 149, 79, 131, 229, 31}, "8", "8b"},
    {7, 1, 4, 264, {23, 31, 167, 223, 59, 113, 47, 211}, "8", "8b"},
    {8, 1, 2, 96, commonPrimes, "6", "6"},
    {9, 1, 2, 224, commonPrimes, "6", "6"},
    {10, 1, 2, 352, commonPrimes, "6", "6"},
    {11, 1, 2, 216, {127, 191, 241, 5, 83, 109, 107, 179}, "6", "6a"},
    {12, 1, 2, 486, commonPrimes, "8", "8"},
    {13, 1, 2, 648, commonPrimes, "8", "8"},
    {14, 1, 2, 448, commonPrimes, "6", "6"},
    {15, 1, 4, 504, commonPrimes, "8", "8"},
    {16, 1, 4, 672, commonPrimes, "8", "8"},
    {17, 1, 6, 312, {211, 61, 227, 239, 181, 79, 73, 193}, "6", "6a"},
    {18, 1, 4, 1008, commonPrimes, "8", "8"},
    {19, 1, 16, 351, {137, 101, 223, 41, 67, 131, 61, 47}, "8", "8"},
    {20, 1, 2, 48, {37, 83, 211, 61, 107, 101, 149, 167}, "2", "2a"},
    {21, 1, 2, 368, {139, 17, 241, 47, 109, 11, 29, 163}, "7a", "7a"},
    {22, 1, 16, 195, {89, 47, 239, 17, 127, 59, 43, 31}, "7a", "7b"},
    {23, 1, 4, 1136, commonPrimes, "7b", "7b"},
    {24, 2, 4, 947, {127, 251, 227, 173, 139, 149, 101, 7}, "9", "9"},
    {25, 1, 12, 398, commonPrimes, "6", "6a"},
    {26, 7, 16, 341, {37, 41, 43, 47, 53, 59, 61, 67}, "2", "2a"},
    {27, 19, 16, 377, commonPrimes, "6", "6b"},
    {28, 4, 16, 330, commonPrimes, "2", "2b"},
    {29, 6, 16, 347, commonPrimes, "2", "2c"},
    {30, 13, 14, 380, commonPrimes, "2", "2c"},
    {31, 22, 16, 333, {31, 41, 43, 47, 53, 59, 61, 67}, "2", "2d"},
    {32, 1, 2, 156, {37, 79, 29, 139, 151, 97, 181, 157}, "2", "2e"},
    {33, 1, 8, 535, {59, 37, 157, 167, 239, 83, 163, 29}, "4", "4a"},
    {34, 2, 16, 260, {163, 157, 149, 137, 197, 47, 241, 251}, "4", ""},
};

struct Pattern {
    std::string_view id, mask;
};

// Table 5, six digits per clock in X,Y0,Y1,X',Y'0,Y'1 order.
constexpr Pattern dataPatterns[] = {
    {"2", "111001110011"},
    {"4", "110010"},
    {"6", "110000100010"},
    {"7a", "100000100000100000110010"},
    {"7b", "100000110000100000100010"},
    {"8", "101000100000100000100000100000100001"},
    {"9", "100000110000100010100000100000" "100000100000100000100000100000"},
};

// Table 6, one copy count per active output, three clocks per branch.
constexpr Pattern tailPatterns[] = {
    {"0", "311311311311311311"},
    {"1", "311311211211211311"},
    {"2", "211211211211211211"},
    {"2a", "111111111111111111"},
    {"2b", "111111110111111110"},
    {"2c", "110110110110110110"},
    {"2d", "110100100110100100"},
    {"2e", "211211210211211200"},
    {"3", "111211211211111111"},
    {"4", "210210210210210210"},
    {"4a", "210210200210210010"},
    {"5", "111111101111111101"},
    {"6", "110110110110110110"},
    {"6a", "110110100110110100"},
    {"6b", "110100100110100100"},
    {"7", "100101101100101100"},
    {"7a", "110100100110100100"},
    {"7b", "110110110110110110"},
    {"8", "101101101101101101"},
    {"8a", "101101101101101100"},
    {"8b", "101101100101101100"},
    {"9", "110100100110100100"},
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
    const TurboCode& code, std::string_view data, ConstituentTrace *trace)
{
    Constituent first{Branch::FIRST, trace}, second{Branch::SECOND, trace};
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
        const auto mask = data.substr((6 * s) % data.size(), 6);
        for (int bit = 0; bit < 6; ++bit)
            if (mask[bit] == '1')
                out.appendBit(bit < 3 ? upper[bit] : lower[bit - 3]);
    }
    VdesTransmissionBits::TailSymbols tail;
    for (int period = 0; period < 6; ++period)
        tail[period] = (period < 3 ? first : second).clock(false, true);
    if (!code.tailId.empty()) // Table 4 note 2 omits both Link 34 tails.
        VdesTransmissionBits::appendTurboTail(out, code.tailId, tail);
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

const VdesTransmissionBits::TurboCode& VdesTransmissionBits::getTurboCode(int link)
{
    for (const auto& code : codes)
        if (link == code.link)
            return code;
    throw cRuntimeError("No turbo code for VDES Link ID %d", link);
}

void VdesTransmissionBits::appendTurboTail(BitVector& out, std::string_view tailId, const TailSymbols& symbols)
{
    for (const auto& pattern : tailPatterns)
        if (pattern.id == tailId) {
            unsigned index = 0;
            for (const auto& clock : symbols)
                for (bool bit : clock)
                    out.appendBit(bit, pattern.mask[index++] - '0');
            return;
        }
    throw cRuntimeError("Unknown VDES turbo tail pattern");
}

VdesTransmissionBits::Encoding VdesTransmissionBits::encodeTurbo(int link, const BitVector& in, ConstituentTrace *trace)
{
    const auto& code = getTurboCode(link);
    const int length = code.k1 * code.k2;
    if (in.getSize() != unsigned(length * code.blocks))
        throw cRuntimeError("Unexpected VDES turbo input length for Link ID %d", link);
    for (const auto& pattern : dataPatterns)
        if (pattern.id == code.dataId) {
            Encoding result;
            for (int block = 0; block < code.blocks; ++block)
                encodeBlock(result.coded, result.interleaved, in, block * length, length, code, pattern.mask, trace);
            return result;
        }
    throw cRuntimeError("Unknown VDES turbo data pattern");
}

VdesTransmissionBits::Encoding VdesTransmissionBits::encodeData(int link, const BitVector& in, ConstituentTrace *trace)
{
    if (link <= 3) {
        Encoding result;
        result.coded = in;
        result.coded.appendBit(false, 10);
        return result;
    }
    getVdesPhyMode(link); // Table 4 alone does not define a supported burst.
    auto result = encodeTurbo(link, in, trace);
    if (link == 19)
        result.coded.appendBit(false, 8); // Table 8 channel fill after termination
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

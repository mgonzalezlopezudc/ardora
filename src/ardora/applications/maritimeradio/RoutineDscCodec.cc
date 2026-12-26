// SPDX-License-Identifier: LGPL-3.0-or-later

#include "ardora/applications/maritimeradio/RoutineDscCodec.h"

#include <functional>
#include <numeric>
#include <stdexcept>
#include <string>

namespace inet::maritimeradio {

// ITU-R M.493-16 Annex 1, Fig. A1-1b and Tables A1-4.9.1 and A1-5.
// The address and self ID each have a trailing installation digit of zero.
static void appendId(DscBytes& symbols, int mmsi)
{
    auto digits = std::to_string(mmsi) + '0';
    for (size_t i = 0; i < digits.size(); i += 2)
        symbols.push_back(10 * (digits[i] - '0') + digits[i + 1] - '0');
}

static bool valid(const RoutineCall& call)
{
    return call.source >= 100000000 && call.destination >= 100000000 && call.source <= 999999999 &&
           call.destination <= 999999999 && call.source != call.destination &&
           (call.channel == 8 || call.channel == 72) && (call.eos == BQ || (call.eos == RQ && call.able));
}

DscBytes encodeDsc(const RoutineCall& call)
{
    if (!valid(call))
        throw std::invalid_argument("Invalid routine DSC call");
    DscBytes info = {120};
    appendId(info, call.destination);
    info.push_back(100); // Routine.
    appendId(info, call.source);
    info.push_back(call.able ? 100 : 104); // RT or unable to comply.
    info.push_back(call.able ? 126 : 102); // No information or busy.
    for (int i = 0; i < 2; ++i)
        info.insert(info.end(), {90, 0, static_cast<uint8_t>(call.channel)});
    info.push_back(call.eos);
    info.push_back(std::accumulate(info.begin(), info.end(), 0, std::bit_xor<int>()));
    info.insert(info.begin(), 120); // Repeated format excluded from the ECC.

    DscBytes bytes(SEQUENCE_BITS / 8, 0);
    size_t cursor = 0;
    auto put = [&](int bit) {
        bytes.at(cursor / 8) |= bit << (7 - cursor % 8);
        ++cursor;
    };
    auto character = [&](int symbol) {
        int zeros = 7;
        for (int i = 0; i < 7; ++i) {
            int bit = (symbol >> i) & 1;
            zeros -= bit;
            put(bit);
        }
        for (int i = 2; i >= 0; --i)
            put((zeros >> i) & 1);
    };
    for (int i = 0; i < 20; ++i)
        put(i % 2);
    // Six DX phasing symbols, eight RX phasing symbols, then RX trails DX by
    // five characters. Two extra EOS symbols fill the final DX positions.
    for (int i = 0; i < 31; ++i) {
        character(i < 6 ? 125 : i < 29 ? info[i - 6] : call.eos);
        character(i < 8 ? 111 - i : info[i - 8]);
    }
    return bytes;
}

// Accept a clean call within the supported profile. Re-encoding checks the
// zero counts, repeated symbols, ECC, spare digits and paired channel fields.
std::optional<RoutineCall> decodeDsc(const DscBytes& data)
{
    if (data.size() != SEQUENCE_BITS / 8)
        return {};
    auto symbol = [&](int dx) {
        int value = 0;
        for (int i = 0; i < 7; ++i) {
            int bit = 20 + 10 * (12 + 2 * dx) + i;
            value |= ((data[bit / 8] >> (7 - bit % 8)) & 1) << i;
        }
        return value;
    };
    auto identity = [&](int first) {
        int64_t value = 0;
        for (int i = first; i < first + 5; ++i) {
            int pair = symbol(i);
            if (pair > 99)
                return 0;
            value = value * 100 + pair;
        }
        return static_cast<int>(value / 10);
    };
    RoutineCall call{identity(8), identity(2), symbol(17), symbol(21), symbol(13) == 100};
    if (!valid(call))
        return {};
    auto expected = encodeDsc(call);
    // M.493-16 Annex 1 §3.4 allows either phase of the alternating
    // 20-bit dot pattern. The low nibble of byte 2 begins the phasing symbols.
    if (data.front() & 0x80) {
        expected[0] ^= 0xff;
        expected[1] ^= 0xff;
        expected[2] ^= 0xf0;
    }
    if (expected != data)
        return {};
    return call;
}

} // namespace inet::maritimeradio

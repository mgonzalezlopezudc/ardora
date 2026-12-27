// SPDX-License-Identifier: LGPL-3.0-or-later

#ifndef __INET_MARINENUMERICREADING_H
#define __INET_MARINENUMERICREADING_H

#include <cmath>
#include <cstring>
#include <limits>
#include <optional>

#include "inet/common/packet/chunk/BytesChunk.h"

namespace inet {

/**
 * @ingroup maritime_observations
 *
 * Encodes a sample sequence and a finite reading in 18 bytes. The format uses big-endian
 * integers and binary64 with a single representation for zero.
 */
class MarineNumericReading
{
  public:
    static constexpr uint8_t CELSIUS = 1;
    static constexpr uint8_t OXYGEN_MG_PER_L = 2;
    static constexpr uint8_t SALINITY_G_PER_KG = 3;
    static constexpr uint8_t CHLOROPHYLL_UG_PER_L = 4;
    static constexpr int BYTES = 18;

    static uint8_t unitCode(const std::string& name)
    {
        if (name == "degC")
            return CELSIUS;
        if (name == "oxygenMgL")
            return OXYGEN_MG_PER_L;
        if (name == "salinityGkg")
            return SALINITY_G_PER_KG;
        if (name == "chlorophyllUgL")
            return CHLOROPHYLL_UG_PER_L;
        throw cRuntimeError("Unsupported numeric observation unit '%s'", name.c_str());
    }

    /**
     * Encode a finite measurement with its sample sequence, normalizing negative
     * zero.
     */
    static Ptr<const BytesChunk> encode(uint64_t sampleSequence, double value, uint8_t unit = CELSIUS)
    {
        static_assert(sizeof(double) == sizeof(uint64_t) && std::numeric_limits<double>::is_iec559);
        if (!std::isfinite(value) || unit < CELSIUS || unit > CHLOROPHYLL_UG_PER_L)
            throw cRuntimeError("Expected a finite reading with a supported numeric unit");
        if (value == 0)
            value = 0; // Canonical positive zero.
        uint64_t bits;
        std::memcpy(&bits, &value, sizeof(bits));
        std::vector<uint8_t> bytes(BYTES);
        bytes[0] = 1; // Version.
        bytes[1] = unit;
        for (int i = 0; i < 8; ++i) {
            int shift = (7 - i) * 8;
            bytes[2 + i] = sampleSequence >> shift;
            bytes[10 + i] = bits >> shift;
        }
        return makeShared<BytesChunk>(bytes);
    }

    /** Require the exact version, unit and length and a canonical finite value. */
    static std::optional<double> decodeValue(const uint8_t *bytes, size_t length, uint8_t unit = CELSIUS)
    {
        if (!bytes || length != BYTES || bytes[0] != 1 || bytes[1] != unit || unit < CELSIUS || unit > CHLOROPHYLL_UG_PER_L)
            return std::nullopt;
        uint64_t bits = 0;
        for (int i = 10; i < BYTES; ++i)
            bits = (bits << 8) | bytes[i];
        // All-ones exponent represents a NaN or infinity.
        if (((bits >> 52) & 0x7ff) == 0x7ff || bits == UINT64_C(0x8000000000000000))
            return std::nullopt;
        double value;
        std::memcpy(&value, &bits, sizeof(value));
        return value;
    }

    static bool isValid(const uint8_t *bytes, size_t length, uint8_t unit = CELSIUS)
    {
        return decodeValue(bytes, length, unit).has_value();
    }
};

} // namespace inet

#endif

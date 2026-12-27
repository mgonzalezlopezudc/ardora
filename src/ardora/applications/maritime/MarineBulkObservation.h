// SPDX-License-Identifier: LGPL-3.0-or-later

#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

namespace inet::marinebulk {

constexpr int HEADER_BYTES = 24;
constexpr int SEGMENT_BYTES = 170;
constexpr int MAX_OBJECT_BYTES = 65536;
constexpr int MAX_ACTIVE = 4;
constexpr int MAX_IDENTITIES = 16;
constexpr uint32_t VERSION = 0x01000000;

inline size_t numberOfSegments(size_t size)
{
    return (size + SEGMENT_BYTES - 1) / SEGMENT_BYTES;
}

inline void appendUnsigned(std::vector<uint8_t>& bytes, uint64_t value, int width)
{
    for (int i = width - 1; i >= 0; i--)
        bytes.push_back(static_cast<uint8_t>(value >> (i * 8)));
}

inline uint64_t readUnsigned(const std::vector<uint8_t>& bytes, size_t offset, size_t width)
{
    uint64_t value = 0;
    for (size_t i = 0; i < width; i++)
        value = (value << 8) | bytes[offset + i];
    return value;
}

} // namespace inet::marinebulk

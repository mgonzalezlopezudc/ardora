// SPDX-License-Identifier: LGPL-3.0-or-later
#pragma once

#include <cstdint>
#include <vector>

namespace inet::vdes::test {

// A2-1.2.5 checksum, independently computed on the complete padded block.
inline std::vector<uint8_t> paddedBlock(std::vector<uint8_t> bytes, std::size_t size)
{
    bytes.resize(size - 4, 0x23);
    uint32_t crc = 0xffffffff;
    for (auto byte : bytes) {
        crc ^= uint32_t(byte) << 24;
        for (int bit = 0; bit < 8; ++bit)
            crc = (crc << 1) ^ (crc & 0x80000000 ? 0x04c11db7 : 0);
    }
    for (int shift = 24; shift >= 0; shift -= 8)
        bytes.push_back(crc >> shift);
    return bytes;
}

} // namespace inet::vdes::test

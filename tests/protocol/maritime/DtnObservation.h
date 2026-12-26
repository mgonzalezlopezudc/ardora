// SPDX-License-Identifier: LGPL-3.0-or-later
#pragma once

#include <cstdint>
#include <vector>

// Source 42, sequence zero, sampled at 1 s, 11 UTF-8 bytes.
inline const std::vector<uint8_t> temperatureObservation = {
    1, 0, 0, 0, 42,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0x3b, 0x9a, 0xca, 0,
    0, 11,
    't', 'e', 'm', 'p', 'e', 'r', 'a', 't', 'u', 'r', 'e'
};

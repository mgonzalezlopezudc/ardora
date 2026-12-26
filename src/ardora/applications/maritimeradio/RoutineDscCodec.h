// SPDX-License-Identifier: LGPL-3.0-or-later

#ifndef __ARDORA_ROUTINEDSCCODEC_H
#define __ARDORA_ROUTINEDSCCODEC_H

#include <cstdint>
#include <optional>
#include <vector>

namespace inet::maritimeradio {

using DscBytes = std::vector<uint8_t>;
constexpr int RQ = 117;
constexpr int BQ = 122;
constexpr int SEQUENCE_BITS = 640;

struct RoutineCall
{
    int source;
    int destination;
    int channel;
    int eos;
    bool able;
};

DscBytes encodeDsc(const RoutineCall& call);
std::optional<RoutineCall> decodeDsc(const DscBytes& data);

} // namespace inet::maritimeradio
#endif

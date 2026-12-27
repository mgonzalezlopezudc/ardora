// SPDX-License-Identifier: LGPL-3.0-or-later
#ifndef __ARDORA_OCEANCONTROL_H
#define __ARDORA_OCEANCONTROL_H

#include "inet/common/packet/Packet.h"
#include "inet/common/packet/chunk/BytesChunk.h"

namespace inet::ocean {

// Local experiment, version 1. Operation, transaction ID and interval (ms).
enum Operation : uint8_t { READ = 1, WRITE, ALERT, STATUS, ACCEPTED, REFUSED, NOTIFY, WRITE_STATUS };

struct Control {
    Operation op = REFUSED;
    uint32_t id = 0;
    uint32_t value = 0;
    static constexpr int SIZE = 12;

    bool matches(const Control& reply) const
    {
        if (!id || id != reply.id || op == ALERT)
            return false;
        if (reply.op == REFUSED)
            return reply.value == 0;
        if (op == READ)
            return value == 0 && reply.op == STATUS && reply.value != 0;
        return op == WRITE && value > 0 && value <= 3600000 && value == reply.value &&
               (reply.op == ACCEPTED || reply.op == NOTIFY);
    }

    Packet *packet() const
    {
        std::vector<uint8_t> bytes{'O', 'C', 1, op};
        for (auto number : {id, value})
            for (int shift = 24; shift >= 0; shift -= 8)
                bytes.push_back(static_cast<uint8_t>(number >> shift));
        return new Packet("ocean-control", makeShared<BytesChunk>(std::move(bytes)));
    }

    static Control read(const Packet *packet)
    {
        if (packet->hasBitError() || packet->getDataLength() != B(SIZE))
            return {};
        auto data = packet->peekDataAsBytes();
        const auto& bytes = data->getBytes();
        if (bytes[0] != 'O' || bytes[1] != 'C' || bytes[2] != 1)
            return {};
        Control result;
        result.op = static_cast<Operation>(bytes[3]);
        for (int i = 0; i < 4; i++) {
            result.id = (result.id << 8) | bytes[i + 4];
            result.value = (result.value << 8) | bytes[i + 8];
        }
        return result;
    }
};

} // namespace inet::ocean

#endif

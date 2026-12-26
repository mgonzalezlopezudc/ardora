// SPDX-License-Identifier: LGPL-3.0-or-later
#ifndef __ARDORA_LTPSEGMENT_H
#define __ARDORA_LTPSEGMENT_H

#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

namespace inet::dtn::ltp {

using Bytes = std::vector<uint8_t>;

// RFC 5326 §§3.1.2 and 3.2. This bounded profile uses synchronous
// reports with lower bound zero. Every report fits in one datagram.
enum Type : uint8_t {
    DATA = 0, CHECKPOINT = 1, CHECKPOINT_END = 3, REPORT = 8, REPORT_ACK = 9,
    CANCEL_SENDER = 12, ACK_SENDER = 13, CANCEL_RECEIVER = 14, ACK_RECEIVER = 15
};

constexpr uint32_t MAX_BLOCK = 65535;
constexpr uint32_t MAX_DATA = 1400;
constexpr uint32_t MAX_CLAIMS = 128;

struct Range {
    uint32_t begin, end; // half-open octet interval within a block
};

struct Segment {
    Type type;
    uint32_t session;
    uint32_t checkpoint = 0, report = 0;
    uint32_t offset = 0, upper = 0;
    Bytes data;
    std::vector<Range> claims;
    uint8_t reason = 0;

    static void append(Bytes& wire, uint32_t value)
    {
        int shift = 0;
        while ((value >> shift) >= 128)
            shift += 7;
        for (; shift >= 0; shift -= 7)
            wire.push_back(((value >> shift) & 127) | (shift ? 128 : 0));
    }

    Bytes encode(uint32_t engine) const
    {
        Bytes wire{type};
        append(wire, engine);
        append(wire, session);
        wire.push_back(0); // No extensions.
        if (type <= CHECKPOINT_END) {
            append(wire, 1); // Bundle Protocol client service
            append(wire, offset);
            append(wire, data.size());
            if (type != DATA) {
                append(wire, checkpoint);
                append(wire, report);
            }
            wire.insert(wire.end(), data.begin(), data.end());
        }
        else if (type == REPORT) {
            for (auto number : {report, checkpoint, upper, 0u, uint32_t(claims.size())})
                append(wire, number);
            for (const auto& range : claims) {
                append(wire, range.begin);
                append(wire, range.end - range.begin);
            }
        }
        else if (type == REPORT_ACK)
            append(wire, report);
        else if (type == CANCEL_SENDER || type == CANCEL_RECEIVER)
            wire.push_back(reason);
        return wire;
    }

    static std::optional<Segment> decode(const Bytes& wire, uint32_t engine)
    {
        if (wire.size() < 4)
            return {};
        size_t cursor = 1;
        bool valid = true;
        auto number = [&]() -> uint32_t {
            uint32_t value = 0;
            for (int i = 0; i < 5 && cursor < wire.size(); ++i) {
                uint8_t octet = wire[cursor++];
                if ((i == 0 && octet == 128) || value > (UINT32_MAX >> 7))
                    break;
                value = (value << 7) | (octet & 127);
                if (!(octet & 128))
                    return value;
            }
            valid = false;
            return 0;
        };
        if (number() != engine)
            return {};
        Segment s{Type(wire[0]), number()};
        if (!s.session || cursor >= wire.size() || wire[cursor++] != 0)
            return {};
        switch (s.type) {
            case DATA:
            case CHECKPOINT:
            case CHECKPOINT_END: {
                if (number() != 1)
                    return {};
                s.offset = number();
                auto length = number();
                if (s.type != DATA) {
                    s.checkpoint = number();
                    s.report = number();
                    if (!s.checkpoint || (s.type == CHECKPOINT_END) != (s.report == 0))
                        return {};
                }
                if (!length || length > MAX_DATA || s.offset > MAX_BLOCK - length || length != wire.size() - cursor)
                    return {};
                s.upper = s.offset + length;
                s.data.assign(wire.begin() + cursor, wire.end());
                cursor += length;
                break;
            }
            case REPORT: {
                s.report = number();
                s.checkpoint = number();
                s.upper = number();
                if (!s.report || !s.checkpoint || !s.upper || s.upper > MAX_BLOCK || number() != 0)
                    return {};
                auto count = number();
                if (!count || count > MAX_CLAIMS)
                    return {};
                for (uint32_t i = 0; i < count; ++i) {
                    auto start = number();
                    auto length = number();
                    if (!length || start >= s.upper || length > s.upper - start ||
                        (i && start <= s.claims.back().end))
                        return {};
                    s.claims.push_back({start, start + length});
                }
                break;
            }
            case REPORT_ACK:
                s.report = number();
                if (!s.report)
                    return {};
                break;
            case CANCEL_SENDER:
            case CANCEL_RECEIVER:
                if (cursor >= wire.size() || wire[cursor] > 5)
                    return {};
                s.reason = wire[cursor++];
                break;
            case ACK_SENDER:
            case ACK_RECEIVER:
                break;
            default:
                return {};
        }
        if (!valid || cursor != wire.size())
            return {};
        return s;
    }
};

} // namespace inet::dtn::ltp

#endif

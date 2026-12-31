// SPDX-License-Identifier: LGPL-3.0-or-later
#pragma once

#include <algorithm>
#include <cstdint>
#include <limits>
#include <map>
#include <stdexcept>
#include <tuple>
#include <vector>

namespace inet::survey
{
using Bytes = std::vector<uint8_t>;
using Identity = std::tuple<uint32_t, uint32_t, uint32_t>;

inline void put(Bytes &out, uint64_t value, int width = 4)
{
    while (width--)
        out.push_back(value >> (8 * width));
}

inline uint64_t get(const Bytes &in, size_t offset, size_t width = 4)
{
    if (offset > in.size() || width > in.size() - offset || width > 8)
        throw std::invalid_argument("Truncated observation");
    uint64_t value = 0;
    while (width--)
        value = (value << 8) | in[offset++];
    return value;
}

// v2 stores a raw acquisition time and identifies the immutable mapping
// from that clock to reference time. Transaction IDs belong to the envelope.
struct Reading {
    static constexpr size_t wireSize = 36;
    uint32_t source, epoch, sequence;
    uint64_t stampNs;
    int32_t milliC;
    uint32_t domain = 1, mapping = 1;
    bool valid = true;
    Identity key() const { return {source, epoch, sequence}; }

    void validate() const
    {
        if (!source || !epoch || !sequence || !domain || !mapping || milliC < -273150 || milliC > 1000000)
            throw std::invalid_argument("Invalid observation fields");
    }

    Bytes encode() const
    {
        validate();
        Bytes bytes{2, 1, 1, uint8_t(valid)}; // version, temperature, millidegrees Celsius, valid
        put(bytes, source);
        put(bytes, epoch);
        put(bytes, sequence);
        put(bytes, stampNs, 8);
        put(bytes, uint32_t(milliC));
        put(bytes, domain);
        put(bytes, mapping);
        return bytes;
    }

    static Reading decode(const Bytes &bytes)
    {
        if (bytes.size() != wireSize)
            throw std::invalid_argument("Bad temperature observation");
        return decodeAt(bytes, 0);
    }

    static Reading decodeAt(const Bytes &bytes, size_t offset)
    {
        if (offset > bytes.size() || bytes.size() - offset < wireSize || bytes[offset] != 2 ||
            bytes[offset + 1] != 1 || bytes[offset + 2] != 1 || bytes[offset + 3] > 1)
            throw std::invalid_argument("Bad temperature observation");
        int64_t value = get(bytes, offset + 24);
        if (value >= (1LL << 31))
            value -= (1LL << 32);
        Reading r{uint32_t(get(bytes, offset + 4)), uint32_t(get(bytes, offset + 8)),
                  uint32_t(get(bytes, offset + 12)), get(bytes, offset + 16, 8), int32_t(value),
                  uint32_t(get(bytes, offset + 28)), uint32_t(get(bytes, offset + 32)), bool(bytes[offset + 3])};
        r.validate();
        return r;
    }
};

struct Source {
    uint32_t epoch = 1, sequence = 0;
    void restart()
    {
        if (epoch == UINT32_MAX)
            throw std::overflow_error("Observation epochs exhausted");
        epoch++;
        sequence = 0;
    }
    Reading acquire(uint32_t id, uint64_t stamp, int32_t value)
    {
        if (sequence == UINT32_MAX)
            restart();
        return {id, epoch, ++sequence, stamp, value};
    }
};

struct ClockMap {
    struct Mapping {
        int64_t offsetNs;
        uint64_t uncertaintyNs, validUntilNs;
    };
    std::map<std::pair<uint32_t, uint32_t>, Mapping> entries;
    int64_t convert(const Reading &r, uint64_t now, uint64_t maxError) const
    {
        auto it = entries.find({r.domain, r.mapping});
        if (!r.valid || it == entries.end() || it->second.uncertaintyNs > maxError || now >= it->second.validUntilNs)
            return -1;
        auto stamp = __int128(r.stampNs) + it->second.offsetNs;
        return stamp < 0 || stamp > now || stamp > INT64_MAX ? -1 : int64_t(stamp);
    }
};

enum class Receipt { New, Duplicate, Conflict };
struct Ledger {
    std::map<Identity, Bytes> accepted;
    Receipt receive(const Bytes &bytes)
    {
        auto [it, inserted] = accepted.emplace(Reading::decode(bytes).key(), bytes);
        return inserted ? Receipt::New : it->second == bytes ? Receipt::Duplicate : Receipt::Conflict;
    }
};

struct Transaction {
    Identity id;
    uint64_t attempt;
    bool matches(const Transaction &other) const { return id == other.id && attempt == other.attempt; }
};

inline Bytes batch(const std::vector<Reading> &records)
{
    if (records.empty() || records.size() > 255)
        throw std::invalid_argument("Invalid observation count");
    Bytes out{2, uint8_t(records.size())};
    for (auto &r : records) {
        auto b = r.encode();
        out.insert(out.end(), b.begin(), b.end());
    }
    return out;
}

inline std::vector<Reading> unpack(const Bytes &bytes)
{
    if (bytes.size() < 2 || bytes[0] != 2 || !bytes[1] || bytes.size() != 2 + Reading::wireSize * bytes[1])
        throw std::invalid_argument("Invalid observation batch");
    std::vector<Reading> result;
    result.reserve(bytes[1]);
    for (size_t offset = 2; offset < bytes.size(); offset += Reading::wireSize)
        result.push_back(Reading::decodeAt(bytes, offset));
    return result;
}

// One outstanding batch per collector. Never reuse a transfer number
// even when retrying the same bytes or starting the next batch on a visit.
struct Offload {
    uint64_t serial = 0;
    Bytes pending;

    Bytes start(const Bytes &records)
    {
        if (serial == UINT64_MAX || records.empty())
            throw std::invalid_argument("Invalid offload transaction");
        pending = records;
        Bytes token;
        put(token, ++serial, 8);
        return token;
    }

    Bytes confirm(const Bytes &reply)
    {
        if (reply.size() != 8 || get(reply, 0, 8) != serial)
            return {};
        Bytes confirmed;
        confirmed.swap(pending);
        return confirmed;
    }
};

struct Assembly {
    Transaction transaction;
    size_t size;
    std::map<size_t, Bytes> parts;
    Bytes add(const Transaction &tx, size_t index, const Bytes &part)
    {
        if (!transaction.matches(tx) || index >= size || part.empty() || !size || size > 255)
            throw std::invalid_argument("Invalid fragment");
        if (parts.emplace(index, part).first->second != part)
            throw std::invalid_argument("Conflicting fragment");
        Bytes result;
        if (parts.size() == size)
            for (auto &p : parts)
                result.insert(result.end(), p.second.begin(), p.second.end());
        return result;
    }
};
} // namespace inet::survey

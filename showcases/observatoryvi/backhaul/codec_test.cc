// SPDX-License-Identifier: LGPL-3.0-or-later
#include "ardora/applications/dtn/BundleEncoding.h"
#include <cassert>
#include <cstdint>
#include <iostream>
#include <string>
#include <vector>

int main() {
    using namespace inet::dtn;
    // Check an independently recorded codec fixture, not just self-round-trip.
    const std::string hex = "9f8907040282016a2f2f73696e6b2f6170708201692f2f73656e736f722f820100821903e8001907d044c1dee542860101000241aa446c831d64ff";
    std::vector<std::uint8_t> golden;
    for (std::size_t i = 0; i < hex.size(); i += 2)
        golden.push_back(static_cast<std::uint8_t>(std::stoul(hex.substr(i, 2), nullptr, 16)));
    const BundlePrimaryBlock fixture{"dtn://sink/app", "dtn://sensor/", 1000, 0, 2000};
    assert(BundleEncoding::encode(fixture, {0xaa}) == golden);
    assert(BundleEncoding::decode(golden, 1000).status == BundleDecodeStatus::ACCEPTED);
    // Nonzero DTN epoch time avoids the separate Bundle Age requirement.
    constexpr std::uint64_t slotMs = 1200000;
    const BundlePrimaryBlock primary{"dtn://shore/app", "dtn://site17/", slotMs, 17, 9 * slotMs};
    std::vector<std::uint8_t> payload(32, 0);
    payload[0] = 17; payload[1] = 1; // site and hot, illustrative application payload
    const auto wire = BundleEncoding::encode(primary, payload);
    const auto decoded = BundleEncoding::decode(wire, primary.creationMs + 8 * slotMs);
    assert(decoded.status == BundleDecodeStatus::ACCEPTED);
    assert(decoded.primary.source == primary.source && decoded.primary.destination == primary.destination);
    assert(decoded.primary.creationMs == primary.creationMs && decoded.primary.sequence == 17);
    assert(decoded.primary.lifetimeMs == 9 * slotMs && decoded.payloadLength == payload.size());
    assert(std::vector<std::uint8_t>(wire.begin() + decoded.payloadOffset,
                                     wire.begin() + decoded.payloadOffset + decoded.payloadLength) == payload);
    assert(BundleEncoding::decode(wire, primary.creationMs + 9 * slotMs + 1).status == BundleDecodeStatus::EXPIRED);
    auto damaged = wire;
    damaged[decoded.payloadOffset] ^= 1;
    assert(BundleEncoding::decode(damaged, primary.creationMs).status == BundleDecodeStatus::BAD_CRC);
    std::cout << "real BPv7 codec round trip passed: " << wire.size() << " bytes\n";
}

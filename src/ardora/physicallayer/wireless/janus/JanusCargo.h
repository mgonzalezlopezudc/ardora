// SPDX-License-Identifier: LGPL-3.0-or-later

#ifndef __ARDORA_JANUSCARGO_H
#define __ARDORA_JANUSCARGO_H

#include "ardora/linklayer/janus/JanusHeaderSerializer.h"

namespace inet::janus {

// The on-air representation carries one tone-bin index per chip.
extern INET_API const Protocol janusToneProtocol;

/** Validate a version 4, unencrypted, 8-bit Generic Text Chat frame (Annex D, 011-02). */
INET_API Ptr<const JanusHeader> validateJanusChat(const Packet& packet, simtime_t baselineDuration);

/** Encode the preamble, baseline and independent cargo block as contiguous frequency slots. */
INET_API std::vector<uint8_t> encodeJanusTones(const std::vector<uint8_t>& frame);

/** Recover the two codewords on a packet declared successful by the acoustic receiver.
 * Reject inconsistent tone pairs or parity. No additional error correction is assumed.
 */
INET_API std::vector<uint8_t> recoverJanusFrame(const std::vector<uint8_t>& tones);

} // namespace inet::janus

#endif

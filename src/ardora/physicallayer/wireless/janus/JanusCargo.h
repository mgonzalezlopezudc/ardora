// SPDX-License-Identifier: LGPL-3.0-or-later

#ifndef __ARDORA_JANUSCARGO_H
#define __ARDORA_JANUSCARGO_H

#include <memory>

#include "ardora/linklayer/janus/JanusHeaderSerializer.h"

namespace inet::janus {

// The on-air representation carries one tone-bin index per chip.
extern INET_API const Protocol janusToneProtocol;

/** Construct an addressed Table XXIX frame, including padding and the first sufficient reservation. */
INET_API std::unique_ptr<Packet> makeJanusChat(const std::string& text, uint8_t station, uint8_t destination, bool mobile, simtime_t baselineDuration, int version = janusPacketVersion);

/** Validate an unencrypted, 8-bit Generic Text Chat frame (Annex D, 011-02). */
INET_API Ptr<const JanusHeader> validateJanusChat(const Packet& packet, simtime_t baselineDuration, bool acceptLegacy = false);

/** Decode one interleaved codeword from signed tone-energy differences (one minus zero). */
INET_API std::vector<uint8_t> decodeJanusSoftBlock(const std::vector<double>& metrics);

// Known to the receiver before demodulation.
INET_API int janusTonePair(int chip);
INET_API int janusPreambleBin(int chip);

/** Encode the preamble, baseline and independent cargo block as contiguous frequency slots. */
INET_API std::vector<uint8_t> encodeJanusTones(const std::vector<uint8_t>& frame);

/** Recover the two codewords on a packet declared successful by the acoustic receiver.
 * Reject inconsistent tone pairs or parity. No additional error correction is assumed.
 */
INET_API std::vector<uint8_t> recoverJanusFrame(const std::vector<uint8_t>& tones);

/** Maximum-likelihood hard-decision decode. Tone 255 denotes an erasure.
 * Returns an empty vector for invalid input or a non-unique best codeword.
 */
INET_API std::vector<uint8_t> correctJanusFrame(const std::vector<uint8_t>& tones);

} // namespace inet::janus

#endif

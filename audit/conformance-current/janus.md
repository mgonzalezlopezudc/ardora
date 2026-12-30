# JANUS timing and cargo evidence

The [follow-up qualification at ea273063](../janus/README.md) reviews 29 fixtures, compares the symbol codecs in both directions and measures three receivers on matched inputs. It records the framing adaptations needed for the public version 3 toolkit.

The findings below describe the audited build. The [subsequent symbol and receiver checks](../../doc/project/evidence/model/janus/coverage.md#physical-layer-exclusion-f16) add ordinary baseline symbols, optional per-chip reception and decoder wake-up. They leave the historical counts unchanged.

**J08a measures time.** On Band A each chip lasts 6.25 ms. The
[wake-tone test](../../tests/protocol/janus/JanusWakeTones.test) checks
the actual start and end of both transmission parts. The 32-chip preamble
ends at 200 ms, when the 144-chip data part starts. Data ends at 1.1 s.
Those boundaries also hold without the optional wake-up prefix.

**J08b concerns symbol values.** Exchanging two unequal encoded bits would
leave all three times unchanged. In that earlier build, ordinary baseline packets carried logical
bytes and provided no evidence for that comparison.

## J09 and the optional Generic Text Chat profile

Set `*.node.mac.enableChatCargo = true` on both Band A endpoints and allow
the medium cache to retain the longest transmission in the experiment.
The maximum supported frame lasts 49.2 s. Submit a packet tagged JANUS
with a version 4 baseline followed by unencrypted 8-bit text and its CRC.
This selects ANEP-87 Edition A Version 2 Annex D, Table XXIX, class 11,
application 2. The option defaults to false. It does not change ordinary
baseline packets or the private three-packet wake exchange.

The [radio test](../../tests/protocol/janus/JanusChatCargo.test) sends
“OK”. Its two text bytes and two CRC bytes need 80 chips, including
the eight leading zero bits and rate-1/2 coding. A 480 ms reservation
is too short. A 640 ms reservation covers the 500 ms cargo and leaves
140 ms of silence. The test compares all 256 ordered tone indices
against a fixed vector and requires the original bytes at the peer
after 100 ms of propagation. The vector uses separate interleaver
depths of 13 and 11. The first cargo chip uses hop 176, counting from
zero. Both parts occupy one continuous transmission. Disabling the
option prevents the same frame from going on air.

The [coding test](../../tests/unit/JanusChatCoding_1.test) checks the
generator example in §2.1.3, the four length ranges through 480 bytes,
the hopping period and rejection of altered tones. Table XXIX gives
the cargo CRC polynomial. This profile uses a zero initial register,
MSB first, no final XOR and high byte first. These choices need
interoperability checks before use with another implementation.

The receiver recovers the logical bytes from the transmitted bins and
checks the code and CRC. The medium still computes whole-packet success
over the band. There is no per-tone interference calculation, soft
decoding, error correction or modem waveform claim. Evidence for
§§2.1.3, 2.1.4 and 2.1.6 here is specific to the optional chat profile.

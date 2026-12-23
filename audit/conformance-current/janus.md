# JANUS symbol coverage decision

Keep the existing packet profile for timing and channel-access work.
Do not add an encoded-symbol trace to that profile. A trace would only
demonstrate how its own encoder works unless the transmitted sequence
also determined what the receiver could recover.

## What the simulation observes

The [transmitter](../../src/ardora/physicallayer/wireless/janus/JanusTransmitter.cc)
checks the 64-bit packet, protocol tag and decoded version. It constructs
a baseline transmission with a preamble interval, data interval and
analog model. The [profile](../../src/ardora/physicallayer/wireless/janus/JanusPhyProfile.h)
uses 32 and 144 chip durations, respectively. The
[wake-tone fixture](../../tests/protocol/janus/JanusWakeTones.test)
compares both intervals and their common boundary. The
[selected receiver model](../../doc/project/evidence/protocol/janus/standards.md#physical-layer-profile-boundary)
uses a signal threshold or whole-packet error probability.

For example, exchanging two unequal encoded bits would leave the
144-chip duration unchanged. A timing test has no way to detect that
exchange. The independently timed wake tones also cannot tell us the
order of the data symbols.

| ANEP-87 Edition A Version 2 | Evidence available | Decision |
|---|---|---|
| §2.1.3, J03 | No encoded bit stream | Keep outside the packet profile |
| §2.1.4, J04 | No observable permutation | Keep outside the packet profile |
| §2.1.6, J07 | No data-chip hopping trace | Keep outside the packet profile |
| §2.1.10, J08 | Preamble and data timing, including contiguity | Retain partial coverage |

## When a separate waveform profile would be useful

Revisit the decision if a study needs frequency-selective interference,
interoperability with a modem or receiver behavior under symbol errors.
That model should expose the actual transmitted sequence and the
receiver's recovered bits. Keep the existing packet model selectable so
that protocol studies retain their current cost and assumptions.

1. Choose an asymmetric 64-bit baseline with an independently checked
   CRC. Confirm the generator orientation with the example in §2.1.3.
2. Compare all 144 coded bits against a reference independent of the
   transmitter. Account for the eight initial zero bits. Check the
   baseline interleaver against input index `(13 * i) % 144` for every
   output index under §2.1.4.
3. Compare each selected tone and start time with §2.1.6, then recover
   the original baseline through the receiving path.
4. Swap two different symbols without changing airtime. The symbol
   comparison must fail. Check the receiver separately because error
   correction may still recover the original packet.

These are acceptance criteria for a future model. The current replay
establishes no waveform-level result.

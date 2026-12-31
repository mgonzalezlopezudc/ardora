# JANUS version 4 baseline encoder

For the frame `42 01 02 00 00 00 00 11`, all 176 transmitted frequency
bins matched the independently calculated sequence in both builds.
The [chip reception fixture](../../../../../tests/protocol/janus/JanusChipReception.test)
uses this same frame across its 13 scenarios. They exercise different
bands, timing and interference conditions with one encoder input.

## What the comparison establishes

The [source decisions](../../standard/nato/anep-87-a-v2/requirements/janus-baseline.csv)
refer to ANEP-87 Edition A Version 2. The [transmitter](../../../../../src/ardora/physicallayer/wireless/janus/JanusTransmitter.cc)
passes the serialized frame to [encodeJanusTones](../../../../../src/ardora/physicallayer/wireless/janus/JanusCargo.cc).
The observer reads the resulting symbol model at transmission start,
independently of whether a receiver ultimately delivers the frame.

| Decisions | Independent calculation | Observed boundary |
|---|---|---|
| J2-029 to J2-031, §2.1.3 | Prepend eight zeros to the 64 bits, most significant bit first. For each bit take parity at delays (8, 7, 5, 3, 2, 1, 0) and (8, 4, 3, 2, 0), in that order. | The implementation starts with sixteen zero outputs and uses masks `0x1af` and `0x11d`. The fixture checks 144 data symbols and their final bins. |
| J2-035 and J2-036, §2.1.4 | For length 144, the first prime above 12 is 13 and does not divide 144. Output position i reads position (13 × i) mod 144. | The encoder chooses the stride by length. The fixed vector exercises only stride 13. |
| J2-045 to J2-050, §2.1.6 | Start each row with column (1, 2, 4). Multiply successive columns componentwise by (1, 2, 4) modulo 13. Take their dot products with (0, 1 + floor(row / 13), row mod 13) modulo 13. | The first 32 pairs match the published example. Continuing through 144 data chips checks the beginning of the hopping cycle. |

For the comparison, prepend the §2.1.8 preamble to the interleaved bits.
At each chip, double the pair index and add the bit. The fixture stores
each expected bin as a letter starting at A for zero. Its observer checks
every bin and requires exactly one source transmission at finish.
[In both modes](../../../../../tests/protocol/janus/JanusCheck.h) a
mismatch raises a runtime error. A wrong bin fails even if the receiver
shares the same error. A defect affecting another input, a later hopping
row or another interleaver length could pass.

Two source questions remain open. For J2-034, applying the taps above to
the printed example yields `00 00 00 0e` at the start. The example's
`00 0e` matches after skipping the flush output. For J2-053, the printed
sequence includes zero despite prose numbering pairs from one. The test
uses zero-based indices. Neither convention resolves the editorial issue
or establishes interoperability with a physical modem.

## Reproduce the observation

The working tree was based on `ea273063` with local changes, including
the encoder. The existing OMNeT++ 6.5.0 and INET 4.8.0 (`d32fbda99f`)
builds ran General 0–12 with an 8 s limit and default seeds. Both fixture
runs passed, including the separate invalid multiplier diagnostic.
The comparison covers the loaded binaries. They were not rebuilt for
this review.

| SHA-256 prefix | Release | Debug |
|---|---|---|
| ARDORA | `c68b97682002f693` | `47a9190fa1dc9ff5` |
| INET | `76cbf367743add72` | `6661c26fa84b4c23` |

The fixture digest starts with `adb103f772a94f3e` and the inspected
encoder source with `14cbeab5467d4bd2`. From the repository root with
the [matched environment](../../../../../COMPATIBILITY.md) loaded, run

```bash
MODE=debug tests/run-test tests/protocol/janus/JanusChipReception.test
MODE=release tests/run-test tests/protocol/janus/JanusChipReception.test
```

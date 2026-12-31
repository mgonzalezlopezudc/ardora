# JANUS version 4 conformance campaign

> **Kind:** measurement · **Status:** current · **Seal:** none · **Owns:** — · **Stands on:** [JANUS standards](../../protocol/janus/standards.md), [Coverage](coverage.md)

The [baseline assessment](baseline-assessment.md) left two practical
questions. Would a different application value reveal a shared encoder
and decoder error? Would the contention timer follow a different chip
rate? The new fixtures exercise both questions against ANEP-87 Edition A
Version 2 in the development tree with OMNeT++ 6.5.0 and INET 4.8.0.

## Application data and coding

The [application bit test](../../../../../tests/unit/JanusApplicationBits_1.test)
starts with zero application data, then sets each of the 34 bits alone.
For each input it constructs the eight expected bytes using polynomial
division by x⁸ + x² + x + 1 and compares them with the serialized header.
It independently computes all 176 frequency bins using delayed taps,
a fixed stride of 13 and the generator columns modulo 13. A wrong bit
can therefore fail even if the decoder would reverse the same mistake.

All 35 vectors matched in both builds. Inverting the 16 coded positions
corresponding to the eight leading zeros caused strict recovery to reject
the sequence. The correcting receiver returned the original bytes. These
observations cover J2-004, 007–008, 011, 029–032, 035–036 and 045–050
at the baseline length. The interpretation of the printed example and
tone numbering remains visible in J2-034 and J2-053.

## Access under sustained contention

The [contention test](../../../../../tests/protocol/janus/JanusContentionScaling.test)
measures J2-081 and J2-082 at two bandwidths. A 16 ms interferer pulse
falls inside window 22. Window 23 is clear. The next seven pulses arrive
in windows 24, 35, 46, 57, 68, 79 and 90. Because one contention slot
contains eleven 16-chip observations, each pulse increments the count
once. The seventh brings it from one to eight.

| Preset | Bandwidth | Observation | Contention slot | Observed congestion drop |
|---|---:|---:|---:|---:|
| A | 4,160 Hz | 100 ms | 1.1 s | 9 s |
| B | 2,080 Hz | 200 ms | 2.2 s | 18 s |

Both modes matched all 90 busy or idle decisions per band, dropped one
packet and emitted no local transmission. The fixed background setting
tracks bandwidth. The trial does not establish performance of the
adaptive estimator in a changing sea.

As a negative control, removing delay 7 from the first reference
polynomial in a temporary copy caused the release test to reject the
encoded tone sequence at the comparison with the expected bins.

## Reading the encoder example

The follow-up in [JanusApplicationBits_1](../../../../../tests/unit/JanusApplicationBits_1.test)
passes the two example octets from §2.1.3 to the encoder with zero padding.
This is a coding input only. After removing the 32 synchronization chips,
the test reverses the stride of 13 using 133, since 13 × 133 leaves
remainder one modulo 144. The first 16 coded bits are zero. The next 16
match the printed example, 0x000e. The synchronization sequence also uses
tone pair zero at zero-based indices 17 and 28 and pair 12 at index 5.
Both comparisons passed in release and debug, supporting the interpretations
of J2-034 and J2-053.

## Scope and reproduction

All 35 JANUS fixtures selected below passed separately in release and
debug. The baseline and access tests cover the original 18 directly
applicable decisions at the sampled inputs. The suite also exercises
cargo across hopping periods, optional legacy reception, schedules, the
five frequency presets, Annex D exchanges, wake tones and decoder startup.
See the [fixture ledger](coverage.md) for the controls and individual
scenarios. The [current register](../../conformance/status.md#register-breakdown)
lists 53 conditional decisions that require service-specific review.
Three envelope-shaping decisions remain outside the rectangular symbol
model. Field calibration, underwater channel representativeness and
physical modem interoperability remain open.

Run from the root with the simulation environment active and matched libraries.

```bash
for mode in release debug; do
    MODE="$mode" tests/run-test --jobs 2 tests/{unit,module}/Janus*.test tests/protocol/janus/*.test || exit 1
done
```

## How much time must the sender reserve?

At the 1.1-second baseline in [JanusMandatoryCargo_1](../../../../../tests/unit/JanusMandatoryCargo_1.test),
one encoded octet takes 100 ms. A ten-octet emergency status cargo
requires eleven octet times including the encoder flush. The 1.12-second
reservation at index 5 fits, while the preceding 0.96-second one fails.
The same comparison selects indices 12, 7 and 6 for the combined,
when-and-where and how reports. Both builds rejected each shorter reservation.

For chat types 3 and 4, the fixture compares the acknowledgment controls
directly in the encoded cargo. A positive reply clears the coding indicator
and a negative reply sets it. These checks cover six Annex D decisions at
the encoder boundary. They do not measure underwater delivery.

## Can the application distinguish a negative reply?

[JanusChatReplyStatus](../../../../../tests/protocol/janus/JanusChatReplyStatus.test)
uses two transmitting stations. The first requests a reply for chat ID 7.
The second returns a positive or negative reply for ID 7, or a negative
reply for ID 6. The observer checks the cargo control bits and requires
the second packet to reach the original sender in all six runs across
types 3 and 4. Only the matching replies produce an application result,
with one for success and zero for failure.

The reservation test also covers emergency location, a single underwater
AIS contact and four chat layouts. The interval comparison includes the
padding of short text. For channel access, the adaptive radio completes
22 consecutive 100 ms observations before the first busy decision at
the reference chip rate. This checks the 352-chip duration. It leaves
the frequency edges of the sensing band open for J2-087.

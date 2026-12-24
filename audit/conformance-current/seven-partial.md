# Seven partial requirements

All seven still have partial evidence. The strongest discrepancy is **A47**.
The allocation recovered from the radio bits agrees with the decoded
announcement, yet 35 of 160 departures were late. **V22** and **V24** also
have reproducible gaps at the tested interfaces. V22 still needs presentation-interface evidence. V24 exposes a
decoding gap on the default link for short uplinks. The other four need observations beyond those the fixtures expose.

This review extends [the previous assessment](eight-partial.md) at
`dcf65bb3`. It uses test code, standards and black-box observations.
Numbers below identify [native fixtures](tests.csv). Confidence is high
in the repeatable observations for these inputs. The tests do not establish
implementation causes or failure rates in operational traffic.

## B20 · Bundle deletion (P2)

RFC 9171 §5.10 requires deletion to remove every retention constraint.
Fixture 180, `BundleTrafficPared.test` runs 15–18, tracks two fragments
with the same source, creation time and sequence number. Only the offsets
distinguish their identities. The suffix arrives first. For the forwarding
cases the relay holds only that suffix at 299 ms and both fragments at
499 ms. It reports both expiry times as 2.001 s.

| Run | Service and contact | Submissions at relay | Delivery |
|---|---|---|---|
| 15 | Downstream, 500–600 ms | Suffix at 500 ms and prefix at 501 ms | Downstream |
| 18 | Downstream, 500–500.5 ms | Suffix at 500 ms | None |
| 16 | Local, both fragments in time | None | Local |
| 17 | Local, prefix arrives at 2.003 s | None | None |

One tick before expiry both forwarding records still exist in 15 and 18,
including the unsent prefix in 18. One tick after expiry and again at
2.1 s neither identity has a record, expiry or scheduled copy. The next
contact at 2.5 s does not release the expired prefix. The local cases never
show a forwarding record at the five sample times.

This catches stale scheduled work and premature removal. The two fragments
are separate subjects under `5.7 and 5.9. A deadline and a forwarding
record can describe the same constraint. To close B20, observe two distinct
constraints on **one** identity and show that deletion clears both.
Section 5.11 permits retention of unconstrained data.

## V55 · Shared-channel interference (P2)

Fixture 331, `M20922VdesSharedInterference.test` runs 54–65, holds the
terrestrial range at 1 km and the satellite slant range at 1,200 km.
A 12.5 W Link 28 transmission illuminates a vertical dipole. The estimated
central power flux density is 0.068 dB above the limit at 54.2° and
0.080 dB below it at 54.4°. At **each** elevation the terrestrial receiver
gave the following counts.

| Terrestrial power | Co-channel | Separated spectrum | Satellite absent |
|---|---:|---:|---:|
| 8 µW | 0/89 | 89/89 | 89/89 |
| 16 µW | 89/89 | 89/89 | 89/89 |

Doubling the wanted power brackets the observed change within 3.01 dB.
Crossing the estimated mask at fixed power does not change delivery.
The estimate assumes a white chip sequence at 72 kchip/s and
a flat spectrum in the central 4 kHz. ITU-R M.2092-2 `A1-2.1 and A6-4 still need a verified spectrum
and an operational criterion for harmful interference. These frame counts
are local sensitivity measurements.

## A09 · GMSK modulation (P3)

For ITU-R M.1371-6 §A2-2.3, the Python test
`test_complete_burst_phase` integrates the Gaussian pulse over each
symbol using differences of normal distribution functions. It checks
phase increments and accumulated phase over both bursts at 16 and 20
samples per symbol, including transitions and tails. The generated inputs
match all 226 and 480 NRZI levels frozen in fixture 134.

The largest differences were 0.000116 rad per step and 0.000988 rad
accumulated, within numerical tolerances of 0.00015 and 0.002 rad.
Changing the reference bandwidth-time product from 0.4 to 0.39 or the
modulation index from 0.5 to 0.49 separately failed the comparison.
These perturbations check sensitivity. They do not define allowed
transmitter tolerances. The scalar radio exposes timing and packet
outcomes. A transmitter capture with complex samples is still needed to
compare actual phase with the calibrated reference.

## A47 · Announced AIS slots (P3)

Fixture 117, `M13716AisClassAReporting.test`, independently recovers
Message 3 from NRZI levels, removes stuffed bits, assembles octets and
checks the 184 bits including the checksum against the reflected X.25
residue `0xf0b8`. Bits 149–167 agree with the decoded communication
state. ITU-R M.1371-6 §A2-3.3.7.3.2 Table 20 adds 8,192 slots for
allocation code 5. The comparison uses the next actual transmission on
that frequency, allowing one simulation tick for rounding.

Runs 0–1 remain the regular cases. Diagnostic runs 5–36 each produce
seven reports, hence five same-channel comparisons per seed. The two
builds gave identical failures by seed, report, frequency and slot error.

| Channel | Late departures | Delay in slots |
|---|---:|---:|
| AIS 1 at 161.975 MHz | 22 | 3–14 |
| AIS 2 at 162.025 MHz | 13 | 2–12 |

In all, 125 comparisons agreed and 22 of 32 seeds had a late departure.
The five report positions had 6, 7, 8, 6 and 8 misses respectively.
The discrepancy survives independent reading of the wire state and
isolation from competing traffic. Closure requires agreement on all
160 comparisons.

## V22 · Encapsulated AIS messages (P3)

Fixture 230, `M20922AsmBroadcastDelivery.test`, supplies a Message 0
block under ITU-R M.2092-2 §A3-7.3 Table 26. The original sender
244001099 differs from repeater 244001003. All four inner messages
occupy 88 bits. For Messages 8, 25 and 26 only the six identifier bits
change inside the message. The fixture recomputes the outer checksum.

| Run | Inner AIS message | Radio arrivals | Socket deliveries |
|---|---|---:|---:|
| 9 | 8, application data | 2/2 | 2/2 |
| 11 | 14, safety text TESTTEST | 2/2 | 0/2 |
| 10 | 25, unstructured binary | 2/2 | 0/2 |
| 7 | 26, cleared communication state | 2/2 | 0/2 |

The radio observations establish receipt without a reported bit error.
These injected cases use the two-station network. Its unused
`*.original.mmsi` setting belongs to the separate relay network.
The injected block supplies its own original identity.
Equal lengths rule out length alone as the discriminator. A socket is
only a proxy for the presentation interface. Verify immediate VDM output
there, automatic relay selection and clearing of initially nonzero
communication state. The relay in run 5 is triggered by the fixture.

## V24 · Packed satellite formats (P3)

Fixture 263, `M20922VdeSatModes.test`, checks field packing under
ITU-R M.2092-2 `A4-4.5 and A5-3.3. Nine independent acknowledgment
vectors cover Table 81 (type 36, one ship on Link 20) and Table 83
(type 34, six ships on Link 32). Each set includes all positive replies
and a single negative reply moved through every ship position. Both
decoding and fresh encoding agree with the vectors, including fill and
checksum. Tables 84–87 use identical addressed data with and without
acknowledgment requests, types 14/16 on Link 32 and 33/23 on Link 20.

Table 65 assigns types 24–28 to the random access channel for destinations
preconfigured at the satellite. Section A5-3.5.4 specifies Link 20 as
the default on that channel. Table 88 (§A5-3.10.16) therefore omits the
destination field. The Link 20 probe uses
source `0x10203040` and five data octets `00 23 81 42 ff`. The second
octet is data even though `23` also serves as fill. **None of types
24–28 decoded.** The separate diagnostic requires all five types to
survive decoding and exact re-encoding. The addressed types 23 and 33
pass on the same link. Check decoded source and data independently
when available. This test exercises block decoding only. It cannot
establish routing to a preconfigured destination.

## V64 · Overlapping satellite bulletins

Fixture 404, `M20922VdeSatTraining.test` run 3, uses four Link 32 senders
with distinct blocks. Four trials rotate the leading sender. Bursts
last 390 ms and start 100 ms apart, leaving a 90 ms interval when all
four overlap. The test verifies actual transmitter identities and
start times against the isolated controls.

Each trial delivered only the leading sender's block. Its training-code
mask followed the rotation (1, 2, 1, 2). The result rules out a fixed
preferred sender in these trials. ITU-R M.2092-2 §A6-5 concerns detection
subject to modulation and coding. It does not demand four payloads.
Two training codes (§A5-2.5.2) cannot distinguish four sources. Fixture
403 tests synthetic preambles separately. To close V64, observe each
acquisition in the integrated receiver under an applicable coding mode.

## Reproduction

Run each comparison from the repository root with the usual test
environment. The first invocation checks the desired outcome and
currently exits 1. The second checks the recorded discrepancy and
exits 0. A successful reproduction does not count as coverage.

```bash
for mode in debug release; do
    for check in A47-sweep V22-message14 V22-message25 V22-message26 V24-table88; do
        MODE=$mode audit/conformance-current/check-boundary "$check"
        MODE=$mode audit/conformance-current/check-boundary "$check" --observed
    done
done
```

The regular replay covers 51 native fixtures per mode, including all
consumers of the changed test helpers and the AIS reception control.
All 51 passed in each mode. The [previous full replay](eight-partial.md)
remains the baseline for other fixtures. Eight Python tests passed once
independently of build mode.

```bash
cd tests/protocol/ais
uv run --with numpy --with scipy python3 -m unittest test_compare_gmsk_observations
```

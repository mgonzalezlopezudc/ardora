# Follow-up on the nine partial requirements

**The satellite delivers all three legal probes at both 2,000 and
3,000 km when the first bulletin reaches the vessel.** The original
test sent an invalid uplink across the first bulletin opportunity.
The comparison assumed that enabling the bulletin guaranteed activation.
The corrected fixture checks transmission and activation separately.

The review started at `1dab1d24`. Three independent reviewers examined
the 19 [indexed fixtures](tests.csv) selected for these nine requirements,
their test helpers and the applicable standards. They also reviewed the
first round of changes. The review excluded ARDORA implementation source.
The [ledger](requirements.csv) still has 162 of 178 requirements covered
within scope, nine partial, six outside the profile and one awaiting
licensed text. The [previous review](remaining15.md) records the full
suite baseline.

## V47 and satellite guard slots

The follow-up starting from `5d4423f8` isolated the failure in
[fixture 259](../../tests/protocol/vdes/M20922VdeSatGuardSlots.test).
The satellite uses one radio direction at a time. Probe 5, a deliberately
invalid uplink, occupied the receiver when the satellite needed to start
its first bulletin. At both long ranges, removing only probe 5 restored
all six downlink fragments, bulletin activation and delivery of probes
6, 8 and 10. Restoring probe 5 reproduced the original empty result.
A temporary trace at the satellite MAC gates also recorded the clean
uplinks entering the MAC. In the blocked cases neither the first
bulletin nor the later short data indications left it. The paired
runs establish the trigger without inspecting implementation source.
No model change was needed.

### Why the range matters

ITU-R M.2092-2 §A5-3.6 recommends reserving a guard slot at direction
changes. Each pair of random access channel (RAC) probes starts ten
and five slots before a change. The earlier five-slot burst fits. The
later burst uses the guard even if it finishes before the next downlink.

Probe 5 starts at slot 2245, five slots before 60 s. Table 9 gives
263 symbols at 2,100 symbols/s for Link 20. Section A5-2.1.1 describes
a 2 ms downlink lead, so the first bulletin is due at 59.998 s.
The predicted end of reception in seconds is
`60 − 5 × 60 / 2250 + 263 / 2100 + range_metres / 299792458`.
At 1,827 km reception ends about 1.02 µs before the bulletin.
At 1,828 km it ends about 2.31 µs after the scheduled start. These
distances bracket the timing transition for this fixture.

| Run | Range | Probe 5 relative to bulletin start | Bulletin fragments | Vessel board | Application sequence |
|---|---:|---|---:|---|---|
| 0 | 3,000 km | Bulletin disabled | 0 | None | Empty |
| 1 | 600 km | 4.094 ms early | 6 | Version 1 | 6, 8, 10 |
| 2 | 1,800 km | 91.08 µs early | 6 | Version 1 | 6, 8, 10 |
| 3 | 2,000 km | Omitted | 6 | Version 1 | 6, 8, 10 |
| 4 | 3,000 km | Omitted | 6 | Version 1 | 6, 8, 10 |
| 5 | 2,000 km | 0.576 ms late | 0 | None | Empty |
| 6 | 3,000 km | 3.912 ms late | 0 | None | Empty |
| 7 | 1,827 km | 1.02 µs early | 6 | Version 1 | 6, 8, 10 |
| 8 | 1,828 km | 2.31 µs late | 0 | None | Empty |

The [test helper](../../tests/protocol/vdes/VdeSatBulletinTestSupport.h)
checks every transmitted probe’s start, duration, propagation delay,
slot eligibility and clean reception by sequence number. Runs 3 and 4
receive eleven probes each. The other runs receive twelve. At 62.3 s
it checks the fragment identifiers and transmission starts, then checks
the vessel’s active board at 63 s after the last fragment can arrive.
Every run requires one exact delivery sequence. The paired long-range
controls show why an empty sequence alone cannot prove guard exclusion.

The long-range finding is resolved for the default pair A schedule.
V47 remains partial because fixture 254 exercises custom schedules
at the slot-map interface only. Admission on those schedules remains open.

## P2 findings

- **B20, RFC 9171 §5.10.** Fixture 180 checks the forwarding record,
  stored expiry and scheduled state by bundle identity. In fixture 168
  case 6 two bundles share a source and creation time. Sequence 1 is
  deleted while sequence 0 must still exist at 350 ms with a 450 ms
  expiry and be gone by 550 ms. Fixture 355 checks storage independently.
  These observations cannot establish removal of two simultaneous
  retention constraints. Fixture 180 case 13 expects no report for an
  already expired bundle. Treat that as a local expectation. Section
  5.10 recommends reporting when requested and enabled.
- **V11, §A3-4.5.7.6.** Fixture 241 watches all transmissions from the
  entering station’s radio port by transmitter identity, including those
  without an application packet. It requires a first transmission at or
  after 60 seconds and correlates reassembled data with its original
  source. Observed peer identity and channel affect access. Position
  learning and shore membership remain unverified.
- **V55, §A6-4.** Fixtures 331 and 332 examine shared resources. In
  fixture 331 the terrestrial monitor receives 89 frames in each
  separated-frequency and satellite-data-off control at 1.6 µW over
  1 km and 160 µW over 10 km. With co-channel satellite data the
  isotropic receiver and the dipole at zero elevation receive none.
  Rotating the dipole by 90 degrees restores all 89 at each range.
  These are simulated counts at the selected geometry. A claim about
  harmful interference needs a protection criterion and a wider range
  of geometries.

## Other P3 findings

- **A09, ITU-R M.1371-6 §§A2-3.2.2.2–7.** Fixtures 134 and 161 check
  framing. Fixture 134 compares every transmitted level with independent
  226- and 480-level vectors. The reference checksums are 0x9655 and
  0x95db. The comparison includes the alternate training phase and a
  separate damaged frame. A scalar radio cannot establish the continuous
  phase of the modulated signal.
- **A47, Table 20.** Fixtures 106, 144 and 382 distinguish actual
  announcements from scripted extended increments. Fixture 106 now
  matches the actual transmitted levels to the sender’s encoded
  announcement. The shore receiver must report the same content in the
  same slot and channel. Autonomous generation at the two
  largest offsets remains unverified.
- **V22, ITU-R M.2092-2 §A3-7.3.** Fixture 230 checks the outer Message
  0 identifier, reserved retransmit flag and initial repeat count directly
  in the transmitted bytes, alongside the inner Message 8 checks. A socket
  request provides the time origin. A relay test would have to start at
  the original AIS reception and use a message with communication state.
- **V24, §§A4-4.5 and A5-3.3.** Fixtures 398, 263 and 272 cover selected
  wire layouts. The terrestrial payload now varies by position, including
  across 256-byte boundaries. Table 73 paging vectors exercise one and
  eight occupied positions in both directions. Each decoded identifier
  and each empty field is checked individually. Other message layouts
  still need independent comparisons.

## V64 and overlapping bulletins

Fixture 403 searches 25 frequency bins. The new captures put both
training codes on each of two carriers and reverse the delay order.
Each of the 15 nonempty subsets must yield exactly its expected
frequency, code and delay triples in both orders. Fixture 404 checks
source identity for decoded blocks, but the radio acquisition mask
indicates only which codes were present. Section A6-5 still needs
integrated evidence of distinct simultaneous acquisitions under the
selected modulation and coding.

## Verification and reproduction

The original review replayed 58 native fixtures per mode, including all
19 selected fixtures. The V47 follow-up replayed all 34 fixtures that
include the satellite helper directly or indirectly. These sets overlap.
The [full baseline](remaining15.md) covers 404 fixtures. The separate
V18 reservation comparisons remain open.

| Comparison | Debug | Release |
|---|---:|---:|
| Native fixtures using the satellite helper | 34/34 | 34/34 |
| Guard scenarios within fixture 259 | 9/9 | 9/9 |
| Separate V47 delivery checks at 2,000 and 3,000 km | 2/2 | 2/2 |
| Separate V47 overlap controls | 2/2 | 2/2 |

Run each command from the repository root. The first requires legal
delivery. The second restores probe 5 and requires a blocked first
bulletin and empty delivery. Substitute `V47-3000` for the other
distance and `debug` for the other build.

```sh
MODE=release audit/conformance-current/check-boundary V47-2000
MODE=release audit/conformance-current/check-boundary V47-2000 --observed
```

A temporary release check moved run 7 from 1,827 to 1,828 km while
keeping the expectation of six fragments. The fixture failed at the
bulletin count at 62.3 s, before the final delivery check.

Three earlier release mutations also failed at the intended comparisons.
One flipped a reference level near the end of the AIS position frame.
Another read the eight paging positions in reverse. The third shifted
an expected training delay by one sample. The original fixtures passed
without those mutations. The project, standards and manual checks ran
in an isolated checkout. The index covers all 404 tracked fixtures.

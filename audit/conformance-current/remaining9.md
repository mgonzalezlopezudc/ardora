# Follow-up on the nine partial requirements

**The satellite receiver decoded all twelve probes at 2,000 and 3,000 km.
The application received none of the three expected legal probes at
either distance.** This is the most important new finding. The tests
separate radio reception from delivery. They do not identify the cause.

The review started at `1dab1d24`. Three independent reviewers examined
the 19 [indexed fixtures](tests.csv) selected for these nine requirements,
their test helpers and the applicable standards. They also reviewed the
first round of changes. The review excluded ARDORA implementation source.
The [ledger](requirements.csv) still has 162 of 178 requirements covered
within scope, nine partial, six outside the profile and one awaiting
licensed text. The [previous review](remaining15.md) records the full
suite baseline.

## V47 and satellite guard slots

ITU-R M.2092-2 §A5-3.6 recommends that the ship account for a guard slot
when changing direction. Section A5-2.1.1 uses 3,000 km for timing and
describes a 2 ms downlink lead. Fixture 259 sends two five-slot probes
per subframe, starting ten and five slots before each of six changes.
Only the second probe touches the guard. On an active board the first
three pairs precede activation. The expected application sequence after
activation is 6, 8, 10.

| Board | Range | Clean radio sequence | Application sequence |
|---|---:|---|---|
| Disabled | 3,000 km | 0–11 | Empty |
| Active | 600 km | 0–11 | 6, 8, 10 |
| Active | 1,800 km | 0–11 | 6, 8, 10 |
| Active | 2,000 km | 0–11 | Empty |
| Active | 3,000 km | 0–11 | Empty |

The native fixture checks arrival timing, the slot map, clean reception
of each sequence number and exclusion of every forbidden delivery.
It requires positive delivery at the two shorter active ranges. At the
two longer ranges it distinguishes an empty sequence from complete
delivery and rejects every other result. The separate strict checks
require complete delivery. Empty output alone cannot establish that the
guard caused rejection. Fixture 254 exercises custom schedules at the
slot-map interface. Application delivery on those schedules remains open.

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
  and each empty field is checked individually. Other message layouts still need independent
  comparisons.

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

The targeted replay covers 58 native fixtures per mode, including all
19 selected fixtures and 39 others that use the changed helpers. The
[404-fixture baseline](remaining15.md) includes the rest of the suite.
The two earlier V18 failures belong to that separate comparison.

| Comparison | Debug | Release |
|---|---:|---:|
| Native fixtures, including all five guard runs | 58/58 | 58/58 |
| Strict V47 delivery of 6, 8, 10 at the two longer ranges | 0/2 | 0/2 |
| V47 reproduction of empty application delivery | 2/2 | 2/2 |

Run each command from the repository root. The first requires legal
delivery. The second requires the observed empty sequence. Substitute
`V47-3000` for the other distance and `debug` for the other build.

```sh
MODE=release audit/conformance-current/check-boundary V47-2000
MODE=release audit/conformance-current/check-boundary V47-2000 --observed
```

All four strict runs failed on the missing positive delivery marker.
The corresponding controls passed. The next diagnostic is to compare
the satellite’s admission decision for a clean legal arrival at 1,800 km
with one at 2,000 km. A failure at that interface would narrow the
investigation before any change to the radio or slot map.

Three temporary release mutations failed at the intended comparisons.
One flipped a reference level near the end of the AIS position frame.
Another read the eight paging positions in reverse. The third shifted
an expected training delay by one sample. The original fixtures passed
without those mutations. The project, standards and manual checks ran
in an isolated checkout. The index covers all 404 tracked fixtures.

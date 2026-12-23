# ARDORA full black-box review

**All 377 fixtures passed in debug and release. In 49 of them, a release
pass enforces none of the reviewed outcomes.** For example, the
[ASM queue test](../../tests/protocol/vdes/AsmAccessTestSupport.h#L269)
submits messages 7 and 8, then a higher-priority message 9. Debug requires
the transmitted applications to appear in order 9, 7, 8. In release the
assertion disappears and the success message remains.

[Progress by suite](progress.md) · [Per-file results](tests.csv) ·
[Assertion groups](groups.csv) · [Requirements](requirements.csv) ·
[18 findings](findings.csv) · [Independent second pass](cross-review.csv)

## How much standards evidence is there?

The audit matched every native path to two independent reviews. The table
counts each file once per row. The first three rows are nested.

| Strongest evidence for a requirement in the selected profile | Debug files | Release files |
|---|---:|---:|
| At least one effective standards comparison | 101 | 98 |
| At least one effective or partial direct comparison | 197 | 188 |
| Any supporting observation, including indirect evidence | 212 | 203 |
| Only local, model, excluded or unresolved claims, or no active standards comparison | 165 | 174 |

A test can establish a narrow fact while leaving a wider rule open.
For example, the carrier-sense safety test checks the acknowledgment
channel and the maximum retries. It does not determine when the station
chose its nominal sensing time. These are separate rows A35 and A34.

| Effectiveness of 870 assertion groups | Debug | Release |
|---|---:|---:|
| Effective | 493 | 381 |
| Partial | 308 | 263 |
| Indirect | 65 | 62 |
| Ineffective | 4 | 164 |

Of the 377 files, 293 have comparisons in both builds for every reviewed
group, 48 have only debug checks and 36 have mixed availability. One of
the mixed files, [mobile channel binding](../../tests/module/AcousticMobileBinding_1.test),
combines debug-only comparisons with unselected configurations. This
brings the total without an active release comparison to 49. A comparison
that survives can still check fewer properties in release. No incorrect
or overrestrictive expectation was confirmed after adjudication.

## Coverage by requirement

The original 176 IDs are retained. The independent pass also identified
V66, priority and arrival order under ITU-R M.2092-2 A3-5.2. These 177
rows cover selected roles and clauses. They do not enumerate every
requirement in every edition.

| Status | Debug | Release |
|---|---:|---:|
| Covered in the selected profile | 17 | 16 |
| Partially covered | 143 | 143 |
| Covered only indirectly | 8 | 8 |
| Uncovered | 1 | 2 |
| Incorrectly tested | 0 | 0 |
| Outside the selected profile | 7 | 7 |
| Unresolved | 1 | 1 |

**A18 is uncovered in both modes.** The
[entry observer](../../tests/protocol/ais/AisEntryTestSupport.h#L24)
checks the first Class A transmission. The
[migration observer](../../tests/protocol/ais/M13716AisAutonomousReservationMigration.test#L163)
checks retained allocations after a reporting change. Neither follows the
initial one-minute chain. Start with the first Message 3, follow each
advertised increment to the actual next transmission, check the keep flag
and require a final zero before continuous operation. V66 is additionally
uncovered in release.

The eight indirect rows concern AIS opposite-channel exclusions and
selection probability (A24, A52), JANUS symbol structure (J08), TCPCL
negotiated sizes and keepalive timing (T04, T06), ASM probability updates
(V09, V10) and the permitted terrestrial bulletin Link ID (V27).
The excluded rows are JANUS coding, interleaving, hopping, cargo and
legacy schedules (J03, J04, J07, J09, J16), ASM coded bits (V01) and
multi-system satellite bulletin detection (V64). U01 remains unresolved.
The project now targets [NMEA 0183 v4.30](https://www.nmea.org/nmea-0183.html).
Verifying the exact sentence rules requires the licensed text.

## Highest-impact remaining tests

The [findings](findings.csv) separate eight high-severity concerns from
ten medium ones. Each gives the consequence, evidence, confidence
and a proposed check. These IDs belong to this audit. Historical finding
numbers refer to earlier snapshots.

| Findings | Test to add or strengthen |
|---|---|
| F01, F18 | Trace the first AIS frame and enforce both ASM queue ordering rules in release. |
| F02–F04 | Make release compare received AIS fields and timing, delivered bundle bytes and gateway forwarding or loss. Keep the required operations outside assertions. |
| F07 | Capture negotiated limits, individual segment sizes and idle traffic. Compare keepalive deadlines after outbound activity. |
| F09–F10 | Count continuation fragments as well as starts when retries are disabled. Pair the logical ACK channel with the grant and check that a wrong-band ACK cannot complete a request early. |

## Regression changes

The TLS control driver now builds the endpoint observer and expects
zero deliveries after a failed handshake. The two supplementary drivers
exercise 32 scenarios across both builds.

| Priority | What the new comparisons establish | Limit |
|---|---|---|
| A52, V09, V10, V65 | [AIS state](../../tests/protocol/ais/M13716AisRatdmaState.test), [ASM access](../../tests/protocol/vdes/AsmAccessTestSupport.h#L236) and [three terrestrial maps](../../tests/protocol/vdes/M20922VdeTerSlotMap.test) now reject wrong values in release. | State and observed selection times remain indirect evidence for random draws. |
| A54 | [Twelve addressed cases](../../tests/protocol/ais/M13716AisAddressedService.test) challenge source, destination and sequence separately. One callback must follow physical reception of a matching ACK or the final timeout. | The callback and reporting signal can run at the same simulation time in either event order. |
| B17–B19, B23 | The [endpoint observer](../../tests/protocol/dtn/BundleDeliveryProbe.h) requires the expected application delivery count, source and payload. The [second consumer](../../tests/protocol/dtn/BundleTcpSession.test) checks bytes and delivery count and the producer requires all three fragment report extents. | One fixed application payload per endpoint. |
| A35 | [Eight CS runs](../../tests/protocol/ais/M13716AisCsSafetyAck.test) exercise both channels and zero, one, three or four busy intervals. Message 13 carries the original sender and sequence. | Exercises the optional Message 12 receiver role. |
| J05, J06 | [Three Band A runs](../../tests/protocol/janus/JanusWakeTones.test) check actual transmission frequencies, durations, contiguity and the 400 ms preamble gap. Disabled and ordinary-packet controls omit tones. | New opt-in reservation prefix. Packet-level energy and timing only. No detector, modulation or coding claim. |
| A30, A38 | [72 interrogation runs](../../tests/protocol/ais/M13716AisInterrogation.test) include two poll times and no-command controls. [Interference cases](../../tests/protocol/ais/M13716AisInterrogationBusyRetry.test) check distinct busy slots by channel and retry interval. | Stationary profiles with both static parts enabled. |
| T10 | [TCPCL case 32](../../tests/protocol/dtn/BundleTcpSession.test) constrains the TCP receive window to 32 bytes. The peer refuses after reading the transfer ID. The sender receives the refusal before the peer receives the segment tail. No later segment of that transfer is allowed. | The socket accepts whole application writes. This is a split TCP stream, with no simulation of a short application write. |
| V33, V34 | The [terrestrial session probe](../../tests/protocol/vdes/VdeTerSessionTestSupport.h) matches competing fragments to frame, lane, physical band and ordinal. It compares selective retransmission order and counts the three unsuccessful retries of fragment zero. | Configured simplex grants, deterministic interference and a finite observation horizon. |
| U01 | The [project profile](../../doc/project/evidence/protocol/ais/standards.md#ais-sentence-export) selects NMEA 0183 v4.30. | The edition is settled. Licensing limits verification of the sentence definitions. The tests retain local regression status. |

Twelve temporary release controls rejected the intended faults. They
changed the AIS probability, ASM slot, VDE frequency, callback timing,
busy count, no-command expectation, sensed channel, delivered byte, TCP
window, competing lane, lost ordinal and JANUS gap. In particular,
restoring a 65,535-byte receive window prevented the peer from observing
a prefix and case 32 failed. The control demonstrates that the partial
segment condition was reached.

## Evidence and adjudication

The reviewed native files are the test tree at
`e6fdb27054cea24c32a29770464cba24584463f8`. Reviewers used the
worktree snapshot taken before the review commits. The
[native manifest](inputs.sha256) pins 698 files and the
[supplementary manifest](supplementary.sha256) pins the two TLS drivers
and relay. A concurrent documentation commit changed no reviewed test.
The full review replaces the [incremental results](../conformance-b275f0be/README.md)
for this snapshot. Earlier fixture counts remain historical.

Standards reviewers examined roles and triggers independently of fixture
names. GPT-6.2 Sol at medium effort reviewed the fixtures. GPT-6.1 Terra
at high effort cross-reviewed the same frozen inputs in separate contexts.
Both passes used test code and helpers for evidence of behavior. Changes
to the model, builds and executions were separate from the black-box
classification. External showcase implementations and inherited settings
were outside that source boundary.

Start with a path in `tests.csv`. The two standards evidence columns
show the strongest credited observation per build for filtering. Every
group keeps its own verdict. Its ID links to the scenario,
line references, enforced comparisons and counterexamples in `groups.csv`.
The 547 X rows in `cross-review.csv` preserve the second pass before
adjudication. They sometimes combine several G rows and do not increase
the coverage totals. The numeric part of N, G and X identifies the same
file. Group numbers after the dot are local to each pass.

The requirement ledger separates all references from credited evidence
by mode. An active group with no peer for that requirement is unique.
Checks of different conditions are complementary. Overlap identifies
repeated conditions with a distinct observation. The peer columns name
the other groups. Unassigned groups receive no standards credit in that
mode. No additional removal was justified. The ledger records a specific
scope limit or next test for each row. Group notes retain narrower limits.

### Decisions that changed the result

- A startup Message 3 supports A16. An anchored position report carrying
  an allocation and an interval-change migration do not establish A18.
- The [T-Lohi follow-up](../../tests/protocol/underwaterrouting/DbrOverReservationMac.test#L172)
  runs through a post-run script. The named invalid JANUS configurations
  in [the reception fixture](../../tests/protocol/janus/JanusPerReception.test#L381)
  have no equivalent invocation.
- A temporary release control changed the ordinary JSON parser output
  while leaving the strict output intact. The harness rejected the
  [multiline block](../../tests/unit/AcousticChannelJsonQualification_1.test#L84).
  This resolved a concern that one parser could satisfy both comparisons.
- Three AIS analysis fixtures (N023, N025, N030) compare parsed values
  in their Python post-run checks. Credit applies to these comparisons
  only. The imported showcase helpers were outside the snapshot. N208
  likewise inherits the FourServices scenario from a showcase.
- The [application age check](../../tests/module/MarineDtnObservationSink_1.test#L71)
  isolates observation freshness. Bundle expiry is checked separately.
  The TCP open timeout in N179 case 4 gives no evidence about TLS.
  T03 uses the [supplementary observations](supplementary.csv).
- The P01 figures are ten calculated examples for the selected
  [P.526-16 smooth-Earth method](https://www.itu.int/dms_pubrec/itu-r/rec/p/R-REC-P.526-16-202511-I%21%21PDF-E.pdf#page=8).
  They test agreement with the [independent calculation](../../tests/unit/reference/spherical_earth_diffraction_reference.py),
  with no claim about field accuracy.

## Reproduction

The 754 native selections count one path per mode, including expected
diagnostics and multi-run selectors. The runner explicitly defines the
FAMA and VDES feature flags. Python assertions require normal Python
execution without optimization. Both modes also passed eight native TLS
controls and eight external peer scenarios each. Separate contact-refusal
runs repeated TCPCL cases 27–29. These reruns do not increase the native
count.

With the matching INET build and ARDORA simulation environment loaded,
run from the review tree root.

```bash
set -eu
sha256sum --quiet -c audit/conformance-full/{inputs,supplementary}.sha256
for mode in debug release; do
    make MODE="$mode"
    git ls-files -z 'tests/*.test' | xargs -0 env MODE="$mode" tests/run-test
    python3 doc/project/evidence/model/dtn/verify_tcpcl_tls.py --mode "$mode"
    uv run --with cryptography python3 doc/project/evidence/model/dtn/verify_tcpcl_tls_peer.py --mode "$mode"
    MODE="$mode" tests/protocol/dtn/check-tcpcl-contact-refusal
done
make check-standards check-models check-manual
```

# ARDORA conformance verification

For subsequent changes and evidence by source decision, see the
[conformance campaign](../../doc/project/audit/campaign/README.md). The counts below refer to the original review.

**The 405-file audit found 170 of 178 requirements covered within scope.**
One has partial evidence, six are outside the selected profile and one
needs licensed source text. The [native replays](fixture-refresh.md#local-verification)
check the revised suite and retain those requirement decisions.

The [seven-requirement reassessment](seven-corrections.md) closes A09,
A47, V22, V24 and V64 within their tested profiles. All 160 isolated
AIS departures match their announcements. Both ASM stations present all
seven permitted AIS types. All five Table 88 types decode and encode.
The [earlier measurements](seven-partial.md) record the discrepancies
before correction.

The [live retention and sharing review](two-corrections.md) closes B20.
Both holds disappear at expiry while a sibling fragment remains intact.
The [live V55 review](v55-live.md) verifies coordinated grants on both
terrestrial bands. The [uncoordinated trials](v55-uncoordinated.md)
show why V55 remains partial. On the weakest link, the satellite at
6.25 W cost 16 terrestrial deliveries out of 192. At 4.6875 W the loss
fell to 12. At 3.125 W shared operation preserved all deliveries at
all four operating points, as did exclusive operation. The experiment
uses fixed powers and leaves protection of unknown link budgets open.

The [eight-requirement reassessment](eight-partial.md) closes V11 for
the selected two-channel startup traffic. All 4,500 identities appeared on
the correct channels before entry. Under competing reservations the last
reported shore position changed the actual ASM transmit slot.

The [seven-step review](seven-steps.md) closed V47 for two pair A
schedules and identified the first three A47 timing failures.

The [V47 follow-up](remaining9.md) explains the missing deliveries
at 2,000 and 3,000 km. A deliberately invalid uplink blocked the
first bulletin. Removing only that probe restored all three legal
deliveries at both ranges. The [paired checks](check-boundary) also
reproduce the blocked bulletin in debug and release.

The [previous review](remaining15.md) closes B05, B15, B23, V18, V42
and V62 within the selected profiles. The [comparison ledger](expansion.csv)
lists the observations needed for each open item.

The [previous review](remaining19.md) closes A06, A23, A56 and V07.
A five-slot AIS safety broadcast crosses the minute boundary. Class A
and B SO senders enforce the shared allowance. All five ASM priorities
compete in a single selection interval.

The two additional V18 comparisons still fail in each mode. They require
a reservation linking two independent finite transactions. Queued
recurring requests use their announced slot in both coding modes.
The [earlier review](review7.md) covers A02, V48 and the original
co-channel reception measurements.

The [ASM follow-up](asm-startup-load.md) verifies that two senders can
share a session ID without mixing their payloads. It also checks a
three-slot burst across the load window boundary. At that stage V11 remained partial
and V13 was covered within scope.

The [24-item review](round24.md) resolves both previously failing Class B SO
comparisons and the missing DTN reception report. The [boundary follow-up](boundaries.md)
narrows the AIS state change to a single tick and checks queued ASM
traffic with one and two channels. The [24 decisions](round24.csv),
[22 fixture reviews](round24-review.csv) and [assertion groups](round24-groups.csv)
explain the evidence and its limits. Of the 147 prioritized selections,
146 are now covered and one remains partial.

The [previous review](round29.md) documents the original Class B SO
failures. Its [29 decisions](round29.csv) and [25 fixture reviews](round29-review.csv)
record the results before the corrections.

The [earlier review](round34.md) explains the 23.1-knot turn correction.
Its [34 decisions](round34.csv) and [20 fixture reviews](round34-review.csv)
record the results at that stage.

The preceding [47 decisions](round47.md) document the original A11
failure at that stage. The [diagnostic](check-a11) now selects the
turn and straight controls from the native test.

The earlier [follow-up review](followup.md) revisited 63 partial
requirements at `9f4ea19e`. Sixteen gained sufficient evidence at that
stage, including the remaining P1 item, V54. Its [decision table](followup.csv)
preserves those assessments.

The [expansion report](expansion.md) explains the P1 results, two new
profiles and the corrections prompted by the tests. The
[comparison ledger](expansion.csv) lists every selected ID, fixture,
observable comparison and scope limit. The [full ledger](requirements.csv)
includes previous coverage, excluded requirements and the unresolved
source.

This report builds on the [independent review](../conformance-recheck/README.md),
the [13-finding follow-up](../conformance-recheck-follow-up/README.md)
and the [entry correction](https://github.com/mgonzalezlopezudc/ardora/commit/ce58383e2c67620b22c5105561f6db48b2fbddbc).
The earlier assertion groups and their line numbers belong to their
original snapshots. The production investigation was separate from the
black-box reviews.

## Earlier Class A entry correction

These observations describe the earlier entry and
[migration replays](migration.md). The latest suite also follows
a full frame of 30 prior Class A reservations. During recovery a retired
slot may recur only if a later incremental announcement allocates it
again. The [migration fixture](../../tests/protocol/ais/M13716AisAutonomousReservationMigration.test)
checks both a retained and a released first repeat in the three-frame
scenarios. The two shorter recovery scenarios still lead on channel A.


The scheduler used the actual selection on each channel to establish
that channel's first nominal slot. A late choice could therefore move
the second channel's entire schedule. ITU-R M.1371-6 Annex 2, Table 16
relates the nominal origins by one nominal increment (NI). For a
two-second interval NI is 75 slots. In the old run 3, the first range
shifted by 75 ended at slot 2331, but the second range began at 2336.

The [scheduler](../../src/ardora/linklayer/ais/AisMac.cc) now derives
the second nominal start from the first channel's stored recurrence,
subtracting one frame and adding one NI. With randomized entry the
drawn origin survives selection at either edge. With deterministic
entry the first selected slot anchors both channels. A blocked second
window yields to the first channel's advertised slot.

| Check | Observation |
|---|---|
| [Class A entry](../../tests/protocol/ais/M13716AisClassAEntry.test) | The unchanged test requires a common feasible origin, exact kept increments, final zero and the transition to Message 1. Both two-second failures disappeared. |
| [Controlled entry selection](../../tests/protocol/ais/M13716AisEntrySelection.test) | The original six edge cases observed the second radio start against the chosen nominal origin. |
| [Slot reuse](../../tests/protocol/ais/M13716AisSlotReuse.test) | Both fully reserved channels silence the nearby vessel. Reserving only B leaves two reports on A, decoded at the shore at the advertised separation. |
| [Migration](../../tests/protocol/ais/M13716AisAutonomousReservationMigration.test) | The earlier entry correction changed 29 prior allocations to 28. Each still needs a matching retention or release, with recurrence checked separately. |
| [Equipment conflict](../../tests/protocol/vdes/M20922VdesAisMigrationConflict.test) | The clear trace shows a retirement at slot 12151, or 324.026666666667 s. The paired ASM conflict targets that slot and must suppress the retirement while still allowing recovery. |

A17 now checks all 75 positions independently on each complete interior
window. It covers the mapping from a controlled draw to a radio start.
A21 separately checks for gross bias among four candidates. Its finite
sample cannot establish exact equality of selection probabilities.

## Coverage and priorities

Splitting J08 into timing and symbol values changes the total from
177 to 178. The prior status column preserves the original assessment,
including the parent assessment for both parts of J08. Coverage decisions
are identical in the two build modes.

| Coverage | Before entry follow-up | After entry follow-up | After initial P1 review | Current |
|---|---:|---:|---:|---:|
| Covered within scope | 18 | 20 | 24 | 170 |
| Partially covered | 151 | 149 | 145 | 1 |
| Outside the selected profile | 7 | 7 | 7 | 6 |
| Unresolved | 1 | 1 | 1 | 1 |

The first two changes followed direct observations in the
[follow-up](../conformance-recheck-follow-up/README.md).

* **A41** now covers the scoped Message 22 sender and recipient cases.
  The [six shore scenarios](../../tests/protocol/ais/M13716AisShoreChannelManagement.test)
  verify the accompanying base identity and position, range, recipient
  and stored-region controls, and both resulting transmit channels.
* **T03** now covers the selected TLS negotiation and closure cases.
  The independent peer holds a duplicate transport descriptor open while
  the relay separately records closure by the simulated peer. This
  distinguishes a genuine peer close from test teardown. It does not
  generalize to every certificate policy.

The [P1 review](migration.md#what-the-twelve-priority-tests-establish)
adds **B17** for fragment reassembly and delivery, **J12** for contiguous
JANUS sensing, **V35** for the terrestrial acknowledgment deadline and
**V50** for satellite uplink acknowledgment histories.

The [original ranking](priorities.csv) preserves the selection at
`ba0a7330`. It includes 144 open priorities, six earlier completions and
one decision about J08. P1 and P2 identify material gaps. P3 covers
boundaries, roles and combinations. These labels describe test priority.
The force column separately identifies what the source requires.

### Profile and source limits

**JANUS and VDES.** [JANUS timing and cargo](janus.md) describes the
separate J08a timing and J08b symbol questions. Only J08a was selected.
J09 uses the optional Generic Text Chat profile. J03, J04 and J07 concern
baseline waveform processing. That broader baseline claim, J08b, legacy
JANUS J16 and ASM coded bits V01 remain outside the selected profile.
V64 checks four overlapping preambles at distinct arrival times on one
carrier. Signals with the same code and arrival time remain unresolved.

**NMEA.** No licensed NMEA 0183 v4.30 sentence definitions were found
in the available standards archives or connected Drive. The
[publisher's page](https://www.nmea.org/nmea-0183.html) describes paid
access. U01 remains unresolved. Fixtures 095 and 096 exercise local VDM
and VDO vectors. Licensed text is needed to adjudicate multipart IDs,
split limits, fill bits and checksums. No purchase was made.

## Native fixture refresh

The [review of changes](fixture-refresh.md) covers the fixture changes since
the 405-file replay, including the AIS false positives, deliberate faults
and optical comparison. The [updated rows](fixture-refresh.csv) supplement
the original index. The requirement totals above retain the scope of the
405-file audit.

## Execution evidence

The [fixture index](tests.csv) maps numeric IDs to repository paths,
SHA-256 digests, selectors, post-run commands and results. Its comparison
column covers the fixture file itself. A shared helper can also change the
behavior of an unchanged file. A fixture selection can contain multiple
runs. The [405-file replay](v55-uncoordinated.md#verification) covers all 405 native
fixtures and 19 supplemental DTN cases per mode. It includes all 35
fixtures using the satellite helper. The [live-grant comparison](v55-live.md)
records the preceding replay. The [previous full review](eight-partial.md) includes the full native
and supplemental replay, A47 timing, V22 reception and the finite V18
transaction checks. Other boundary results below retain their original
execution dates. The [earlier targeted replay](remaining9.md) covers the 19 selected
fixtures and 39 other fixtures using the changed test helpers in each
mode. The [full baseline](remaining15.md) covers all 404 native paths
and 19 supplemental DTN cases per mode. The extended entry sweep is
a historical result. TLS uses the delivery probe with both plaintext
traces disabled.

| Selection | Debug | Release |
|---|---:|---:|
| Native replay at the 405-file audit | 405/405 | 405/405 |
| A47 sweep, departures at the advertised slot | 160/160 | 160/160 |
| V22 permitted inner types at both presentation outputs | 7/7 | 7/7 |
| V24 Table 88 independently encoded and decoded types | 5/5 | 5/5 |
| V64 staggered Link 32 training peaks | 4/4 | 4/4 |
| Native fixtures replayed for the nine partial requirements | 58/58 | 58/58 |
| Satellite fixtures replayed after the V47 correction | 34/34 | 34/34 |
| V47 long-range application delivery | 2/2 | 2/2 |
| V47 blocked bulletin controls | 2/2 | 2/2 |
| [A23 separate comparisons](check-a23) | 4/4 | 4/4 |
| [A02 expiry comparisons](check-boundary) | 3/3 | 3/3 |
| A02 packet creation controls | 3/3 | 3/3 |
| V18 recurring queue comparisons | 2/2 | 2/2 |
| V18 finite transaction reservation comparisons | 2 failures | 2 failures |
| V18 independent-chain controls | 2/2 | 2/2 |
| V42 last candidate near and far from shore | 2/2 | 2/2 |
| A11 turn and straight controls, also in native suite | 2/2 | 2/2 |
| Earlier extended entry runs | 64/64 | 64/64 |
| [S01 two-node TLS](../../doc/project/evidence/model/dtn/verify_tcpcl_tls.py) | 8/8 | 8/8 |
| [S02 TLS wire peer](../../doc/project/evidence/model/dtn/verify_tcpcl_tls_peer.py) | 8/8 | 8/8 |
| [S03 contact refusal](../../tests/protocol/dtn/check-tcpcl-contact-refusal) | 3/3 | 3/3 |

OMNeT++ 6.5.0 loaded the matching debug and release INET libraries from
INET 4.8.0 OSG at `d32fbda9`. Each native path
ran separately through `tests/run-test` with its corresponding `MODE`.
A pass requires exit zero, the named fixture pass, aggregate pass and
zero skips. Each path counts once per mode on the final libraries.

For the extended check, a temporary copy of the unchanged Class A entry
fixture selected seeds 0–31 instead of 0–4, runs 0–63 instead of 0–9
and required 64 successful runs. The sweep includes the original seeds.

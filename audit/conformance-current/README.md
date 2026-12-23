# ARDORA conformance verification

**150 of 178 requirements are covered within scope.** Another 21 have
partial evidence, six are outside the selected profile and one needs
licensed source text. All 404 native fixtures and 19 supplemental DTN
cases passed in each build mode.

The [terrestrial reuse review](terrestrial-reuse.md) exercises all 69
first draws. The last triggers a retry. V42 remains partial. Together
with the AIS and ASM timing checks, **six strict comparisons fail per
mode**. All six observed-value controls pass.

The [ASM follow-up](asm-startup-load.md) verifies that two senders can
share a session ID without mixing their payloads. It also checks a
three-slot burst across the load window boundary. V11 remains partial
and V13 remains covered within scope.

The [24-item review](round24.md) resolves both previously failing Class B SO
comparisons and the missing DTN reception report. The [boundary follow-up](boundaries.md)
narrows the AIS state change to a single tick and checks queued ASM
traffic with one and two channels. The [24 decisions](round24.csv),
[22 fixture reviews](round24-review.csv) and [assertion groups](round24-groups.csv)
explain the evidence and its limits. Of the 147 prioritized selections,
126 are covered and 21 remain partial.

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
The separate equal-probability question in A21 remains open.

## Coverage and priorities

Splitting J08 into timing and symbol values changes the total from
177 to 178. The prior status column preserves the original assessment,
including the parent assessment for both parts of J08. Coverage decisions
are identical in the two build modes.

| Coverage | Before entry follow-up | After entry follow-up | After initial P1 review | Current |
|---|---:|---:|---:|---:|
| Covered within scope | 18 | 20 | 24 | 150 |
| Partially covered | 151 | 149 | 145 | 21 |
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
V64 has two-code radio evidence and a separate four-preamble experiment
that searches 25 frequency bins. Four-system radio acquisition remains open.

**NMEA.** No licensed NMEA 0183 v4.30 sentence definitions were found
in the available standards archives or connected Drive. The
[publisher's page](https://www.nmea.org/nmea-0183.html) describes paid
access. U01 remains unresolved. Fixtures 095 and 096 exercise local VDM
and VDO vectors. Licensed text is needed to adjudicate multipart IDs,
split limits, fill bits and checksums. No purchase was made.

## Execution evidence

The [fixture index](tests.csv) maps numeric IDs to repository paths,
SHA-256 digests, selectors, post-run commands and results. Its comparison
column covers the fixture file itself. A shared helper can also change the
behavior of an unchanged file. A fixture selection can contain multiple
runs. The last full replay includes all ten migration runs. The boundary
follow-up reran six affected fixtures and the ASM follow-up reran all
13 fixtures using the shared access helper in both modes. The terrestrial
review reran all 12 fixtures using the autonomous fixture or helper. Other results
carry forward from the full replay. The extended
entry sweep is a historical result. The three supplementary DTN checks
were repeated separately. TLS uses the delivery probe with both plaintext
traces disabled.

| Selection | Debug | Release |
|---|---:|---:|
| Current native fixtures | 404/404 | 404/404 |
| [A23 separate comparisons](check-a23) | 2/2 | 2/2 |
| [A02 and V18 strict comparisons](check-boundary) | 5 failures | 5 failures |
| A02 and V18 observed-value controls | 5/5 | 5/5 |
| [V42 last candidate without retry](check-boundary) | 1 failure | 1 failure |
| V42 observed retry control | 1/1 | 1/1 |
| A11 turn and straight controls, also in native suite | 2/2 | 2/2 |
| Earlier extended entry runs | 64/64 | 64/64 |
| [S01 two-node TLS](../../doc/project/evidence/model/dtn/verify_tcpcl_tls.py) | 8/8 | 8/8 |
| [S02 TLS wire peer](../../doc/project/evidence/model/dtn/verify_tcpcl_tls_peer.py) | 8/8 | 8/8 |
| [S03 contact refusal](../../tests/protocol/dtn/check-tcpcl-contact-refusal) | 3/3 | 3/3 |

OMNeT++ 6.5.0 loaded the matching debug and release INET libraries from
revision `fc85ff9`. Both ARDORA libraries were rebuilt for the A23 and B16 corrections. Each native path
ran separately through `tests/run-test` with its corresponding `MODE`.
A pass requires exit zero, the named fixture pass, aggregate pass and
zero skips. Each path counts once per mode on the final libraries.

For the extended check, a temporary copy of the unchanged Class A entry
fixture selected seeds 0–31 instead of 0–4, runs 0–63 instead of 0–9
and required 64 successful runs. The sweep includes the original seeds.

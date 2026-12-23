# ARDORA black-box conformance recheck

All **377 fixtures passed in both builds** at test revision
`1e8addad3b74b11809cad80af68e9aa373d70330`. The two previously uncovered
requirements now have direct checks. Class A entry follows the announced
slots through the final zero increment (A18). ASM transmission order and
completion identifiers demonstrate priority and FIFO ordering (V66).

The [13 findings](findings.csv) include three high-impact risks. A migration
test assumes the first observed slot is nominal (R01). The entry test
checks the two channels independently (R02). The congestion test derives
its expected transition from the station's own load count (R04). These
are limitations of the tests. No replay failure established a protocol
violation in these three cases.

## How much is covered?

The denominator is the [177 scoped requirements](requirements.csv) from
the [earlier audit](../conformance-full/README.md). Many combine several
roles or conditions. A direct comparison for one role can still leave
the requirement partially covered.

| Coverage within the selected profile | Debug | Release |
|---|---:|---:|
| Covered | 18 | 18 |
| Partially covered | 151 | 151 |
| Covered only indirectly, uncovered or incorrectly tested as a whole | 0 | 0 |
| Outside the selected profile | 7 | 7 |
| Unresolved | 1 | 1 |

The packet models exclude JANUS coding, interleaving, hopping, cargo
and legacy version 3 (J03, J04, J07, J09, J16), ASM coded-bit behavior
(V01) and overlapping coded satellite bulletin detection (V64).
U01 requires the licensed NMEA 0183 v4.30 sentence definitions. The
local checksum and multipart tests cannot resolve that question.

The [fixture index](tests.csv) records a digest, explicit selectors,
postrun commands, execution results and verdicts for each file.
[Progress by directory](progress.md) counts each path once per build.
A selection can run multiple scenarios. A harness default records the
absence of an explicit selector. Passing a selection does not establish
that every possible parameter combination ran.

## What changed?

* **AIS entry.** Class A now wakes for advertised slots, retains an occupied
  slot for the next frame and ends the first-frame chain with zero.
  Repeated late selections can no longer shift the search indefinitely.
  An additional two-second trial exposed a rejected Message 3 at seed 4.
  The mandatory [entry fixture](../../tests/protocol/ais/M13716AisClassAEntry.test)
  now runs seeds 0–4 at both two and ten seconds. It compares actual radio
  frequencies, identity, adjacent opposite-channel starts, kept slots,
  increments and transition to Message 1. Its per-channel window check
  allows any feasible nominal origin. For example, two chains can each
  fit their own windows but require origins more than one nominal increment
  apart. Table 16 requires the offset between the two origins as well.
* **Related controls.** The binary Message 8 test uses the new carrier
  and an encoded rate of turn of 58 to preserve the oversize fallback.
  The migration test derives retained slots from observed reservations.
  The synchronization timing control uses the nominal selection window.
  The AIS admission test requires actual transmission after denial.
* **Release checks.** 785 comparisons in 64 fixtures moved from debug
  assertions to explicit failure checks. The remaining even-length
  assertion in the AIS hex helper is an internal input invariant.
  The observation-format fixture now exercises both additional timestamp
  precisions. A passing feature-disabled branch still gives no evidence
  for that feature (R11).
* **JANUS.** The signal trace checks consecutive 32-chip preamble and
  144-chip data intervals. Timing cannot establish symbol content.
  Independent lifetime witnesses for the queued packet and timer must
  expire during MAC deletion.
* **VDES.** Equal data bytes injected on the two terrestrial bulletin
  frequencies must be rejected and the data-channel control delivered.
  This exercises receive indications without claiming malformed RF.
  The five satellite short-uplink runs check actual reply arrival or
  timeout, request order, endpoints and distinct bytes.

## Reading the evidence

The [adjudicated groups](groups.csv) contain 372 effective, 191 partial,
18 indirect, two ineffective and two overrestrictive judgments in each
build. These 585 groups include local and model checks. The 397
[independent cross-review groups](cross-review.csv) often combine several
claims. Adding the two counts would double-count the same tests.
Group IDs are local to this review. A peer reference in the contribution
column identifies evidence for the same requirement. Different roles and
boundaries complement one another. The JANUS timing comparisons overlap.
No removal is recommended solely because two groups reference one clause.

The reviewers worked from frozen test files, test helpers and standards.
They had no implementation input. The AIS production correction was
separate. Two Sol reviewers used medium effort for primary and standards
work. A Terra reviewer used high effort and returned independent judgments
before seeing the primary evidence. Batches advanced to the final test
revision by rechecking changed fixtures and their shared helpers.
The coordinator reconciled the scope and split additional claims for
124, 153, 332 and 373. The ten material differences were resolved as follows.

| Fixture | Decision |
|---|---|
| 101 | Keep retirement evidence and flag the observed-slot anchor separately. M.1371-6 A2-3.3.5.5.1 refers to the associated nominal slot. |
| 124 | Credit state and source transitions. The 10 µs regression tolerance is tighter than A6-4.3.1.1.1's three-bit bound around a rolling mean. |
| 116 | Credit exact same-channel chains. Keep joint nominal selection partial. |
| 127 | Count the reported occupancy as a proxy and the transmitted cadence separately. |
| 105 | Credit actual RF termination within the announced allocation. |
| 002 and 344 | Separate disabled-feature acceptance from enabled comparisons. |
| 353 | Credit literal codec vectors independently of live forwarding. Preserve unsupported indefinite and combined-status cases. |
| 332 | Credit timing and mode. A 500-byte length comparison cannot ensure byte equality. |
| 327 | Credit the observed retirement and recovery separately from the scripted equipment conflict. |
| 148 | The probability helper establishes state transitions. Fixture 147 supplies the on-air selection evidence. |

## Execution evidence

Both model libraries were rebuilt. Each selected path ran through
`tests/run-test` with `MODE=debug` and `MODE=release`. A pass requires
zero exit status, the named fixture pass, aggregate pass and zero skips.
All affected consumers of changed test helpers were verified with the
final versions. Earlier failures and intermediate reruns are excluded
from the 754 final selections.

| Supplement | Debug passes | Release passes | What it adds |
|---|---:|---:|---|
| [S01 TLS](../../doc/project/evidence/model/dtn/verify_tcpcl_tls.py) | 8 | 8 | Mutual TLS, policy, trust and node identity |
| [S02 TLS wire peer](../../doc/project/evidence/model/dtn/verify_tcpcl_tls_peer.py) | 8 | 8 | Active and passive peers, wrong certificate, session and cleartext |
| [S03 contact refusal](../../tests/protocol/dtn/check-tcpcl-contact-refusal) | 3 | 3 | Strict contact and refusal controls |

The supplementary checks are outside the 377 native paths. S01 and S02
supply T03 evidence. Transport closure on every negotiation failure still
needs an explicit observation. The [remediation log](../../plan/pending/conformance-remediation.md)
retains the earlier failure records for comparison.

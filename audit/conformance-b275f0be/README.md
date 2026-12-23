# ARDORA conformance review of snapshot b275f0be

**All 375 native fixtures passed in debug and release.** That is 750 distinct
fixture and build combinations. Both builds also passed eight native TLS
controls and eight external peer scenarios. These 32 supplementary executions
are separate from the native totals.

Passing the suite does not establish full standards coverage. Of the 176
requirements tracked since the [original audit](../conformance-6882c219/README.md),
153 have direct evidence for some conditions with others still open. Four
requirements lose their only applicable comparisons in release.

## What changed

| Priority | Observed result | Boundary |
|---|---|---|
| TCPCL regressions | [All 32 cases](../../tests/protocol/dtn/BundleTcpSession.test) pass. Cases 27 and 29 observe FIN on a missing contact header in each role. Case 28 observes two refusals for one rejected transfer. | A refusal during a partially written segment remains untested. |
| AIS entry and VDE continuation | [Six entry runs](../../tests/protocol/ais/M13716AisEntrySelection.test) force three nominal starts and match both interval edges to physical transmission. [Continuation run 6](../../tests/protocol/vdes/M20922VdeTerContinuation.test) consumes the future grant with a competitor. The shore itself denies renewal with EDN 3 and the competitor delivers 700 bytes. | Randomized entry is opt-in. The edge cases do not measure a distribution. EDN 3 is an allowed allocation outcome. |
| TCPCL negotiation and retries | The [external peer](../../doc/project/evidence/model/dtn/verify_tcpcl_tls_peer.py) observes TLS before session initiation and checks Contact Failure bytes in each role when TLS is declined. [Seven active-open runs](../../tests/protocol/dtn/BundleTcpReconnect.test) cover default refusal, recovery, retry budget and delays of 1, 2, 4, 8, 16, 32 and 60 s. | The retry budget defaults to zero. The initial delay and cap are model choices. Reporting after a final forwarding decision is distinct from a TCP reset. |
| F14 and F17 | [Payload vectors](../../tests/protocol/ais/M13716AisAddressedPayloads.test) and [eight addressed scenarios](../../tests/protocol/ais/M13716AisAddressedService.test) exercise Messages 6/7 and 12/13. [32 polls](../../tests/protocol/ais/M13716AisInterrogation.test) and [two busy cases](../../tests/protocol/ais/M13716AisInterrogationBusyRetry.test) exercise Message 15. | Three retries are fixed, with the SO exception. Both static parts are enabled here. The exact two-part schedule is a profile choice. |
| F16, F19 and F20 | [JANUS](../../doc/project/evidence/model/janus/coverage.md#physical-layer-exclusion-f16) and [VDES](../../doc/project/evidence/model/vdes/coverage.md#physical-layer-exclusions-f19-and-f20) now declare the packet-level boundary. | No credit for coding, interleaving, hopping, scrambling or spread-waveform detection without independent observations. |

The [remediation record](../../plan/pending/conformance-remediation.md)
accounts for all 41 original findings. **37 have passing checks in the
selected profiles**. The four documented exclusions are the three waveform
findings and F40, a Class A message-size case in a Class B SO configuration.
These findings and the 176 requirements have different denominators.

## Requirement coverage

The [requirement ledger](requirements.csv) retains the original IDs, roles
and clauses. It incorporates the [135 partial comparisons](../../plan/pending/conformance-partial-review.md)
and separately reassesses the other 41 rows. The scope is the original
inventory, which is not an exhaustive catalogue of every maritime standard.

| Status | Debug | Release |
|---|---:|---:|
| Covered within stated scope | 6 | 5 |
| Partially covered | 153 | 153 |
| Covered only indirectly | 6 | 3 |
| Uncovered | 2 | 6 |
| Outside the selected profile | 8 | 8 |
| Unresolved | 1 | 1 |
| **Total** | **176** | **176** |

A35 and J06 have no direct or indirect evidence for the stated condition.
A35 concerns a Class B CS receiver acknowledging safety traffic under
contention. The automatic peer in AS3 is a shore station. J06 concerns
wake tones and the gap before the preamble. The private experiment uses
a reservation without an observable tone trace. U01 still lacks a governing
NMEA edition. The excluded IDs are J03–J05, J07, J09, J16, V01 and V64.

The release-only losses are A52, V09, V10 and V65. The comparisons in
[AIS access state](../../tests/protocol/ais/M13716AisRatdmaState.test),
[ASM access](../../tests/protocol/vdes/AsmAccessTestSupport.h#L236) and
[terrestrial slot maps](../../tests/protocol/vdes/M20922VdeTerSlotMap.test)
use debug assertions. A52, V09 and V10 provide proxy evidence even in
debug. V65 directly checks three configured maps. V04 now has a
[release-active channel comparison](../../tests/protocol/vdes/AsmMitdmaTestSupport.h#L208).
V13 infers occupancy through measured quiet times in both modes.

## Effectiveness and independence

The [per-file inventory](native-results.csv) reconciles every fixture with
the [371-fixture snapshot](../conformance-follow-up/README.md). Four bodies
changed, four were added and 367 are byte-identical. Ten of those 367
include the revised terrestrial session helper. Reviewers checked those
ten alongside the eight new or revised bodies and the TLS evidence.

The [41 current assertion groups](groups.csv) contain **30 effective,
eight partial and three indirect** checks in each build. These totals
describe the reviewed changes and affected paths. They are separate from
the 41 original findings. A direct ACK byte comparison and a transfer
counter, for example, do not prove the same behavior.

Fresh-context GPT-6.2 Sol and GPT-6.1 Terra reviewers worked from tests,
helpers and standards without implementation access. Standards reviewers
identified the obligations separately. After the first review, the AIS
fixtures gained independent poll expectations, transmit and receive
correlation, per-window busy counts and ACK identity comparisons. Reviewers
checked the resulting inputs again. The implementation and repair work
was separate from these black-box judgments.

This is an incremental independent review. Earlier evidence is retained for
357 unchanged fixtures outside the affected helper. Of those, 197 match
the original fixture and recursively resolved local quoted includes.
Their 341 original groups had 310 effective, 25 partial and six indirect
debug checks. In release 197 were effective, 113 ineffective, 25 partial
and six indirect. These are historical scores. The other 160 use follow-up
evidence. The inventory links earlier groups for traceability. There is
no fresh suite-wide effectiveness percentage. Passing a run does not
upgrade an old assertion or establish that a conditional callback ran.

## Important residual tests

| Groups | Severity | Confidence | Discriminating observation |
|---|---|---|---|
| AS1, AS3 | High | High | Inject the right sequence from a wrong source and to a wrong destination. Require exactly one completion after receipt of the matching ACK. The current callback checks only identity, count and result. |
| I2, BR1 | Medium | Medium | Vary the periodic reporting phase and compare with a no-poll control. Identify distinct occupied candidates within each window. A coincident periodic report could substitute for a reply. |
| TS2, TS3, TR4 | High | High | Require a counted consumer callback and exact payload for every expected delivery. Numeric substrings and conditional callbacks can miss an absent or extra event. |
| TS6 | Medium | High | Correlate a refusal with a partly written segment. Require its completion and no later segment of that transfer. The present refusal arrives after a complete segment. |
| VC2, VS8 | Medium | High | Match every competing and retransmitted fragment to the lane, grant and ordinal. Count and final delivery alone can miss an extra burst. |

## Reproduction and checks

The working tree was based on commit
`d47644ed6c4de569ee37193ace442a0e136575d9`. The [input manifest](inputs.sha256)
pins 698 files including untracked inputs and the external relay. Its SHA-256
is `b275f0be766aa11546ff7d49175cf6a25a520f0ed4fe55d3e132e741122a0787`.
The audit inventory checker matched all 375 native paths on a disposable
Git snapshot of the pinned tests. Every native selection ran separately.
The three strengthened AIS fixtures were rerun in both modes. Separate
explicit selections also confirmed all ten configured runs across
ControlledShortDirections, FragmentLoss and SessionLifecycle in each mode.

Six temporary release controls failed at the expected comparisons. They
shortened the nominal interval, changed the ACK destination, changed the
poll offset, expected nine busy events, changed the cap to 61 seconds and
required a third refusal. The initial temporary entry copy failed to load
its renamed random generator. Only the corrected copy reaching the interval
comparison counts. The isolated TCPCL runner passed cases 27–29 in both modes.

Run from the repository root with matching INET and ARDORA builds. Keep
Python assertions enabled for the supplementary drivers.

```bash
set -eu
sha256sum --quiet -c audit/conformance-b275f0be/inputs.sha256
run=.agents/skills/ardora-simulation/scripts/with-ardora
for mode in debug release; do
    "$run" make MODE="$mode"
    while IFS=, read -r fixture rest; do
        MODE=$mode "$run" tests/run-test "$fixture"
    done < <(tail -n +2 audit/conformance-b275f0be/native-results.csv)
    MODE=$mode "$run" tests/protocol/dtn/check-tcpcl-contact-refusal
    "$run" python3 doc/project/evidence/model/dtn/verify_tcpcl_tls.py --mode "$mode"
    "$run" uv run --with cryptography python3 doc/project/evidence/model/dtn/verify_tcpcl_tls_peer.py --mode "$mode"
done
"$run" make check-project
```

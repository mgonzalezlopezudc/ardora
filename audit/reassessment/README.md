# What the reference candidate tests establish

**The candidate's UDP report test could pass with either forwarding
outcome.** The fixture checked the forwarded payload but erased a
forwarding report, if present, before comparing the set. That matters
when interpreting BPv7 status reports. A handoff to UDP does not show
that a peer accepted the bundle. ARDORA's selected policy reports a
confirmed TCPCL transfer. The [development checks](#development-checks)
now distinguish those events.

The review covers [commit 0e1ff35f](https://github.com/mgonzalezlopezudc/ardora/tree/0e1ff35fd6cc3df61f5194b995539a1619c2627f).
It starts with **every requirement citing a changed fixture, script or
dependency** since the decisions at `ae4dd94f`. We examined the unchanged
support for those requirements too. The review found direct evidence for
53 selected claims and identified a material limit on the inference for
49. Neither category assigns a new certification grade.

| Profile | Direct | Bounded | Total |
|---|---:|---:|---:|
| ITU-R M.1371-6, AIS | 4 | 6 | 10 |
| ITU-R M.2092-2, VDES | 26 | 32 | 58 |
| RFC 9171, BPv7 | 15 | 7 | 22 |
| RFC 9174, TCPCLv4 | 8 | 4 | 12 |

## How to read the evidence

1. Start with [requirements.csv](requirements.csv). The clause and
   obligation describe the trigger, alternatives and expected behavior.
   **Direct** means the combined evidence discriminates the stated
   behavior within the selected profile. **Bounded** means the conclusion
   needs the qualification in the final column. Some limits apply only
   to one operating condition or part of the obligation.
2. Follow the group IDs into [groups.csv](groups.csv). For example,
   `165.5` is the fifth group in evidence file 165. The observation
   column describes the stimulus, comparison and failure path.
   Relevance distinguishes standard obligations from local choices.
   Severity estimates the consequence of relying on the comparison
   beyond its scope. Confidence concerns the source interpretation.
3. Find the path in [files.csv](files.csv). Line numbers refer to the
   candidate revision. A bare number refers to the fixture and named
   helpers have their own ranges. Use `git show 0e1ff35f:path` to see
   the corresponding version. The Cited column in the requirement
   table preserves the original references. Groups also includes
   support found in other files and excludes unrelated checks.

The 159 files include 100 changed inputs and 59 supporting files.
Of the 380 groups, 232 have effective comparisons for their narrow
claims, 133 are partial, 14 rely on an indirect observation and one is
ineffective. Debug and release classifications agree for these selected
groups. An effective comparison can still leave a broader obligation
open, particularly when it checks an optional mode or a configured
choice. Multiple groups may depend on the same helper or radio run.

## How the groups change the conclusion

* **AIS.** Group 106.1 correlated a Message 8 payload with the announced
  start and span while accepting the channel reported by the MAC.
  Group 117.2 independently decodes RF levels and follows transmission
  announcements on the same channel for position traffic. That additional
  evidence supports A47 for the position case. It cannot settle the
  payload frequency of the separate binary service. For A20, group
  101.2 supplies the peer observations of migrating reservations that
  a stable cadence check alone lacks.
* **ASM.** Groups 246.1 and 392.3 overlap at the inclusive probability
  boundary. The latter adds reservations learned over the radio, while
  246.3 follows fallback tiers to the actual transmission. The map
  comparisons in 323.1 and 323.2 explain candidate eligibility without
  establishing a departure. The count of eight candidates still limits
  the probability comparison.
* **VDE.** The uplink history in 278.1 and 278.2 covers 200 allocated
  positions, including silent ones. The downlink masks in 255 concern
  three subframes. Substituting one history for the other would change
  both the missing-feedback trigger and what the sender must do.
  Groups 405.2 and 405.3 supply direct evidence of interference on
  specific links. They also show why V55 remains partial. Satisfying
  the flux mask alone did not protect the weakest receivers.
* **BPv7.** Group 166.1 checked the incremented count. The two-relay
  comparison in 165.5 also constrains the unchanged limit. In contrast,
  170.2 contributed no evidence about the presence of a UDP forwarding
  report. The TCP reconnection comparison in 177.2 belongs to a different
  transport. A failed transfer does not by itself establish the decision
  to abandon all attempts under RFC 9171 §5.4.
* **TCPCL.** Groups 179.3 and 179.9 distinguish unknown critical session
  extensions from unknown critical transfer extensions. One ends the
  session and the other refuses a transfer. S02.2 distinguishes a bad
  certificate identity from an inconsistent identity inside an established
  TLS session. S02.3 checks a successful encrypted exchange with an
  independent peer.

## Development checks

These changes follow the review and do not alter its frozen counts.

| Area | Discriminating check added |
|---|---|
| AIS | Compare payload RF frequency with the ITDMA announcement and test the first slowed gap after 320 s. Limit retiring slots to the transition frame. |
| BPv7 | Require the original Hop Limit alongside the new count. For UDP require zero generated forwarding reports and no such report on the wire. Retain the positive TCPCL case. |
| Scheduled contacts | Compare the initial and recovery views of the same bundle at the relay and source one tick before and after the first expired millisecond. |
| ASM | Observe the actual Message 7 Link ID, slot, source and duration. Delay the first AIS shore report and test both unused increment codes. Count the interfering burst and every ordinary departure after chain interruption. |
| VDE-TER | Check the complete Link 17 block length and CRC independently of the padding loop. Require clear ACK history when requesting a rate change. |
| VDE-SAT | Use valid and single-bit CRC-damaged vectors at the correct length for each link. Require positive received power on clear timing paths. |
| JANUS | Send the same text under 640 ms and 800 ms reservations. Verify that the extra reservation does not extend the cargo. |

The [working comparison](../qualification/changes.csv) also flags A06,
A56, B21, J09, V15, V17 and V18 because these edits touch shared evidence.
The extended tests keep the existing scope for slot termination, access
allowance, default reporting, quiet time and chain structure. J09 gains
a longer-reservation control. The new [feedback study](../coexistence/README.md)
uses ideal observations from selected receivers, so it cannot close V55.

### Local regression results

On 29 December 2026, all 444 native fixtures passed in both debug and
release with OMNeT++ 6.5.0 and INET 4.8.0. These totals count each
fixture once per build across the full run and targeted reruns.
We repeated the affected terrestrial and satellite cases after the
shared helpers and grant timing changed. The first debug run of the
feedback fixture had generated 240 trials before the checker began
requiring 243. It failed the completeness check. Regenerating the
fixture with all three boundary cases produced identical traces in
both builds, matching the isolated [feedback experiment](../coexistence/README.md).

The [hosted checks](../../RELEASES.md) apply to the earlier 443-fixture
candidate. The additional fixture and strengthened checks belong to
the development tree.

## Reproduction and limits

Run `python3 audit/reassessment/check.py` from a checkout containing
the candidate commit. The check reconstructs the selection from the
frozen registers and verifies the links in both directions. The native
inventory comparison used 157 exact paths. S01 and S02 are separate
Python scripts. Neither an inventory match nor a test pass establishes
the correctness of an expected value.

Two independent standards readers worked from primary text, roles and
clause anchors before seeing fixture results. Seven separate fixture
readers worked from the frozen tests, test helpers and primary text in
19 batches. Both assignments used `gpt-6.2-sol` at medium effort.
The coordinator reconciled the claims across groups and checked disputed
profile assumptions against implementation and primary text. These are
source assessments. The [qualification record](../qualification/README.md)
documents actual executions of the frozen revision. The other 76
requirements keep their [historical decisions](../conformance-current/requirements.csv).

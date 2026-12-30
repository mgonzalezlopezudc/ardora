# Evidence for the 290 directly applicable decisions

For subsequent changes and evidence by source decision, see the
[conformance campaign](../campaign/README.md). The counts below refer to the original review.

**Resolved in the current AIS scheduler.** The [follow-up verification](../../evidence/model/ais/results.md#broadcast-priority)
records the correction and nine permanent regression cases. The findings
and run records below describe the earlier build. Subsequent
[silent mode and UTC checks](../../evidence/model/ais/results.md#silent-mode-and-utc-inquiries)
address I2C-032 and A7E-194–195. The broader four-mode review remains open.
The [garbled-slot experiment](../../evidence/model/ais/results.md#garbled-slots)
covers I2D-065 and the ordinary station behavior of I2D-066.

A Class A peer received a binary broadcast before a higher-priority
safety message submitted at the same simulation time. The new
[priority probe](BroadcastOrder.test) reproduced this in debug and
release. All ten existing fixtures passed. Read the [assessment](assessment.csv)
to see the inspected code, the comparison that could fail and the next
test for each group.

## What was assessed

The selection comprised the 290 entries originally marked `applicable` in the
[scope assessment](../../evidence/standard/inventory/applicability.csv).
It excludes already linked decisions and conditional services. VDES has
no entries in this selection. Search for a decision ID in the
[source inventory](../../evidence/standard/inventory/README.md) to
recover its edition, role, trigger, force and exceptions.

| Protocol | Bounded evidence | Partial evidence | Static inspection | Scope boundary | Priority gap | Decisions |
|---|---:|---:|---:|---:|---:|---:|
| AIS | 54 | 90 | 58 | 16 | 2 | 220 |
| BPv7 | 35 | 4 | 7 | 6 | 0 | 52 |
| JANUS | 13 | 5 | 0 | 0 | 0 | 18 |
| Total | 102 | 99 | 65 | 22 | 2 | 290 |

The counts assign each decision to one of 70 groups with a shared
observation. They describe the evidence available for that group.
A comparison can constrain several decisions at once without isolating
each one's contribution. These totals cannot establish a compliance rate.

- **Bounded** means a comparison would detect a change to the stated
  observable for the sampled inputs. The 18 groups include the literal
  JANUS frequency sequence and the BPv7 unknown-flag vectors.
- **Partial** means the 24 groups have a related comparison that leaves
  part of the stated behavior open. For example, a correct RF start can
  coexist with an incorrect power-off time.
- **Static** means the 18 groups have a code path to inspect, with no
  direct comparison credited from this selection. Other fixtures may
  provide evidence. Check the [fixture ledger](../check-fixtures.csv)
  before writing a new test.
- **Boundary** means the 9 groups depend on a role, interface or policy
  whose inclusion needs confirmation. These findings qualify the initial
  scope assessment. Keep the IDs visible until the profile decision is
  recorded, particularly where a permission controls a subsequent obligation.
- **Priority gap** identifies one group where the implementation selects
  a different queue order from the specified one under the conditions below.

## AIS priority finding

M.1371-6 §A2-3.3.4.2.1 and §A2-4.2.3 specify priority ordering with
first-in, first-out service for ties. Table 44 assigns priority 2 to
Message 14 and priority 4 to Message 8. Lower numbers take precedence.
The [broadcast implementation](../../../../src/ardora/linklayer/ais/AisMacApplications.cc)
builds both types in `submitBroadcast` and appends either to
`applicationRequests` at line 449. At line 588, `tryPlanApplication`
takes the oldest request before selecting RATDMA slots. There is no
priority selection between those steps.

At 132 s a Class A vessel with direct UTC submitted two single-slot
requests in the same event. The peer 500 m away identified the sender
by MMSI and checked the binary application data and safety text. Both
cases used seed 1 and a 142 s limit, with reserved broadcast access off.

| General run | Submitted | Expected at peer | Debug | Release |
|---|---|---|---|---|
| 0, control | 14 then 8 | 14 then 8 | 14 then 8 | 14 then 8 |
| 1 | 8 then 14 | 14 then 8 | 8 then 14 | 8 then 14 |

Both failures occurred at peer finalization on the order comparison.
Both payloads arrived. The observation establishes delivery order for
this pair. It does not measure delay, equal-priority ties or preemption
of traffic already committed to a slot.

Select the highest-priority eligible request before planning, preserving
submission order within each priority. Keep per-request deadlines and
committed reservations intact. To check the correction, repeat the probe
and extend it to three pending requests, 8a, 8b and 14. Require 14, 8a,
8b and then reverse the order of the two binary submissions.

## Decisions that deserve attention first

| Priority and confidence | Decision and consequence | Discriminating observation |
|---|---|---|
| High impact, medium confidence | I2C-032. A quiet reporting interval might leave service replies enabled. Quiet operation alone cannot establish silent mode. | During explicit silence, prove reception at the application and monitor every RF transmission, including automatic replies. Repeat after returning to autonomous operation. |
| High impact, high confidence | I2C-056 and I2C-068. The broadcast planner can delay safety traffic behind an earlier binary request. The peer observed this order in both builds. | Supply two equal-priority messages and a higher-priority safety message before the same eligible slot. Identify the three transmitted payloads in order. |
| Medium impact, high confidence | A7E-194 and A7E-195. The typed AIS decoder has no Message 10 or 11 case. A Message 15 poll cannot exercise the UTC service. | Confirm mobile UTC service scope, then check a request and response on channel B with an unsolicited-response control. Preserve the limited base station exception. |
| Medium impact, high confidence | BP4-102 to BP4-104. The lifetime override is optional. Its preservation and residence rules apply when a node actually selects it. | If enabled, compare the local deadline with the original lifetime bytes forwarded to a second node. |
| Medium impact, high confidence | J2-081 and J2-082. Sampled adaptive sensing leaves the full backoff sequence open. | Compare the busy-window history through give-up at two bandwidths. Distinguish reference chip duration from the optional symbol multiplier. |

Impact ranks the consequence of missing the behavior. Confidence concerns
the evidence for each finding. A missing interface in an inspected path does not
establish a violation by an unclaimed station role.

## Execution and reproducibility

The [run record](runs.csv) lists ten existing fixtures followed by
the two priority cases. All 108 existing cases per mode passed, including
the single-run codec probes. The separate JANUS invalid multiplier
diagnostic is additional to those ranges. The checks use runtime
exceptions, literal byte or symbol comparisons and fixture output
requirements that remain active in release. The Class A entry fixture
calls `ClassAReportingProbe.h` for sustained reporting in its extended
runs. It does not execute that comparison for the short runs.

The working tree was based on `ea273063` with local AIS and JANUS changes.
The [input digests](inputs.sha256) identify the inspected paths, helpers
and prebuilt ARDORA libraries. OMNeT++ 6.5.0 loaded INET 4.8.0
(`d32fbda99f`, OSG build). An earlier release execution crossed a library
replacement. The recorded runs use the repeated selection with the
identified binaries. Source inspection and binary execution provide
separate evidence because this review did not rebuild the libraries.

With the [matched environment](../../../../COMPATIBILITY.md) active, run
from the repository root in Bash. Preserve the fixture defaults, including
the seed selections and scenario limits.

```bash
set -e
audit=doc/project/audit/direct-requirements
sha256sum --check "$audit/inputs.sha256"
mapfile -t fixtures < <(grep '^tests/' "$audit/runs.csv" | cut -d, -f1)
for mode in debug release; do
    MODE="$mode" tests/run-test --jobs 3 "${fixtures[@]}"
done
sha256sum --check "$audit/inputs.sha256"
```

Run the diagnostic separately. On the original build each command failed with one successful control and
`Expected 14 8, received [8 14 ]` in run 1. Check that specific error
before interpreting a failure.

```bash
MODE=debug tests/run-test doc/project/audit/direct-requirements/BroadcastOrder.test
MODE=release tests/run-test doc/project/audit/direct-requirements/BroadcastOrder.test
```

Use the fixture hashes in the run record when comparing a later checkout.
A changed input calls for a new observation before carrying the result
forward. The public project check verifies the decision partition and
references. It does not run the simulations or judge semantic coverage.

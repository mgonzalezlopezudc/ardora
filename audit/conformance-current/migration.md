# AIS reservation recovery and P1 reassessment

**The receiver now decodes all four previously missed reports.** A separate
scheduler investigation followed the [black-box failure at a54d7101](p1.md).
The pass criterion remains the slot and channel observed by another station.
The implementation details below explain the correction. They supply no
additional credit in the [requirements ledger](requirements.csv).

## What the neighbor heard

ITU-R M.1371-6 Annex 2 §3.3.5.5 and Tables 13 and 20 distinguish two
promises in an incremental time division multiple access (ITDMA) report.
The increment announces a later transmission on the same channel.
The keep flag also reserves the present slot one frame later. A frame
contains 2,250 slots. Channel A uses 161.975 MHz and B uses 162.025 MHz.

| Run | Channel | Keep sent | Repeat due | Peer decoded at the repeat |
|---|---|---:|---:|---|
| 4 | A | 15065 | 17315 | Renewal offset 2248 |
| 4 | B | 14399 | 16649 | Timeout 1 |
| 5 | B | 16639 | 18889 | Timeout 1 |
| 5 | B | 16949 | 19199 | Renewal offset 2247 |

For example, the increment in slot 15065 points to 15218. The same
message reserves 17315. The receiver saw both. The table records a
diagnostic replay with the observation log extended to the simulation
end. The [native fixture](../../tests/protocol/ais/M13716AisAutonomousReservationMigration.test)
derives expected slots from decoded messages so it can also check other
random selections.

## Why the scheduler missed the reports

* **Expired reservation.** The scheduler discarded the current slot when
  its previous countdown expired, even after transmitting a fresh keep.
  Recording the keep independently restored three of the four reports.
* **Frame length.** In slot 19199, the selected renewal offset produced
  229 encoded bits. The 8-bit ramp, 14-bit propagation allowance and
  6-bit jitter allowance brought the total to 257 bits in a 256-bit slot.
  The scheduler now tries other eligible offsets in the same selection
  interval. On first use of an offset, it can also choose another legal
  timeout from 3 through 7 before advertising it. This restored the later
  report in slot 19788 of run 4. An advertised countdown stays fixed.
  These alternatives apply to migrated Class A reservations. The radio
  still rejects an oversized frame if no usable encoding exists.
* **Superseded slot.** At 30-second Class B reporting intervals, a new
  allocation can replace the same phase on the same channel. A faster
  Class A schedule can also leave the old slot outside its narrower
  selection interval. A kept slot then carries one final release.
  In runs 7 and 9, channel B keeps slot 19216 and releases it in 21466.
  Run 7 places that release between the two channels' last migration
  reports, at 21433 and 21512. Waiting for both channels would miss it.

The [MAC](../../src/ardora/linklayer/ais/AisMac.cc) commits reservations
after transmission succeeds. The test checks a final release by decoding
a self-organized time division multiple access (SOTDMA) report with zero
timeout and zero offset. It excludes only such releases from the ongoing
cadence comparison.

## Recovery cases

The vessel slows at 140 s. The configured hold delays the change from
two-second to ten-second reports until 320 s. The table measures the
duration of that slower schedule from 320 s.

| Run | Seed | Slow schedule | Speed restored at | New interval | First recovery keep |
|---|---:|---:|---:|---:|---|
| 4 | 1 | 60 s | 380 s | 2 s | A |
| 5 | 1 | 120 s | 440 s | 2 s | A |
| 6 | 0 | 180 s | 500 s | 2 s | A |
| 7 | 2 | 185 s | 505 s | 2 s | B |
| 8 | 0 | 180 s | 500 s | 6 s | A |
| 9 | 2 | 185 s | 505 s | 6 s | B |

All six runs check the earlier 28 reservations against retention and
release. Six positions must fit one feasible origin on alternating
channels. With seed 0, the first new keep precedes the earliest slot
inferred from the preceding frame. It establishes the origin. On return
to faster reporting, the receiver checks increments and repeats on both
channels, observable SOTDMA replacement offsets, speed, alternation and
report gaps. Runs 0–3 retain the sustained slowdown, Class B changes,
congestion and low-rate controls. The 15-second Class B case counts the
first keep on the opposite channel and two increment targets as three
new allocations. The 30-second case checks explicit release on both
channels.

The [Class B course-change control](../../tests/protocol/ais/M13716AisClassBSoCourseChange.test)
also exposed a counting error in the original test. In run 2, the
ship kept slot 22716 and explicitly released slot 24966 at 665.76 s.
Counting that release as a scheduled report produced a 3.867 s gap.
The two regular reports at 664.88 and 669.627 s were 4.747 s apart.
The test now requires every recovery keep on its original channel,
checks the first anchor’s release and excludes just that verified
release from the cadence check. The window starts five seconds earlier
and requires twelve regular reports instead of ten.

## Sensitivity to missing reports

A temporary release build of the observer removed one decoded report
from the slot lookup immediately before checking the incremental
allocations. The recorded cadence and ship transmission events stayed
intact. The unmodified control passed. All nine omissions failed with
the missing slot in the diagnostic.

| Run | Slots removed individually | Comparison that failed |
|---|---|---|
| 1 | 15000 | First opposite-channel keep |
| 2 | 13964, 14988 | Explicit release on each channel |
| 4 | 16649, 17315 | Same-channel repeats |
| 4 | 19788 | SOTDMA replacement announced in 17537 |
| 5 | 18889, 19199 | Same-channel repeats |
| 7 | 21466 | Final release between the two channels’ last migration reports |

These checks demonstrate that the observer can detect each omission.
Removing a lookup entry does not simulate a radio outage.

## What the twelve priority tests establish

The [original observations](p1.md#other-checks) identify each fixture
and run. Four requirements now have direct evidence across the selected
behavior. Eight have a remaining gap. These decisions apply equally to
debug and release. A pass in one scenario does not establish a whole
protocol or a probability distribution.

| ID | Coverage | Evidence and remaining limit |
|---|---|---|
| A20 | Partial | The new cases check persistent changes and recovery. The station has no advance knowledge of a temporary change. A one-frame slow schedule cannot prove insertion of temporary reports between existing reservations. |
| A24 | Partial | Both boundaries around the opposite-channel reservation and the selected two-slot burst are checked. Candidate lists alone leave other reuse conditions unverified on air. |
| V06 | Partial | Actual bulletin, AIS and ASM use distinguishes suppression from recovery. Addressed reception and the AIS timeout-zero and fixed reservation distance rules still need separate controls. |
| V54 | Partial | Pair C uplinks avoid the protected range after renewal and reuse it after expiry. Other directions and signaling-channel conflicts still need radio observations. |
| B13 | Partial | Age matches elapsed time through submission to the convergence layer. A delay after submission could expose a stale value at actual conveyance. |
| B14 | Partial | The timestamp cases straddle equality and check deletion reasons. Expiry based solely on a Bundle Age block with zero creation time remains open. |
| B17 | Covered | Reordering, duplication, a missing byte and replay distinguish exact delivery once from premature, duplicate or absent delivery. Internal storage cleanup is outside this observable delivery claim. |
| V34 | Partial | Three consecutive masks and sender retransmissions are observed. Count receiver requests independently through exhaustion for each missing fragment. |
| V35 | Covered | Two omissions allow recovery. Three preserve the original rows up to the configured deadline, then silence the sender until a fresh request. |
| V50 | Covered | Two concurrent uplinks check every bit of the 200-position history, unused positions, rollover, retry bytes and limits 2 and 3. This covers the tested distinct vessels and sessions. |
| J12 | Covered | Interrupting the last nanosecond forces a fresh 352-chip observation. The clear and busy controls test access in the selected Band A profile. |
| J14 | Partial | The radio distinguishes counts 1–3, reset and exhaustion at 8. Helper checks alone cannot show each decision for counts 4–7 on air. |

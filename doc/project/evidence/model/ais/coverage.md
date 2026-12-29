# Terrestrial AIS model coverage

> **Kind:** ledger · **Status:** current · **Seal:** none · **Owns:** — · **Stands on:** [AIS feature map](../../protocol/ais/features.md), [Results](results.md)

| Claim | Protocol evidence |
| --- | --- |
| Exact payload layouts | Independent Annex 7 byte vectors, typed decoding, serialization and packet filtering. [Payload encoding](../../../../../tests/protocol/ais/payload-encoding.md) |
| VHF framing and parallel reception | Independent NRZI and FCS vectors, clean and corrupt links, distinct-channel delivery and overlapping same-channel loss. [VHF framing](../../../../../tests/protocol/ais/vhf-framing.md) |
| Calibrated packet-level GMSK reception | Independent waveform calibration, weak and overlapping links, Class B CS ramp and sensing, own-transmission suppression, and command-driven retuning. [GMSK reception](../../../../../tests/protocol/ais/phy-gmsk-reception.md) |
| Class A position reports and slot protection | Entry, clock synchronization, reservation rollover and comparison of near and far shore reservations. [Autonomous access](../../../../../tests/protocol/ais/class-a-autonomous-access.md) |
| Class A cadence and static messages | Speed thresholds and hold, unavailable navigation fields, transmit-time sampling, heading wrap, supplemental reporting, anchor drag, the extended ITDMA offset to an observed same-channel report, a field-triggered Message 5 with and without a viable slot pair, and startup and daily manufacturer identification. [Class A reporting](../../../../../tests/protocol/ais/class-a-reporting.md) |
| Class B SO | Position report flags, static pair and congestion cadence changes, including four complete qualifying frames and exact 50% and 65% threshold behavior. [Class B SO](../../../../../tests/protocol/ais/class-b-so.md) |
| Autonomous Class A and Class B SO reservation migration | Retained and released old reservations, new same-channel ITDMA keep targets, continued operation on the migrated slots, and a return to low-rate ITDMA. [Radio evidence](../../../../../tests/protocol/ais/autonomous-reservation-migration.md) |
| Class B CS | Initial timing-source hold, fallback, peer adjustment and rolling 60-second phase mean across sample expiry. Fixed state and static pair, channel retention after a blocked Part B, busy candidates, past bursts, per-band minimum and threshold clamp. [Class B CS](../../../../../tests/protocol/ais/class-b-cs.md) |
| Shore synchronization and reservations | Two-channel advertisements, the faster synchronization cadence and its three-minute release, and rejection of an invalid six-slot configuration or decoded advertisement. [Fixed access](../../../../../tests/protocol/ais/shore-fixed-access.md) |
| Shore control and lifecycle | Rate assignment and expiry, regional frequency change, Message 22 region precedence, replacement and expiry, and restart. [Shore control](../../../../../tests/protocol/ais/shore-control.md) |
| Synchronization source changes | UTC and relay priority, source loss and replacement, decoded slot number, Class A semaphore election and return from the two-second cadence. [Synchronization source transitions](../../../../../tests/protocol/ais/synchronization-source-transitions.md) |
| Intentional mobile reuse | [Five priorities, distance ordering and previously reused source](../../../../../tests/protocol/ais/intentional-mobile-slot-reuse.md) |
| Terrestrial group selection | Geographic, profile and ship-type selectors, including a decoded group command beyond 120 NM that leaves autonomous channel use in effect. [Group assignment selectors](../../../../../tests/protocol/ais/group-assignment-selectors.md) |
| Assignment and quiet timers | [Assignment expiry and repeated quiet commands](../../../../../tests/protocol/ais/assignment-timer-interactions.md) |

The cases establish the listed behavior in controlled scalar-radio scenarios.
The model uses scalar RF and spherical proximity calculations with
scenario-supplied geographic positions. The [terrestrial implementation plan](../../../../../plan/done/ais.md)
records the implemented scope and links to its verification.

The received-station count excludes observations outside its time window.
The MAC's peer and recent-reuse maps have no independent age-based cleanup
policy. The fixed populations in the maritime scalability workloads bound
the observed identities. The effect of population churn on retained memory
has not been measured.

## Standalone fixture map

Follow the [features](../../protocol/ais/features.md) to their source statements and the [checks](../../protocol/ais/checks.md) to the expected observations. The rows identify selected cases by zero-based run number. Each is a source review with no new execution verdict. An open row needs further evidence.

| Feature | Check | Fixture | Runs | Evidence boundary |
| --- | --- | --- | --- | --- |
| AIS-F-WIRE | AIS-C-WIRE | [M13716AisAddressedPayloads](../../../../../tests/protocol/ais/M13716AisAddressedPayloads.test) | 0 | Independent vectors for Messages 6, 7, 12, 13 and 15. |
| AIS-F-SERVICE | AIS-C-ADDRESSED | [M13716AisAddressedService](../../../../../tests/protocol/ais/M13716AisAddressedService.test) | 0–15 | Replay the acknowledgment for completed sequence 1 during sequence 2 and verify the retry and final outcome for Messages 6 and 12. |
| AIS-F-SERVICE | AIS-C-ADDRESSED | [M13716AisCsSafetyAck](../../../../../tests/protocol/ais/M13716AisCsSafetyAck.test) | 0–7 | CS replies to Message 12 on both channels under zero, one, three or four busy intervals. |
| AIS-F-SERVICE | AIS-C-POLL | [M13716AisInterrogation](../../../../../tests/protocol/ais/M13716AisInterrogation.test) | 0–71 | Class B SO and CS responses on both channels at two poll times, including no-poll controls. |
| AIS-F-SERVICE | AIS-C-POLL | [M13716AisInterrogationBusyRetry](../../../../../tests/protocol/ais/M13716AisInterrogationBusyRetry.test) | 0–7 | First access interval busy, retry succeeds or remains busy. |
| AIS-F-SERVICE | AIS-C-POLL | [M13716AisPollCollision](../../../../../tests/protocol/ais/M13716AisPollCollision.test) | 0 | Check both polled replies and the exact slot and frequency of the following autonomous position report. |
| AIS-F-WIRE | AIS-C-WIRE | [M13716AisPayloadEncoding](../../../../../tests/protocol/ais/M13716AisPayloadEncoding.test) | 0 | Annex 7 vectors, including Message 23 modes 0 through 2 and interval codes 0 through 11. |
| AIS-F-WIRE | AIS-C-WIRE | [M13716AisVhfFraming](../../../../../tests/protocol/ais/M13716AisVhfFraming.test) | 0 | Check both training phases and reject every single-level change to a fixed NRZI packet. |
| AIS-F-WIRE | AIS-C-WIRE | [M13716AisItdmaAllocationEdges](../../../../../tests/protocol/ais/M13716AisItdmaAllocationEdges.test) | 0–10 | Verify allocation edges including extended offsets 16382 and 16383 with three-slot reservations and subsequent access. |
| AIS-F-WIRE | AIS-C-WIRE | [M13716AisPositionBoundaries](../../../../../tests/protocol/ais/M13716AisPositionBoundaries.test) | 0 | Extreme and unavailable position fields received over the air. |
| AIS-F-WIRE | AIS-C-WIRE | [M13716AisBinary8ShortFrame](../../../../../tests/protocol/ais/M13716AisBinary8ShortFrame.test) | 0 | Encoded binary payload at the single-slot limit. |
| AIS-F-AUTONOMOUS | AIS-C-AUTONOMOUS | [M13716AisClassAEntry](../../../../../tests/protocol/ais/M13716AisClassAEntry.test) | 0–19 | Listen-only period, physical channel switching, three or fifteen kept Message 3 reports per channel, [exact increments and final zero](../../../../../tests/protocol/ais/check-first-frame), then Message 1. Runs 10–19 [follow renewals and shore receptions for one hour](../../../../../tests/protocol/ais/class-a-autonomous-access.md#following-a-position-report-for-an-hour). |
| AIS-F-AUTONOMOUS | AIS-C-AUTONOMOUS | [AisFleetContention](../../../../../tests/protocol/ais/AisFleetContention.test) | 0–2 | Check per-ship cadence and announcements, independent-channel reception and same-channel collision loss during compact fleet entry. [Scenario](../../../../../tests/protocol/ais/fleet-contention.md) |
| AIS-F-AUTONOMOUS | AIS-C-AUTONOMOUS | [M13716AisAutonomousReservationMigration](../../../../../tests/protocol/ais/M13716AisAutonomousReservationMigration.test) | 0–9 | Retention and release against one slow schedule. Runs 4–9 check same-channel keeps, renewals and alternating two- or six-second reports on recovery. |
| AIS-F-AUTONOMOUS | AIS-C-AUTONOMOUS | [M13716AisClassBSoCourseChange](../../../../../tests/protocol/ais/M13716AisClassBSoCourseChange.test) | 0–2 | Straight travel, turn and congestion. Run 2 verifies each recovery keep and the five-second cadence across the old anchor’s final release. |
| AIS-F-AUTONOMOUS | AIS-C-AUTONOMOUS | [M13716AisBinary8MultiSlotRatdma](../../../../../tests/protocol/ais/M13716AisBinary8MultiSlotRatdma.test) | 0–21 | Compare actual RF bounds with the ramp and buffer allowance. Verify decoded reservations and a refusal with only the final and first slots of adjacent frames free. |
| AIS-F-AUTONOMOUS | AIS-C-AUTONOMOUS | [M13716AisBinary8MultiSlotRatdma](../../../../../tests/protocol/ais/M13716AisBinary8MultiSlotRatdma.test) | 16–20 | The reverse channel guard, maximum mobile burst ending at a frame boundary and contiguous candidate blocks. |
| AIS-F-AUTONOMOUS | AIS-C-AUTONOMOUS | [M13716AisEntrySelection](../../../../../tests/protocol/ais/M13716AisEntrySelection.test) | 0–155 | Drive all 75 candidate indices on each channel. Compare selected slots and frequencies with decoded Message 3 radio starts. |
| AIS-F-AUTONOMOUS | AIS-C-AUTONOMOUS | [M13716AisClassAReporting](../../../../../tests/protocol/ais/M13716AisClassAReporting.test) | 0–36 | Check the anchored cadence and extended ITDMA offset against same-channel radio times. Recover Message 3 state and checksum from radio bits across 32 isolated seeds and a shore exchange. |
| AIS-F-AUTONOMOUS | AIS-C-AUTONOMOUS | [M13716AisClassAStaticReport](../../../../../tests/protocol/ais/M13716AisClassAStaticReport.test) | 0–4 | Voyage changes and manufacturer reports after blocked startup or daily access. |
| AIS-F-AUTONOMOUS | AIS-C-AUTONOMOUS | [M13716AisClassBSoSpeedCadence](../../../../../tests/protocol/ais/M13716AisClassBSoSpeedCadence.test) | 0–6 | Check steady intervals on both sides of the 2, 14 and 23 knot boundaries. Lose speed at 800 s and verify 1023 and the three-minute default. |
| AIS-F-AUTONOMOUS | AIS-C-AUTONOMOUS | [M13716AisSotdmaReselection](../../../../../tests/protocol/ais/M13716AisSotdmaReselection.test) | 0–1 | Renewal offset, competing reservations and timeout after reselection. |
| AIS-F-AUTONOMOUS | AIS-C-AUTONOMOUS | [M13716AisClassACourseChange](../../../../../tests/protocol/ais/M13716AisClassACourseChange.test) | 0–8 | Check cadence near 14 and 23 knots, including a 23.1-knot turn with a 229-bit report and a matched straight track. |
| AIS-F-AUTONOMOUS | AIS-C-AUTONOMOUS | [M13716AisClassAAnchorDrag](../../../../../tests/protocol/ais/M13716AisClassAAnchorDrag.test) | 0–4 | Drift direction, speed and reporting cadence at anchor and while moored. |
| AIS-F-AUTONOMOUS | AIS-C-AUTONOMOUS | [M13716AisClassASpeedCadence](../../../../../tests/protocol/ais/M13716AisClassASpeedCadence.test) | 0–5 | Adjacent gaps and cumulative phase at constant speed. After slowdown check the first new gap and limit old-slot releases to the transition frame. |
| AIS-F-AUTONOMOUS | AIS-C-AUTONOMOUS | [M13716AisClassBSoCongestionThreshold](../../../../../tests/protocol/ais/M13716AisClassBSoCongestionThreshold.test) | 0–3 | Four-frame congestion and recovery boundaries. |
| AIS-F-AUTONOMOUS | AIS-C-AUTONOMOUS | [M13716AisClassBSoReporting](../../../../../tests/protocol/ais/M13716AisClassBSoReporting.test) | 0–1 | Compare two Message 24 pairs at shore with and without a reservation on the first Part B slot. |
| AIS-F-AUTONOMOUS | AIS-C-AUTONOMOUS | [M13716AisBinary8ClassBSoAccess](../../../../../tests/protocol/ais/M13716AisBinary8ClassBSoAccess.test) | 0–28 | Compare eligible Class B SO slots for Messages 6, 8, 12 and 14 across six reservation patterns. Verify the callback and text at reception. |
| AIS-F-AUTONOMOUS | AIS-C-AUTONOMOUS | [M13716AisBinary8Fatdma](../../../../../tests/protocol/ais/M13716AisBinary8Fatdma.test) | 0–21 | Check four- and five-slot broadcasts against advertised FATDMA blocks, including a 161-character safety message spanning the minute boundary. |
| AIS-F-AUTONOMOUS | AIS-C-AUTONOMOUS | [M13716AisBinary8Itdma](../../../../../tests/protocol/ais/M13716AisBinary8Itdma.test) | 0–21 | Match announced transmissions to radio levels, payload RF frequency and shore reports, including framing constraints. |
| AIS-F-AUTONOMOUS | AIS-C-AUTONOMOUS | [M13716AisBinary8Itdma](../../../../../tests/protocol/ais/M13716AisBinary8Itdma.test) | 23 | Announced transmissions and framing constraints. |
| AIS-F-AUTONOMOUS | AIS-C-SYNC | [M13716AisSynchronizationSourceSelection](../../../../../tests/protocol/ais/M13716AisSynchronizationSourceSelection.test) | 0–22 | Observe source priority, semaphore cadence and the announced slot on either side of the minute boundary. |
| AIS-F-AUTONOMOUS | AIS-C-SYNC | [M13716AisClassBCsSynchronization](../../../../../tests/protocol/ais/M13716AisClassBCsSynchronization.test) | 0–2 | Synchronization using qualified reports with position. |
| AIS-F-AUTONOMOUS | AIS-C-SYNC | [M13716AisReceivedStationCount](../../../../../tests/protocol/ais/M13716AisReceivedStationCount.test) | 0 | Counts of distinct active and recently heard stations. |
| AIS-F-AUTONOMOUS | AIS-C-SYNC | [M13716AisShoreSynchronization](../../../../../tests/protocol/ais/M13716AisShoreSynchronization.test) | 0 | Change in base station rate and restoration. |
| AIS-F-AUTONOMOUS | AIS-C-SYNC | [M13716AisSynchronizationSourceLoss](../../../../../tests/protocol/ais/M13716AisSynchronizationSourceLoss.test) | 0–11 | Compare decoded Class A synchronization state before, exactly at and after base expiry, then check reacquisition. |
| AIS-F-AUTONOMOUS | AIS-C-REUSE | [M13716AisIntentionalMobileSlotReuse](../../../../../tests/protocol/ais/M13716AisIntentionalMobileSlotReuse.test) | 0–141 | Check candidate membership, four forced choices and the distribution of 128 seeded radio transmissions. |
| AIS-F-AUTONOMOUS | AIS-C-REUSE | [M13716AisLocalReservations](../../../../../tests/protocol/ais/M13716AisLocalReservations.test) | 0–5 | Check locally decoded reservations, exact candidate sets, actual transmissions and shore outcomes for two ships with different views of AIS 1. [Scenario](../../../../../tests/protocol/ais/fleet-contention.md) |
| AIS-F-AUTONOMOUS | AIS-C-REUSE | [M13716AisMixedMobileAllowance](../../../../../tests/protocol/ais/M13716AisMixedMobileAllowance.test) | 0–5 | Check the 20-slot limit, refusal and recovery across Messages 6, 8, 12 and 14. Compare equal-length texts with four and five stuffed bits. |
| AIS-F-AUTONOMOUS | AIS-C-REUSE | [M13716AisUnusedSlotAging](../../../../../tests/protocol/ais/M13716AisUnusedSlotAging.test) | 0 | Slot eligibility before and after three complete unused frames. |
| AIS-F-AUTONOMOUS | AIS-C-REUSE | [M13716AisRatdmaCandidateMaintenance](../../../../../tests/protocol/ais/M13716AisRatdmaCandidateMaintenance.test) | 0–17 | Controlled probability draws and replacement candidates. |
| AIS-F-CARRIER-SENSE | AIS-C-CARRIER-SENSE | [M13716AisClassBCsSensing](../../../../../tests/protocol/ais/M13716AisClassBCsSensing.test) | 0–28 | Compare a decoded Message 20 reservation at candidate 2268 with one outside the interval at 2664 and check actual transmission with no competing energy. |
| AIS-F-CARRIER-SENSE | AIS-C-CARRIER-SENSE | [M13716AisClassBCsReports](../../../../../tests/protocol/ais/M13716AisClassBCsReports.test) | 0–6 | Position and static traffic after listening. |
| AIS-F-CARRIER-SENSE | AIS-C-CARRIER-SENSE | [M13716AisClassBCsThreshold](../../../../../tests/protocol/ais/M13716AisClassBCsThreshold.test) | 0–16 | Check the strict power comparison at both limits and between them, the 60 s minimum expiry, both sensing edges and the actual Message 18 slot. |
| AIS-F-SHORE | AIS-C-SHORE | [M13716AisShoreReservations](../../../../../tests/protocol/ais/M13716AisShoreReservations.test) | 0 | Two-channel announcements alone leave the range boundary open. |
| AIS-F-SHORE | AIS-C-SHORE | [M13716AisPendingShoreReservation](../../../../../tests/protocol/ais/M13716AisPendingShoreReservation.test) | 0–12 | Check single-slot availability, distance, expiry and renewal from the original or a different source. |
| AIS-F-CONTROL | AIS-C-CONTROL | [M13716AisShoreAssignments](../../../../../tests/protocol/ais/M13716AisShoreAssignments.test) | 0 | Rate assignment and timeout. Regional tuning requires a separate control. |
| AIS-F-CONTROL | AIS-C-CONTROL | [M13716AisCrcRejectedCommands](../../../../../tests/protocol/ais/M13716AisCrcRejectedCommands.test) | 0–1 | Corrupt commands and corresponding valid controls. |
| AIS-F-CONTROL | AIS-C-CONTROL | [M13716AisExactSlotAssignment](../../../../../tests/protocol/ais/M13716AisExactSlotAssignment.test) | 0 | Assigned slots and release of obsolete autonomous reservations. |
| AIS-F-CONTROL | AIS-C-CONTROL | [M13716AisClassAAssignmentPrecedence](../../../../../tests/protocol/ais/M13716AisClassAAssignmentPrecedence.test) | 0 | Faster autonomous rate while the assignment is active. |
| AIS-F-CONTROL | AIS-C-CONTROL | [M13716AisClassBSoAssignment](../../../../../tests/protocol/ais/M13716AisClassBSoAssignment.test) | 0 | Assigned cadence while motion changes. |
| AIS-F-CONTROL | AIS-C-GROUP | [M13716AisGroupAssignmentSelectors](../../../../../tests/protocol/ais/M13716AisGroupAssignmentSelectors.test) | 0–8 | Compare geographic and ship selectors. A two-second command changes Class A reporting and leaves both Class B profiles autonomous. |
| AIS-F-CONTROL | AIS-C-GROUP | [M13716AisClassBCsRelativeAssignment](../../../../../tests/protocol/ais/M13716AisClassBCsRelativeAssignment.test) | 0–2 | Relative assignment and return to autonomous reporting. |
| AIS-F-CONTROL | AIS-C-TIMERS | [M13716AisRepeatedQuietCommand](../../../../../tests/protocol/ais/M13716AisRepeatedQuietCommand.test) | 0–3 | Check the original deadline, the polled static pair and six post-quiet position windows. |

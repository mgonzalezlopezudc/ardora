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
| AIS-F-SERVICE | AIS-C-ADDRESSED | [M13716AisAddressedService](../../../../../tests/protocol/ais/M13716AisAddressedService.test) | 0–11 | Addressed transfers, wrong sequence, source and destination, retries and final result after reception. |
| AIS-F-SERVICE | AIS-C-ADDRESSED | [M13716AisCsSafetyAck](../../../../../tests/protocol/ais/M13716AisCsSafetyAck.test) | 0–7 | CS replies to Message 12 on both channels under zero, one, three or four busy intervals. |
| AIS-F-SERVICE | AIS-C-POLL | [M13716AisInterrogation](../../../../../tests/protocol/ais/M13716AisInterrogation.test) | 0–71 | Class B SO and CS responses on both channels at two poll times, including no-poll controls. |
| AIS-F-SERVICE | AIS-C-POLL | [M13716AisInterrogationBusyRetry](../../../../../tests/protocol/ais/M13716AisInterrogationBusyRetry.test) | 0–1 | First access interval busy, retry succeeds or remains busy. |
| AIS-F-WIRE | AIS-C-WIRE | [M13716AisPayloadEncoding](../../../../../tests/protocol/ais/M13716AisPayloadEncoding.test) | 0 | Annex 7 field vectors. |
| AIS-F-WIRE | AIS-C-WIRE | [M13716AisVhfFraming](../../../../../tests/protocol/ais/M13716AisVhfFraming.test) | 0 | NRZI and wrong FCS with intact framing. |
| AIS-F-AUTONOMOUS | AIS-C-AUTONOMOUS | [M13716AisClassAEntry](../../../../../tests/protocol/ais/M13716AisClassAEntry.test) | 0–9 | Listen-only period, physical channel switching, three or fifteen kept Message 3 reports per channel, [exact increments and final zero](../../../../../tests/protocol/ais/check-first-frame), then Message 1. [Both channels share a feasible nominal origin](../../../../../audit/conformance-current/README.md). |
| AIS-F-AUTONOMOUS | AIS-C-AUTONOMOUS | [M13716AisAutonomousReservationMigration](../../../../../tests/protocol/ais/M13716AisAutonomousReservationMigration.test) | 0–9 | Retention and release against one slow schedule. Runs 4–9 check same-channel keeps, renewals and alternating two- or six-second reports on recovery. |
| AIS-F-AUTONOMOUS | AIS-C-AUTONOMOUS | [M13716AisClassBSoCourseChange](../../../../../tests/protocol/ais/M13716AisClassBSoCourseChange.test) | 0–2 | Straight travel, turn and congestion. Run 2 verifies each recovery keep and the five-second cadence across the old anchor’s final release. |
| AIS-F-AUTONOMOUS | AIS-C-AUTONOMOUS | [M13716AisBinary8MultiSlotRatdma](../../../../../tests/protocol/ais/M13716AisBinary8MultiSlotRatdma.test) | 10 | The shore sender excludes both switching guards around a channel B reservation when choosing a two-slot channel A burst. |
| AIS-F-AUTONOMOUS | AIS-C-AUTONOMOUS | [M13716AisEntrySelection](../../../../../tests/protocol/ais/M13716AisEntrySelection.test) | 0–5 | Three nominal starts, both interval edges and actual first and second channel transmissions. |
| AIS-F-AUTONOMOUS | AIS-C-AUTONOMOUS | [M13716AisClassAReporting](../../../../../tests/protocol/ais/M13716AisClassAReporting.test) | 0 | Anchored cadence and ITDMA offset. |
| AIS-F-AUTONOMOUS | AIS-C-AUTONOMOUS | [M13716AisClassAStaticReport](../../../../../tests/protocol/ais/M13716AisClassAStaticReport.test) | 0–1 | Voyage and manufacturer information. |
| AIS-F-AUTONOMOUS | AIS-C-SYNC | [M13716AisSynchronizationSourceSelection](../../../../../tests/protocol/ais/M13716AisSynchronizationSourceSelection.test) | 0–16 | Qualification, ties and source loss. |
| AIS-F-AUTONOMOUS | AIS-C-REUSE | [M13716AisIntentionalMobileSlotReuse](../../../../../tests/protocol/ais/M13716AisIntentionalMobileSlotReuse.test) | 0–5 | Candidate membership and distance order. |
| AIS-F-CARRIER-SENSE | AIS-C-CARRIER-SENSE | [M13716AisClassBCsSensing](../../../../../tests/protocol/ais/M13716AisClassBCsSensing.test) | 0–7 | Scheduled position reports and unscheduled Message 24B after a dimensions change. Check clear, briefly busy and fully occupied access windows. |
| AIS-F-SHORE | AIS-C-SHORE | [M13716AisShoreReservations](../../../../../tests/protocol/ais/M13716AisShoreReservations.test) | 0 | Two-channel announcements alone leave the range boundary open. |
| AIS-F-CONTROL | AIS-C-CONTROL | [M13716AisShoreAssignments](../../../../../tests/protocol/ais/M13716AisShoreAssignments.test) | 0 | Rate assignment and timeout. Regional tuning requires a separate control. |
| AIS-F-CONTROL | AIS-C-GROUP | [M13716AisGroupAssignmentSelectors](../../../../../tests/protocol/ais/M13716AisGroupAssignmentSelectors.test) | 0–7 | Geographic and station selectors. |
| AIS-F-CONTROL | AIS-C-TIMERS | [M13716AisRepeatedQuietCommand](../../../../../tests/protocol/ais/M13716AisRepeatedQuietCommand.test) | 0 | Original deadline after a second command. |

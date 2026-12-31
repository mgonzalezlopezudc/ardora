# AIS slot use, synchronization and reporting qualification

The terrestrial AIS profile uses ITU-R M.1371-6. The checks below
exercise the modeled station behavior by observing received messages,
advertised communication states and RF transmission intervals. Page
numbers in this report refer to the physical PDF page.

## Synchronization hop limits

A2-3.1.1.2 and A2-3.1.1.3 (PDF p. 20) allow one level of indirect
synchronization from UTC or a base station. The distinction matters
when a mobile reports synchronization state 3, which can also describe
the lower-priority mobile-semaphore fallback. It takes both the
transmitted synchronization state and the selected slot phase to tell
which clock the station follows.

[M13716AisSynchronizationHopLimit.test](../../../../../tests/protocol/ais/M13716AisSynchronizationHopLimit.test)
uses two scripted mobile identities, each transmitting with a distinct
phase. The observing Class A station has no direct UTC. In one run the
preferred peer changes from UTC direct (state 0) to UTC indirect
(state 1) and back. The Class A station initially announces UTC indirect,
moves to the second peer's base-relay phase during the downgrade and
returns to the original phase after restoration. In the other run the
preferred peer changes from base direct (state 2) to state 3 and back.
The ship reports state 3 throughout, so the change in the timing of the
ship's RF transmissions identifies the moment it switches to the
competing qualified base relay and again when it switches back.

These runs exercise the receiving station's hop-limit decisions with
explicit on-air states. The upstream state changes are scripted. The
existing [source-selection fixture](../../../../../tests/protocol/ais/M13716AisSynchronizationSourceSelection.test)
also checks acquisition of UTC and base timing, tie-breaking, source
loss and fallback with the onboard UTC configuration held fixed in
each run.

## Slot use and reporting cadence

| Decision | Evidence and scope |
|---|---|
| I2D-065 | [M13716AisGarbledSlot.test](../../../../../tests/protocol/ais/M13716AisGarbledSlot.test) delivers intact and damaged position reports with identical power on each of the two bands. A separate slot-map comparison checks the nearest representable power ratios below and above 16 dB, plus equality. Only the above-threshold undecodable case is Garbled. |
| A6-184 | [M13716AisClassBCsAutonomousSlot.test](../../../../../tests/protocol/ais/M13716AisClassBCsAutonomousSlot.test) decodes outgoing RF packets and checks that every Message 18, 24A and 24B starts 20 bits into its slot and finishes by the next slot boundary. The shore station receives all three autonomous report types. The model's optional application safety broadcast is outside this Class B CS profile. |
| A7L-002 | [M13716AisNominalAssignment.test](../../../../../tests/protocol/ais/M13716AisNominalAssignment.test) observes the addressed Message 16, assigned Message 2, the minimum and maximum nominal rates of two and sixty reports per minute, and an exact 45-slot assignment at fifty reports per minute. [M13716AisClassAAssignmentPrecedence.test](../../../../../tests/protocol/ais/M13716AisClassAAssignmentPrecedence.test) sends a slower 30-second assignment and verifies that the ship continues its 10-second autonomous cadence while signaling assigned mode, then returns to autonomous mode when the assignment expires. |
| A7L-194 | [M13716AisDailyManufacturerReport.test](../../../../../tests/protocol/ais/M13716AisDailyManufacturerReport.test) observes startup and the next three Message 24B transmissions in an unblocked run. Each daily interval is 24 hours plus up to four seconds of access delay. All four broadcasts reach shore with the reported manufacturer ID and on the sending frequency. The test allows accumulated access delay of up to twelve seconds over the three days. [M13716AisClassAStaticReport.test](../../../../../tests/protocol/ais/M13716AisClassAStaticReport.test) covers a blocked daily transmission in a separate run. |
| I1-064 and I1-067 | The static-report fixture also changes ship type and destination in separate runs. Each change triggers a Message 5 update at shore within 20 seconds, followed by another report in 360–365 seconds. The Class A request-triggered case remains open. |

## Range and expiry at a shore station

For I2C-085 the [fixed-access fixture](../../../../../tests/protocol/ais/M13716AisBinary8Fatdma.test)
checks whether a shore station excludes a foreign base's five reserved
slots from random access. Runs 22–25 require matching Messages 4 and 20
within range. Runs 26–27 preserve authorized fixed access to the block.

Two additional comparisons used separate copies of runs 22–25 at revision
`3dd5a24c`. Both release and debug passed all eight runs. Keep seed 1,
the stock missing and mismatched identity controls, and the original
two-slot request. In each copy select `-r 22..25` and require four
successful runs. In the transmission callback for scenario 0, also
check that the two-slot burst ends before the protected block or starts
after it. The original delivery and candidate membership checks still apply.

| Comparison | Changes from the fixture | Observed candidate starts |
| --- | --- | --- |
| Range | Set the Message 4 latitude to 32,399,189 units in the matched case and 32,399,190 in scenario 3. Keep the longitude at 4.5° E. | Slots 5032–5036 were excluded only for the matching inner report. |
| Expiry | Use latitude 31,200,000 throughout. Set the timeout to two minutes for scenario 0 and one minute otherwise. Submit at 192 s instead of 132 s and move only the candidate and burst comparisons ahead by one frame, 2,250 slots. | Slots 7282–7286 were excluded for the two-minute reservation and available after one minute. |

The modeled shore latitude is 52° N, or 31,200,000 units. Along this
meridian one latitude unit spans π × 6,371,008.8 / (180 × 600,000 × 1,852)
nautical miles on the model sphere. The two distances are therefore
119.999925 and 120.000025 nautical miles. The encoding cannot express
exact equality on this meridian. The expiry comparison examines the
next recurring block after timeout, leaving the precise transition
instant open. Class B carrier sensing has a separate rule under A6-149.

## Switching between channels

For I2C-019, a shore station has advertised slot 4953 on the opposite
channel. A burst occupying L slots must leave a free slot for switching.
The last legal start before the reservation is 4952 − L, and the first
after it is 4955. For example, a three-slot burst can occupy 4949–4951
but a start at 4950 would consume the switching slot.

[The RATDMA broadcast test](../../../../../tests/protocol/ais/M13716AisBinary8MultiSlotRatdma.test)
checks both legal starts and every intervening exclusion on each channel
for one, two and three slots (runs 22–23, 10 and 16, 24–25 respectively).
It also checks radio timing and peer reception. Run 22 exposed an
exception for one-slot candidates. The shore reservation check now
applies the same switching interval to all three spans.
[Class A entry](../../../../../tests/protocol/ais/M13716AisClassAEntry.test)
separately checks an hour of transmissions for opposite-channel conflicts.

## Remaining partial evidence

- **I2C-073.** [The RATDMA access test](../../../../../tests/protocol/ais/M13716AisRatdmaAccess.test)
  checks every initial count from 4 to 150, repeating rejections until
  the threshold reaches 100%. For counts above 100 the
  increment given by A2-3.3.4.2.2 Table 14 falls below its printed
  minimum of one percentage point. ARDORA follows the expression.

## Application receipts

[I2N-158 and A7E-278](source-review.md) distinguish a link acknowledgment
from confirmation that an application processed a message.
[The service-frame test](../../../../../tests/protocol/ais/AisServiceFrames.test)
already observes Message 13 without application delivery. In the
[drill service](../../../../../tests/protocol/ais/M13716AisApplicationReceipt.test)
two Class A stations exchange drill number 42. A matching Message 7
completes the Message 6 transaction in runs 0–4. A matching Message 13
completes the Message 12 transaction in runs 5–9.

| Runs | Receiving application | What the sender learns |
|---|---|---|
| 0, 5 | Records 42 after 10 s and sends a receipt. | Processing is confirmed by 155 s. |
| 1, 6 | Waits 35 s before recording and replying. | Only link success is known at 155 s. Confirmation arrives later. |
| 2, 7 | Receives the request without recording it. | Only link success. |
| 3, 8 | Records 42 and suppresses the receipt. | Only link success, just as in 2 and 7. |
| 4, 9 | Records 42 and sends a receipt for 43. | The receipt arrives but cannot confirm drill 42. |

This service has one outstanding request. Its Message 8 payload is a
simulation convention with no allocated application identifier.

## Source interpretations

These interpretations are tied to the archived edition. Profile choices
preserve the printed discrepancies and can be revisited if a corrected edition
clarifies them. See the table for questions that remain open.

| Decision | Status | Source basis |
|---|---|---|
| I2N-052 | Profile interpretation | A2-4.3 (p. 55) states ITDMA below one report per frame and otherwise SOTDMA. Apply the more specific Table 16 footnote (2) (p. 38) at the one-report boundary. It requires ITDMA below two reports per minute and matches the stated two-report SOTDMA minimum in the Rr row. ARDORA chooses ITDMA when its autonomous interval is greater than 30 s. |
| AIS4-078 | Resolved | A7-3.4 Table 52 (pp. 117–118) distinguishes 1,008 total message bits for Message 6, 936 binary field bits including a 16-bit identifier, and 920 application bits beyond that identifier. A4-5.1 Table 25 (p. 71) mixes whole-message and application lengths in its last row. Its 906 text bits plus 12 IFM flag and sequence bits need two padding bits to give 920. For Message 8, A7-3.6 Table 55 (p. 120) gives 1,008 total, 968 binary and 952 application bits. |
| A6-149 | Open | A6-4.3.1.5 (pp. 90–91) explicitly excludes any received base Message 20 reservation from a Class B CS candidate set regardless of range. Table 42 (p. 99) requires evaluating a Message 4 before responding to Message 20. A7-3.18 (pp. 132–133) and A2-3.3.4.3.1 (pp. 35–36) give 120 NM for general FATDMA reservations. Separate local candidate exclusion from any range-gated processing in the model, but the publication defines no distinct Message 20 reply to settle the wording conclusively. |
| A6-165 | Profile interpretation | A6-4.3.1.2 and Figure 32 (p. 89) supply the explicit sensing endpoints at 833 and 1,979 µs, about 11 bit periods. Table 38 (p. 92) sums propagation, ramp-up and detection as budget components, with only three bits labeled detection. The first three rows total 16 bits, so a sequential reading places the three budgeted bits at 16–19. Figure 32 labels the full 8–19-bit observation and does not mark a three-bit boundary. Use the explicit endpoints for the modeled sensing decision. |
| A6-197 | Profile interpretation | A6-4.3.3.2 (p. 96) gives a nominal start within 25 seconds for unscheduled requests except base-station interrogation responses. Its cited A6-4.3.2.1 (p. 91) leads through activation and release to A6-4.3.1.4 (p. 89), which times RF activation after the carrier-sense window. A6-4.3.3.1 (pp. 95–96) supplies the adjacent 10-candidate algorithm and abandonment rule. Apply that candidate algorithm to the stated nominal time and retain the three extra attempts allowed for Message 13. |
| A7L-098 | Resolved | A7-3.18 (p. 133) explicitly defines increment zero as one reservation block per frame, recurring until the Message 20 timeout. Table 70's dangling note marker adds no alternative period. |
| A7L-285 | Profile interpretation for portrayal | The definitions in Table 84 (pp. 149–150) call Type 4 a polygon vertex, Type 5 a circle and Type 6 a line paired with a Type 7 sector. The Additional Data Flag row confirms Type 4 plus Type 4 and Type 6 plus Type 7. Apply those explicit pairings over Dimension Type note 1's incompatible 4-and-5 claim. |
| A7L-290 | Profile interpretation for portrayal | Table 84 (pp. 149–150) calls Type 4 a polygon and Type 8 a boundary line. The Additional Data Flag note applies to all vertices of a polygon, so apply it to the Type 4 set. |
| A8-054 | Profile interpretation for burst equipment | A8-5 and Figure 41 (p. 155) show a burst every minute in a set and the next set at T₀ + 8 min ± 6 s. Treat the explicitly permitted 54–66 s new-set offset as an exception to the one-minute spacing within a set. A 54 s restart can violate both a rolling cap and a wall-clock-minute cap depending on phase. |

## Replay

The [focused selection](../../../audit/campaign/qualification-717ea396.md)
includes the switching and access tests. For the other comparisons,
run the following in each build mode from the repository root with
the corresponding simulation environment loaded.

```bash
MODE=release tests/run-test tests/protocol/ais/M13716AisSynchronizationHopLimit.test tests/protocol/ais/M13716AisClassBCsAutonomousSlot.test tests/protocol/ais/M13716AisDailyManufacturerReport.test
MODE=debug tests/run-test tests/protocol/ais/M13716AisSynchronizationHopLimit.test tests/protocol/ais/M13716AisClassBCsAutonomousSlot.test tests/protocol/ais/M13716AisDailyManufacturerReport.test
```

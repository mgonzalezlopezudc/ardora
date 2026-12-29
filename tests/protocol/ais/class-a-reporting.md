# Class A reporting

C4 derives Class A report times and static data transmission. The anchored
case observes alternating channels and the three-minute interval in position
reports. The observer decodes the first report's extended ITDMA increment
from the shore reception and checks that the next transmission on the same
channel starts at the announced slot. The static case receives a complete
424-bit Message 5 and verifies the configured vessel name. Both drive the
vessel and production radio configuration.

The anchored fixture also runs without the shore station. Runs 5–36
use seeds 0–31. Each has seven Message 3 departures and five observable
same-channel successors. The test removes NRZI coding and bit stuffing,
checks the frame checksum and verifies that every burst uses code 5
with the keep flag clear (M.1371-6 Table 20). This announces a single
slot at an extended offset without reserving the current slot again
one minute later. For the five announcements whose successors fall
within the run, the radio must start within one simulation tick of
the advertised slot. The report on
the other channel can move within its own selection interval without
changing this commitment.

The static fixture runs five cases. In each, the shore must start receiving
the updated Message 5 less than 20 s after the field change. The next
periodic report must start 360 to 365 s after the updated report starts.

| Run | Field change | Additional check |
|---|---|---|
| 0 | Destination becomes `PORT` at 380 s | Baseline with no scripted reservations |
| 1 | Ship type changes from 70 to 80 at 380 s | Shore decodes 70 before the change and 80 in both later reports |
| 2 | Destination becomes `PORT` at 718 s | Update close to the next periodic report |
| 3 | Same as run 0 | Reservations delay the first manufacturer report |
| 4 | Same as run 0 | Reservations delay the daily manufacturer report |

Only runs 3 and 4 need the scripted radio. It transmits a Message 20
reservation on each channel from the shore location. The vessel must decode
both reservations and wait for each one-minute block to expire before
sending the affected manufacturer report.

All five cases run across the first daily manufacturer report. The
shore decodes two Class A Message 24 Part B reports with the vessel MMSI and
configured 42-bit manufacturer identifier. The first is transmitted within
12 minutes of startup. The second follows the first by 24 hours plus the
slot-access delay. Exactly two Message 24 reports rule out a Part A report
or an early repeat in this run.

```mermaid
sequenceDiagram
    participant V as Class A vessel
    participant S as Shore receiver
    Note over V: Start and enter the link
    V->>S: First Message 24B within 12 minutes
    Note over V: Wait 24 hours, then select an eligible slot
    V->>S: Repeat Message 24B with the same manufacturer ID
```

[Anchored position reports](M13716AisClassAReporting.test) · [Static reports](M13716AisClassAStaticReport.test)

## Slot pairs for a field-triggered Message 5

At 132 s, the scenario changes the ship's destination and observes its first
Message 5 random-access search. The observer derives the occupied AIS 1 slots
from the Message 20 blocks decoded by the ship and checks the 150 candidate
start slots, including the second slot of a burst that starts at the end of
the window.

| Shore reservation | Expected outcome |
| --- | --- |
| Every third slot | The ship transmits once in an eligible pair on AIS 1. Shore decodes the complete 424-bit Message 5 with the changed destination. |
| Every second slot | The window contains isolated free slots. The search offers no pair and neither station observes a Message 5 exchange. |

Both runs use seed set 0 and stop at 245 s. Position reports bracket the
destination change and retain the three-minute cadence and channel alternation.

[Message 5 slot-pair access test](M13716AisClassAStaticPair.test)

## Speed thresholds and delayed rate reduction

The speed-cadence fixture runs at 7.20, 7.21, 11.83 and 11.84 m/s across
the 14- and 23-knot thresholds. It checks nominal Message 1 intervals of
10, 6, 6 and 2 s and alternation between the two channels. An underway
vessel with unavailable velocity transmits the unavailable speed and course
codes and uses the 10 s default.

Another run slows from 13 to 4 m/s at 140 s. The position reports show the
new speed while retaining the two-second cadence through the three-minute
hold. The spacing returns to approximately 10 s after the hold. The
network-entry report in that run starts after the listen window closes.
Its encoded longitude matches the moving vessel's position at transmission
and differs from the position at the end of the listen window. The six
runs use seed set 1. The slowdown run stops at 450 s and the other runs
stop at 175 s.

[Speed cadence and entry sampling](M13716AisClassASpeedCadence.test) · [Over-the-air reservation migration](autonomous-reservation-migration.md)

## Course changes and anchor drag

The course-change test uses a timestamped track and decodes transmitted RF
frames. Crossing north from 359° to 1° at 130 s leaves the regular Message 1
schedule in effect. The turn from 1° to 15° at 165 s produces the first
supplemental Message 3 at 165.653 s, within 150 slots of the turn. Regular
Message 1 reports continue during the turn and resume their ordinary cadence
after it. A matched run uses the same track with heading unavailable. The
RF frames encode true heading as 511, retain the same course over ground,
and meet the same report timing checks. A third run adds a shore Message 16
before the turn. The vessel uses Message 2 for regular reports and sends
two supplemental Message 3 reports between consecutive Message 2 reports
during each complete cycle of the turn. All three runs use seed set 0
and stop at 250 s.

The last cycle straddles the return to normal reporting. At 184 s, the
previous 30 s include 11 s at 1° and 19 s at 15°. Their circular mean
is about 9.875°, still more than 5° from the present heading. Under
M.1371-6 A2-4.3.1.2 the higher rate must continue until that difference
has remained below 5° for more than 20 s. The ship therefore still owes
a supplemental transmission before 204 s. In the 10 s schedule the
observer expects one more Message 3 after the regular report near 200 s.
It checks the next regular report against the preceding regular one,
so that adding the supplemental report cannot hide a shifted reservation.

In the speed cases, check the first response within 150 slots of the
turn and the insertions through the same recovery boundary. At 14.1
and 22.9 knots the second insertion of the last six-second cycle falls
at 202.720 s. Above 23 knots the ship already reports every two seconds.
It needs no supplemental reports.

The anchor-drag test holds the ship's heading east and begins movement at
80 s at about 1.2 knots. At anchor, westward travel qualifies as anchor
drag after ten seconds and brings the reports to a ten-second cadence.
Eastward travel at anchor and the same westward drift while moored both
retain the three-minute cadence. All three runs use seed set 0 and stop
at 245 s.

[Course change](M13716AisClassACourseChange.test) · [Anchor drag](M13716AisClassAAnchorDrag.test)

The 204 s boundary gives a conservative lower bound on the hold.
With seed 0 the regular slots and nominal spacing put the last insertion
before 204 s and the following opportunity after recovery. A different
slot draw can move a valid insertion past 204 s.

## Exactly five degrees

[The recovery fixture](M13716AisClassACourseRecovery.test) supplies
headings directly so that rounding geographic coordinates cannot move
a sample across the threshold. A ship travelling at 10 knots turns from
350° to 0° at 165 s. By 196 s all headings in the preceding 30 seconds
are zero. At that instant the fixture supplies one heading of 0°, 4.99°,
5° or 5.01°, then returns to zero.

A deviation must exceed 5° to start a turn, whereas recovery requires
more than 20 continuous seconds below 5°. Equality therefore interrupts
recovery without starting a new turn. Under seed 0 the two regular
reports near 200 and 210 s bracket a complete cycle. The first two cases
need no additional reports in that cycle. The last two still need both
Message 3 insertions. In all four runs the probe verifies that the ship
sampled the heading, began reporting the turn and kept both regular
transmissions.

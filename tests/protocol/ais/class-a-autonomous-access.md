# Class A autonomous access

C3 adds the vessel clock, slot observations and scheduling. A vessel starts
with empty local state and listens to a transmitting shore station.
The entry test checks the first Message 3 after the one-minute listen period
and observes regular Message 1 and shore delivery. The synchronization test
starts a vessel with a displaced clock and verifies its transmitted
synchronization state and phase.

The entry fixture runs seeds 0 through 8 and 234 at ten-second and two-second
reporting intervals. It checks three or fifteen kept Message 3 transmissions
per channel, respectively. Each increment must point to the next observed
transmission on that frequency. The final increment must be zero before
Message 1. The [strict check](check-first-frame) runs all 20 cases.
The [earlier mismatch](../../../audit/conformance-full-follow-up/README.md#first-frame-reservations)
is preserved as a baseline.

Each observed slot constrains the range of possible nominal starts.
The ranges must intersect on each channel. Shifting the earlier range
by one nominal increment must also produce an intersection with the
later range. [Runs 3 and 9 previously failed](../../../audit/conformance-recheck-follow-up/README.md#why-the-two-entry-runs-fail).
Both now pass. The second channel uses the first nominal start plus one
nominal increment. This comparison checks the geometry of the chosen
slots. It cannot establish the probability of choosing each slot.

## Following a position report for an hour

Seeds 5–8 and 234 run for an hour at each speed. In these fixed-rate cases the
first selected slot anchors the schedule. At 14 m/s, nominal positions
are 75 slots apart and alternate channels. A report may move seven whole
slots either way under M.1371-6 Table 16. At rest with navigation status
zero, the spacing is 375 slots and the margin is 37. The test checks each
radio start against the original schedule through the last complete window.

The keep bit in each entry report reserves that slot again one minute
later. A positive Message 1 timeout counts down at each recurrence.
At 6, 4 or 2, the report must give the slot number within the current
minute (M.1371-6 Table 19). The observer derives that number from the
radio start time, counting slots from 0 to 2,249. When the timeout
reaches zero, the offset points to a new slot in the next selection interval.
The test allows a displaced reservation only if a later Message 20
received by the vessel reserved that slot on that channel. It also checks
that the nine scheduled voyage reports still leave the radio.

The shore must receive each position on the matching channel with the
same identity, message type and communication state within 1 ms of its
departure. Simultaneous shore transmissions put its receivers to sleep.
The time bound covers the distances in this scenario.

Seed 234 reproduces a displacement near the ninth voyage report at
rest. At 3,240.187 s the old scheduler used Message 3 to announce the
voyage report. That left the replacement position without a renewal.
The replacement now carries Message 1 and the voyage report gets its
own opportunity. The [day-long simulation](../../resilience/README.md)
uses the same [observer](ClassAReportingProbe.h) with seed 5.

## Changes of reporting interval

After entry, the [migration fixture](M13716AisAutonomousReservationMigration.test)
checks a change from two-second to ten-second reports. The old slots that
remain in use and the new slots must fit one common schedule. The slower
schedule starts at 320 s, after the vessel has spent 180 s at low speed.

Runs 4–9 restore two- or six-second reports. The receiver checks two
separate promises in each incremental time division multiple access
(ITDMA) report. The increment points to a future transmission. The keep
flag reserves the current slot on the same channel one minute later.
For example, the flag in channel A slot 15065 reserves slot 17315.
That report was [previously missing](../../../audit/conformance-current/p1.md).
The [replay](../../../audit/conformance-current/migration.md) also checks
the case where the old slot falls outside the new selection interval.
The ship uses the promised slot once to release it, then continues on the
new schedule.

The [controlled selection fixture](M13716AisEntrySelection.test) checks
the second radio start against the chosen nominal origin even when the
first transmission falls on an edge. In the [range fixture](M13716AisSlotReuse.test),
reserving only channel B must leave the announced transmission on A
intact. The shore receiver must decode both the announcement and the
next report at the advertised slot.

The rollover case observes a five-slot reservation that crosses the minute
boundary. The range case verifies that nearby vessels protect the same
shore allocations that a distant receiver can treat as free.

[Entry](M13716AisClassAEntry.test) · [Synchronization](M13716AisMobileSynchronization.test) · [Rollover](M13716AisReservationRollover.test) · [Range](M13716AisSlotReuse.test)

The [slot release case](M13716AisSlotRelease.test) fills the next selection
window with recurring SOTDMA reservations announced by a scripted peer.
The peer releases one slot in the following frame. The receiving vessel
transmits in that slot while the other reservations still apply. The
second run first includes an ITDMA keep announcement from the same
peer. The SOTDMA release also clears the kept recurrence in that run.

The [overlapping release case](M13716AisOverlappingSlotRelease.test) adds a
second owner to that slot. When one peer releases its reservation,
the receiving vessel waits for an unreserved slot because the second
owner's reservation is still active.

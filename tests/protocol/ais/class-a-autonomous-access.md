# Class A autonomous access

C3 adds the vessel clock, slot observations and scheduling. A vessel starts
with empty local state and listens to a transmitting shore station.
The entry test checks the first Message 3 after the one-minute listen period
and observes regular Message 1 and shore delivery. The synchronization test
starts a vessel with a displaced clock and verifies its transmitted
synchronization state and phase.

The entry fixture runs seeds 0 through 4 at ten-second and two-second
reporting intervals. It checks three or fifteen kept Message 3 transmissions
per channel, respectively. Each increment must point to the next observed
transmission on that frequency. The final increment must be zero before
Message 1. The [strict check](check-first-frame) runs the same ten cases.
The [earlier mismatch](../../../audit/conformance-full-follow-up/README.md#first-frame-reservations)
is preserved as a baseline.

Each observed slot constrains the range of possible nominal starts.
The ranges must intersect on each channel. Shifting the earlier range
by one nominal increment must also produce an intersection with the
later range. [Runs 3 and 9 previously failed](../../../audit/conformance-recheck-follow-up/README.md#why-the-two-entry-runs-fail).
Both now pass. The second channel uses the first nominal start plus one
nominal increment. This comparison checks the geometry of the chosen
slots. It cannot establish the probability of choosing each slot.

After entry, the [migration fixture](M13716AisAutonomousReservationMigration.test)
checks a change from two-second to ten-second reports. The old slots that
remain in use and the new slots must fit one common schedule. Runs 4 and 5
then restore the faster rate. Both expose [missed reservations](../../../audit/conformance-current/p1.md)
in the following frame. For example, a keep flag in slot 15065 on channel A
tells nearby ships to reserve slot 17315 on the same channel. Neither the
ship nor the receiver recorded a report there.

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

# Shore fixed access and synchronization

C7 adds shore scheduling, base reports and reservation announcements. A
station starts on each side of the VHF link. The vessel observes shore
reservations on both channels. It checks offset, size, timeout and
increment for the two built-in blocks and a two-slot block repeating
every 250 slots. On AIS 1 the initial candidate set excludes slot 2254
and slots 2257–2258 while retaining 2253 and 2259. The clock test disables direct UTC at both stations and
observes the resulting increase in shore report frequency. After the vessel
shuts down at 100 s, the shore keeps the faster cadence through the
three-minute hold and returns to ten-second opportunities.

In the matched seed-0 run, the previous planner chose Message 20 by its
nominal due time and scheduled it at 310.106666666667 s. The next Message 4
after 300 s then started at 320 s. The revised planner compares the actual
fixed opportunities and sends Message 4 at 310 s before the advertisement.
The debug fixture checks both the hold and the regular cadence afterward
over 335 simulated seconds.

[Reservations](M13716AisShoreReservations.test) · [Shore synchronization cadence](M13716AisShoreSynchronization.test)

The [received-station count case](M13716AisReceivedStationCount.test) shuts
down the only vessel while shore keeps reporting. It checks the count encoded
in Message 4 before and after nine minutes have elapsed since the last reception.

The [pending reservation case](M13716AisPendingShoreReservation.test)
announces the same FATDMA block before and after a Class A vessel chooses its
first slot. The vessel avoids the block in both runs. A third run gives it an
explicit Message 16 assignment to a slot in the block and checks that it uses it.

The fourth run changes the late advertisement to six slots while keeping
the sender, offset, arrival time and seed fixed. The receiver decodes the
six-slot field and transmits at slot 2256, within the advertised interval.
The valid five-slot case transmits at 2259. The [configuration check](../../module/AisShoreReservationInvalid_1.test)
also verifies that a shore node rejects a configured six-slot block during
initialization with the reservation count diagnostic.

For locally configured blocks, Table 15 caps the increment at 1125 slots,
half a frame. The [fixed access test](M13716AisFatdmaAccess.test) verifies
that an increment of 1125 repeats the allocation halfway through the frame,
while zero leaves one opportunity. The [upper-bound test](../../module/AisShoreReservationInvalid_2.test)
requires the station to reject 1126 before scheduling. Message 20 still
carries an eleven-bit increment on the wire.

## Base identity and timeout

M.1371-6 A2-3.3.4.3.1 and A7-3.18 link the Message 20 reservation to
a nearby Message 4 with the same base station identity. In the pending
reservation fixture, runs 0, 4 and 5 keep Message 20 at slot 2248 and
compare matching, absent and mismatched base reports. Only the matching
report excludes slots 2254–2258. Each run checks all nine entry candidates
and the actual first transmission.

Run 6 puts a single slot at 2251 before the five-slot block in the same
message. The first block repeats every 125 slots for two minutes. The
second has zero increment and a one-minute timeout. Both affect entry.
Run 7 fills AIS 1 with five-slot blocks repeated every five slots. The
first candidate set is empty. The ship selects an eligible slot after
the one-minute timeout and transmits in that slot.

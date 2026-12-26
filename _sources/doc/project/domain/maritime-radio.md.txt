# Maritime radio and slot timing

![Two requests reach one transmitter together. Check the actual departure and what the coast station heard.](../../src/chapter-art/photorealistic/who-gets-the-slot.svg)

Two services aboard one ship find a clear frequency apiece and book the
same instant. At shore you see just one burst. You could spend an entire
run looking for interference and never find the missing signal.

Check that it left the ship. Match the reservation to the radio start on
the selected channel, then look for the arrival in the receiving station’s
own log.

## Shared equipment

Keep the decision to grant the shared transmitter with one coordinator.
A protocol may propose a slot while another service is still active.
Correlate the request, reservation, grant and actual start by station,
channel and slot. Record suppression during local transmission separately
from a decoding error. After stop or restart, check that an old grant
cannot authorize new traffic.

In the integrated VHF Data Exchange System (VDES) demonstration, ships
broadcast their positions through the Automatic Identification System (AIS).
Keep the position traffic fixed on all three vessels. Compare the number of
broadcasts per ship with the number of successful VHF data exchange (VDE)
requests. Here each ship still sends 18 reports when the successful request
count changes from three to zero. Repeat at a higher load before drawing
conclusions about spare capacity.

## Time and visibility

Calculate slot boundaries from the time origin and slot index. Repeated
addition of a rounded slot duration can move a boundary by a simulation
tick. Exercise the tick before, the boundary and the tick after, including
a minute transition. See `tests/unit/VdesSlotClock_1.test`.

A station may act on reservations it learned through its own reception
path. Suppress an announcement at one observer and compare its candidate
set with that of a peer that decoded the packet. Copy borrowed observation
fields during the callback if they must outlive it. Debug signal checks
must resolve the registered snapshot type.

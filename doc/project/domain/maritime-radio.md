# Maritime radio and slot timing

![Two requests reach one transmitter together. Check the actual departure and what the coast station heard.](../../src/chapter-art/photorealistic/who-gets-the-slot.svg)

Two services on one ship request the same instant on different
frequencies. A free channel can still coincide with a busy
transmitter. Start with the reservation, find the actual radio
start on the selected channel and check the receiving station's
own log. These observations distinguish local contention from
interference at the receiver.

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

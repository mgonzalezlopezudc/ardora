# Maritime radio and slot timing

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

For the integrated AIS and VDES demonstration, keep both ships' position
workloads fixed. Count departures per ship as well as successful VDE
requests. The observed 18 reports per ship survive the change from three
successful requests to zero. This demonstrates coexistence for those
traffic patterns. It leaves capacity at higher load open.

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

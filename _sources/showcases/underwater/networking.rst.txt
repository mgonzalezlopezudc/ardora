Sharing a channel and choosing a relay
======================================

Two sensors sit on opposite sides of a buoy, each 150 m away. Sound at
1,500 m/s takes 100 ms to reach the buoy and **200 ms** to reach
the other sensor. During the second 100 ms the buoy can already
hear a packet while the other sensor still hears silence.

If you were the second sensor, would you send during that silence? Try it
with both clocks synchronized. Then give each sender a turn. In these five
ARDORA studies, track how the timing affects access, forwarding and the
cost of extra transmissions.

Two decisions determine how many times the channel carries a reading.
:ned:`AcousticFamaMac` can ask the buoy for permission before sending a long
frame. At a relay :ned:`UnderwaterDbr` can cancel a planned transmission if it
hears another copy making sufficient progress towards the surface. Count the
control frames and forwarded copies separately, then count each original
reading once at the destination.

.. figure:: scheduling/doc/scheduling.svg
   :width: 100%
   :alt: Two senders wait for a common slot or transmit in separate assigned slots.

   Contrasting shared contention slots (Slotted ALOHA) with dedicated assigned
   slots (Static TDMA). Depending on slot alignment and guard times,
   synchronization can align colliding arrivals just as easily as it can
   separate them.

.. toctree::
   :maxdepth: 1

   ../acousticnetwork/doc/index
   scheduling/doc/index
   ../acousticfama/doc/index
   ../underwaterrouting/doc/index
   ../underwaterranging/doc/index

How these five studies fit together
-----------------------------------

The first three studies ask who can use the acoustic channel. Compare
listening first (CSMA), starting at a slot boundary (Slotted ALOHA), assigning
slots (Static TDMA), reserving them (Slotted FAMA) and sending a tone on
another channel. Measure both the delay and the energy each choice costs. The
final two examine **multi-hop forwarding and localization**—deciding which
relays should advance a packet upward and showing why even a perfectly
scheduled Depth-Based Routing (DBR) relay stalls if its live acoustic depth
fix expires.

Once packets reliably reach the surface buoy, continue to
:doc:`../maritime/gateways` to carry them across the air–water boundary to
shore.

Sharing a channel and choosing a relay
======================================

Two sensors sit on opposite sides of a buoy, each 150 m away. Sound at
1,500 m/s takes 100 ms to reach the buoy and **200 ms** to reach
the other sensor. During the second 100 ms the buoy can already
hear a packet while the other sensor still hears silence.

How should a sender use those 200 ms? Start with a shared clock,
then change who can use a slot. The five ARDORA studies follow
the consequences for access, forwarding and the cost of extra
transmissions.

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

The first three showcases examine **medium access**—who gets to speak on the
shared acoustic channel and at what latency and energy cost (CSMA, Slotted
ALOHA, Static TDMA, Slotted FAMA, and out-of-band tone access). The final two
examine **multi-hop forwarding and localization**—deciding which relays should
advance a packet upward and showing why even a perfectly scheduled Depth-Based
Routing (DBR) relay stalls if its live acoustic depth fix expires.

Once packets reliably reach the surface buoy, continue to
:doc:`../maritime/gateways` to carry them across the air–water boundary to
shore.

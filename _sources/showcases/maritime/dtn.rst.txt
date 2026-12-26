Delivering a reading between contacts
=====================================

The ship has the reading at 5 s. Shore won’t be in reach until 25 s. For
the next 20 s the most useful place to look for progress is inside the
ship’s store.

A Bundle Protocol version 7 (BPv7) agent stores the data between
contacts. Read the diagram from left to right. Find the first
instant when the relay has a copy, then check whether that copy
will still be eligible at the second contact. The three experiments
change the forwarding decision, the connection and the protection
that travels with the bundle.

At the sensor :ned:`BundleProtocolAgent` wraps the reading in a bundle, a
record that can be stored and forwarded. At the ship another agent holds it
until a link opens. Find the creation time on the first leg and add the
lifetime. If the bundle expires while waiting, changing the speed of the
second link cannot bring it back.

.. figure:: ../dtncollection/doc/figures/contact-windows.svg
   :width: 100%
   :alt: Two disjoint contacts connected by storage at a relay.

   Store-carry-forward delivery across two disjoint contact windows. A bundle's
   lifetime starts counting at the *source* upon creation, so every second
   spent waiting in a relay's store leaves less margin for the remaining hops.

.. toctree::
   :maxdepth: 1

   ../dtncollection/doc/index
   ../dtncollection/tcpcl/doc/index
   ../dtncollection/protection/doc/index

How to read these three studies
-------------------------------

Together, the three DTN showcases trace a bundle from routing in time down to
wire framing and cryptographic protection:

1. **Routing across time** (:doc:`../dtncollection/doc/index`) compares static
   next hops, blind replication, bounded Spray-and-Wait, and scheduled
   contact-plan routing when a downstream contact arrives on time or too late.
2. **Convergence over TCP** (:doc:`../dtncollection/tcpcl/doc/index`) zooms into
   a single TCPCLv4 link to follow segment limits, transfer refusal,
   reassembly, and session keepalives.
3. **Protection across relays** (:doc:`../dtncollection/protection/doc/index`)
   contrasts hop-by-hop mutual TLS with end-to-end BPSec integrity and
   confidentiality while a relay mutates the Hop Count extension block.

Keep three diagnostic questions strictly separate across every run: *Did the
relay accept the bundle into storage? Did the outgoing convergence transfer
finish? And did the final destination deliver the original application record?*

When you are ready to feed real underwater observations into a scheduled DTN
contact plan, continue with :doc:`../scheduledobservation/doc/index`.

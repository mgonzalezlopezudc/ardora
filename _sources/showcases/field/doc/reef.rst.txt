Listening to the reef
=====================

Relay B hears the lagoon sensor 32 milliseconds before A. It lets A forward
the first reading. Then it lets A forward the second. If you removed B now,
the delivery count would look just as good.

**Leave B in place and switch off A.** The timer that kept B quiet now lets
it deliver the remaining four readings.

.. video:: field-reef.mp4
   :width: 100%
   :align: center
   :playsinline:
   :alt: The first two readings pass through A. After A fails, compare delivery with and without forwarding at B.

Choose **Heron Reef** and **A fails** in the
:download:`offline replay <../replay.html>`. Both the replay and Qtenv
look down on the lagoon. The sensor is east of the island receiver
(``sink``). Relay A is north of B. The two relays also differ in depth.
A is 1 m below the surface and B is 3 m below it. The map contains
modified Copernicus Sentinel data from 2026.

In the :download:`illustrated guide (PDF) <../Four-places-at-sea.pdf>`,
compare the runs on page 5 and follow the first and third readings through
different relays on pages 16–20.

Which relay wins?
-----------------

Run ``ReefOutage`` from ``showcases/field``. Use
:ref:`Run Until <field-qtenv>` at the numbered events. The sensor
broadcasts a reading every ten minutes. To track the same reading across
senders, expand **data → UnderwaterRoutingHeader** at each outgoing
packet. Match ``originId`` and ``sequence``.

.. code-block:: bash

   ardora --release -u Qtenv -f reef.ini -c ReefOutage -r 0

.. figure:: qtenv/reef-14.png
   :width: 100%
   :alt: The source submits sequence zero with origin 42, previous depth 5000 millimetres and one relay hop available.

   **#14 · Sensor.** Origin 42 sends sequence 0 at 1 s. The field
   ``previousDepthMm = 5000`` places the sender 5 m below the surface.
   The packet permits one relay hop.

Depth-based routing (DBR) gives the shorter wait to the relay that
carries the packet farther towards the surface. B is 3 m deep, a gain
of 2 m. A is 1 m deep, a gain of 4 m. Add each waiting time to the
instant the relay application receives the packet.

.. list-table::
   :header-rows: 1

   * - Relay
     - Receives
     - Wait
     - Would send
   * - A
     - 1.675581 s
     - 535.822222 s
     - 537.497803 s
   * - B
     - 1.643527 s
     - 536.800000 s
     - 538.443527 s

.. figure:: qtenv/reef-45.png
   :width: 100%
   :alt: Relay A submits the same origin and sequence with previousDepthMm equal to 1000 and no relay hops left.

   **#45 · A forwards.** The origin and sequence are unchanged.
   A writes its own depth, 1,000 mm, and consumes the remaining hop.

.. figure:: qtenv/reef-55.png
   :width: 100%
   :alt: Relay B hears A's broadcast at 537.885659 s. The sender address in L3AddressInd is 10.0.0.2.

   **#55 · B hears A.** Under **tags → L3AddressInd**, the sender
   is A at ``10.0.0.2``. The packet log shows A transmitting once
   at **#48** and the medium distributing copies.

B has about **558 ms** left on its timer. Forwarding a copy from a
shallower node would take the reading deeper, so B cancels its pending
transmission. The island gets the reading at **#62**, before B’s
original deadline. The ``cancelled`` counter at B reaches two after
the second reading.

Who carries the third reading?
------------------------------

The scenario takes A offline at **#127**, 1,170 s. The sensor sends
sequence 2 at 1,201 s. B receives it at **#141**. This time there is
no copy from A to cancel B’s timer.

.. figure:: qtenv/reef-151.png
   :width: 100%
   :alt: Relay A is marked Node crashed. Relay B submits sequence two with previousDepthMm equal to 3000.

   **#151 · B forwards.** Sequence 2 still belongs to origin 42.
   The new depth, 3,000 mm, identifies B. The 536.8 s wait has
   elapsed in full.

.. figure:: qtenv/reef-168.png
   :width: 100%
   :alt: The island application receives B's broadcast at 1739.151282 s from 10.0.0.3. The packet log shows sender event 154.

   **#168 · Island.** The source address of this hop is ``10.0.0.3``.
   Follow **#154** in the log to see B’s broadcast. A radio copy
   travelling towards the failed relay does not mean A handled it.

What does the backup cost?
--------------------------

Compare ``Reef``, ``ReefOutage`` and ``ReefIsolated`` over the same hour.
In the last run B still listens but cannot forward. Only two distinct
readings reach the island. The direct 1,800 m path cannot deliver with
these receiver settings.

.. list-table::
   :header-rows: 1

   * - Run
     - Forwarded by A / B
     - Unique at island
     - Radio energy A / B over one hour
   * - Both healthy
     - 6 / 0
     - 6
     - 360.32 J / 360.06 J
   * - A fails
     - 2 / 4
     - 6
     - 117.11 J / 360.23 J
   * - No backup
     - 2 / 0
     - 2
     - 117.11 J / 360.04 J

Why does B use almost the same energy in all three runs? An idle
receiver draws 0.1 W here. Listening for an hour alone costs 360 J.
The comparison covers radio energy. The rest of the instrument draws
no modeled power.

The 1,100 m routing range and 3 m DBR depth parameter make the holds
long compared with acoustic travel. They illustrate the timer rule.
The `Heron Island deployment <https://portal.aodn.org.au/details/aefce70d-0ca2-494a-a8f9-47499e2c7f6e>`_
used floats, relay poles and a base station. The acoustic geometry,
power settings, repeated 25.4 °C test reading and failure are illustrative.

When the volcano wakes
======================

Give the seafloor instrument a cable and its reading beats the satellite
route to the ground relay by more than 32 seconds. Stand at the shore
station with a stopwatch and you can’t tell which run you’re watching.
**Both readings arrive at 110.001 s.**

Follow the faster reading. Where does it spend its lead?

.. video:: field-axial.mp4
   :width: 100%
   :align: center
   :playsinline:
   :alt: A depth reading travels by cable and then by acoustic and satellite links in separate runs. Both routes wait for the ground contact. A final run misses it.

Axial Seamount erupted on 24 April 2015. The
`real observatory <https://oceanobservatories.org/2015/07/axial-eruption-site-identified-bathymetric-survey-data-available-online/>`_
used a fibre cable. The **Axial Seamount** scene in the
:download:`offline replay <../replay.html>` asks how a backup path
might carry one measurement if the cable were unavailable.

In the :download:`illustrated guide (PDF) <../Four-places-at-sea.pdf>`,
compare the runs on page 6 and follow the reading from the seafloor to shore
on pages 21–26.

From the caldera to the surface
-------------------------------

Run ``Backup`` from ``showcases/field``. Follow the
:ref:`Qtenv instructions <field-qtenv>`. The dot on the relief map
marks Central Caldera. The sensor and buoy share that point on the
map because the buoy sits directly above the sensor. Follow the
packet in the network diagram on the left. The buoy uses ``gateway``
for its application and ``ship[0]`` for its satellite radio.

.. code-block:: bash

   ardora --release -u Qtenv -f axial.ini -c Backup -r 0

At 64 s the sensor sends the signed mean seafloor depth at 07:30 UTC,
−1,510.046 m. The 31-byte text travels with a 23-byte observation
header. Keep track of those **54 bytes** as the outer packets change.

.. figure:: qtenv/axial-1569.png
   :width: 100%
   :alt: The gateway modem receives an acoustic frame. SignalTimeInd gives start 65.003364 s and end 66.039364 s.

   **#1569 · Gateway modem.** Expand **tags → SignalTimeInd**.
   The first bit takes 1.003364 s to reach the receiver 5 m below
   the surface. Another 1.036 s passes before the burst ends.

How does the buoy get a slot?
-----------------------------

At **#1572** the gateway receives the observation. Satellite VHF data
exchange (VDE-SAT) first needs a transmission opportunity. Use
**dissected data** to follow the request, allocation and data frame.

.. figure:: qtenv/axial-1811.png
   :width: 100%
   :alt: The satellite inspects a VdeSatResourceRequest from ship ID 244001001. The packet log shows a VDE-SAT RAC transmission.

   **#1811 · Request.** The buoy sent this resource request at
   76.800 s. The satellite sees ``shipId = 244001001`` in Message 20.
   The reading is still waiting at the buoy.

.. figure:: qtenv/axial-1938.png
   :width: 100%
   :alt: Message 12 at ship zero assigns session 1 to ship 244001001 in the first entry of the allocation.

   **#1938 · Allocation.** In ``VdeSatAllocation`` expand **ships**
   and **sessions**. Entry 0 pairs ship 244001001 with session 1.
   The grant reaches the buoy at 81.991668 s.

.. figure:: qtenv/axial-2215.png
   :width: 100%
   :alt: Satellite zero receives the data channel frame. The VdeSatFragment inspector highlights sessionId 1.

   **#2215 · Uplink.** Compare ``sessionId = 1`` in ``VdeSatFragment``
   with the grant. The buoy began transmitting at 94.400 s in **#2200**.
   The satellite receives the complete frame at 94.420662 s.

The fragment carries 58 bytes. Step to **#2216** and open **data**.
The satellite application sees a segment with a 54-byte payload.
It passes the record to the ground over a link with a fixed two-second
delay. A short local transfer takes it to ``groundRelay``.

Which receipt matters?
----------------------

.. figure:: qtenv/axial-2302.png
   :width: 100%
   :alt: At the ground relay, the BundleRequest has adu length 54 and destination dtn://shore/app.

   **#2302 · Ground relay.** The Bundle Protocol version 7 agent
   receives a request at 96.420671 s. Its application data unit,
   ``adu[54]``, is addressed to ``dtn://shore/app``.

At **#2430** the buoy learns that its satellite transfer succeeded.
The shore station has yet to receive anything. The ground relay stores
the bundle until a scheduled communication interval, or contact, opens
at 110 s in **#2611**.

.. figure:: qtenv/axial-2624.png
   :width: 100%
   :alt: A BundleDelivery is about to reach shore.app[1] at 110.00101376 s. The delivered unit contains 54 bytes.

   **#2624 · Shore application.** The destination and ``adu[54]``
   match the ground request. Step once to process the delivery.
   The completed run records one unique observation at shore.

Change the contact
------------------

Run ``Cable`` to take the wired path and ``Missed`` to keep the
satellite path but close the only contact at 2 s. The earlier arrival
by cable simply lengthens the wait at the ground relay.

.. list-table::
   :header-rows: 1

   * - Run
     - Ground relay ready
     - Wait until contact
     - Shore receives
   * - Cable
     - 64.003 s
     - 45.997 s
     - 110.001 s
   * - Satellite
     - 96.421 s
     - 13.579 s
     - 110.001 s
   * - Missed contact
     - 96.421 s
     - No further contact
     - No receipt by 240 s

In ``Missed``, ``sat[0].satApp`` still records one ground handoff.
Look at ``shore.app[1]`` instead. Its ``unique`` counter stays at zero.
The ground agent records one expired local copy in **all three runs**,
including the two successful deliveries. A local expiry alone cannot
tell you what happened at the destination.

What came from the observatory?
-------------------------------

The curve follows 271 one-minute mean depths from 05:30 to 10:00 UTC
at the `NSF Ocean Observatories Initiative Central Caldera site
<https://oceanobservatories.org/site/rs03ccal/>`_. Only the marked
07:30 sample enters the packet. The background relief is derived from
the `GMRT Synthesis <https://www.gmrt.org/about/terms_of_use.php>`_
under CC BY 4.0.

Each run selects a path before the sensor transmits. The comparison
omits failure detection and switching time. The
:doc:`constellation example <../../vdes/constellation/doc/index>`
supplies synthetic trajectories. The diagram does not predict satellite
coverage at the volcano.

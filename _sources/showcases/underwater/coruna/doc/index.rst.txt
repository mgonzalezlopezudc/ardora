Listening beneath A Coruña
==========================

A sensor at E4CO sends five temperature readings to *Mar de Lúa* as the
ship rounds the breakwater. **The closest reading takes the longest to
reach shore.** Sound reaches the ship in 39 ms, but the ship spends
another seven seconds waiting for a radio slot.

.. video:: coruna-telemetry.mp4
   :width: 100%
   :align: center
   :playsinline:
   :alt: Watch the temperature travel by sound to the ship, by VHF to the port and by Ethernet to shore. Compare the time waiting for a radio slot with the time sound spends in the water.

Pause the 76-second video at **0:24**, as the ship passes the sensor. Time
the wait for a slot. Do the same for the next reading at **0:44**. At
**1:06** the last packet goes to an unused port. Which of the three
counters can still advance?

Open the :download:`interactive replay <../replay.html>` in a browser
to pause on any event. The clock starts at 08:00 UTC. The buttons give
minutes and seconds into the voyage, so **04:46** selects the sample
taken at 286 s. The times beside it count from that sample. Select
**Depth grid** to see the seabed beneath the track.

Why the closest reading takes longest
-------------------------------------

Select **04:46** and **First sound at ship**. E4CO has begun sending
a reading of 14.4 °C. The transmitter is 15 m below the surface and the
ship’s receiver is 2 m down. They are about 57 m apart horizontally.
Include the 13 m vertical separation and the sound travels **58.4 m**.
At 1,500 m/s the leading edge arrives after 38.9 ms.

Now select **Ship decodes and submits**. The receiver needs another
**932 ms** to hear the whole burst. The 41-byte observation travels
inside a 92-byte frame with 28 bytes of IPv4 and UDP headers and a
23-byte link header. The modem adds a 96-bit physical header. Sending
those 832 bits at 1,000 bits/s takes 832 ms, plus a 100 ms preamble.
Moving closer shortens the flight of each bit. The burst lasts just
as long.

.. figure:: coruna-acoustic.png
   :width: 100%
   :alt: Qtenv shows the 92-byte frame at the ship's modem. SignalTimeInd gives a start of 286.039 s and an end of 286.971 s.

   In Qtenv, stop before event **3089** in ``Telemetry``. Expand
   ``tags → SignalTimeInd`` on the next observation. Subtract the highlighted
   start time from the end time to recover the 932 ms. The chart still
   shows the acknowledgement for the previous reading.

The modem hands the record to the ship’s gateway at 286.971 s.
The gateway immediately requests the terrestrial VHF Data Exchange
service (VDE-TER). The radio searches for an eligible slot at 286.987 s
and again at 293.253 s. It sends **one** data message at 293.973 s.
The slot schedule and random selection in this run account for the
**7.002 s** between submission and transmission.

.. figure:: coruna-delay.svg
   :width: 100%
   :alt: Five bars end at application delivery. The third has the shortest sound travel and the longest wait for VDE access.

   The wait for a slot accounts for 88% of the third reading’s age at
   delivery. Each bar ends when the application receives the reading.
   The ship hears the acknowledgement later.

.. list-table:: Elapsed times for the five observations in ``Telemetry``, run 0
   :header-rows: 1

   * - Sent
     - Sound travel
     - VDE wait
     - Age at shore
     - ACK at ship
   * - 00:35
     - 623 ms
     - 0.751 s
     - 2.333 s
     - 2.466 s
   * - 02:58
     - 260 ms
     - 0.408 s
     - 1.626 s
     - 1.706 s
   * - **04:46**
     - **39 ms**
     - **7.002 s**
     - **7.999 s**
     - **8.266 s**
   * - 06:44
     - 264 ms
     - 0.111 s
     - 1.333 s
     - 1.466 s
   * - 07:58
     - 397 ms
     - 1.471 s
     - 2.826 s
     - 3.466 s

For **04:46**, add 0.039 s of flight, 0.932 s of transmission, 7.002 s
of waiting and about 0.026 s for the radio frame and final forwarding.
The application receives the reading **7.999 s** after sampling. At
**06:44** the sound travels farther, yet a slot opens after just 111 ms.
That reading arrives in **1.333 s**. The last column times the radio
acknowledgement (ACK) from the same sampling instant.

Who received the reading?
-------------------------

Select **02:58** and **Shore app receives**. The counters now show
two readings aboard, two at the application and only one ACK. Follow
the same 41 bytes through the three legs of the trip.

1. **Sound.** The sensor encodes a sample number and temperature in
   18 bytes. Its 23-byte observation header includes source 42, the
   sequence number and the sampling time. The ship’s ``modem.app[0]``
   receives this record on UDP port 2000.
2. **Radio.** The modem passes the record locally to ``ship.terApp``.
   The gateway sends the bytes in VDE-TER Message 92. The station at
   the port acknowledges that transfer with Message 13.
3. **Ethernet.** At the port, ``station.terApp`` also hands the record
   to ``bridge.app[0]``. The bridge puts it in a new UDP datagram for
   ``shore.app[0]`` on port 3000.

.. figure:: coruna-telemetry.png
   :width: 100%
   :alt: The next Qtenv event delivers a 41-byte observation to shore.app[0] on port 3000. The chart still says Awaiting acknowledgement.

   In ``Telemetry``, event **1837** delivers the observation at 179.626 s.
   Read the destination port under ``tags → L4PortInd``. The chart still
   says *Awaiting acknowledgement*. The ship gets its ACK at 179.706 s.

What does an ACK prove?
-----------------------

Select **Ship receives ACK**, then switch from **Port 3000** to
**Unused 3001**. The ``UnboundPort`` run changes only the bridge’s
destination port. The application still listens on 3000. Here is what
the bridge and ship each learn about the second reading.

.. figure:: coruna-port-error.png
   :width: 100%
   :alt: The Qtenv inspector shows an ICMP destination unreachable indication with code 3 at the bridge.

   **Bridge, event 1861.** At 179.626 s the bridge receives an error.
   In ``Icmpv4ErrorInd``, type 3 and code 3 mean the destination port is
   unreachable.

.. figure:: coruna-radio-result.png
   :width: 100%
   :alt: The Qtenv inspector shows VDE_SUCCESS for the ship's second send request.

   **Ship, event 1881.** At 179.706 s the radio reports ``VDE_SUCCESS``
   for request 2. The port station received Message 92 and acknowledged it.

At the end of this run the ship has **five ACKs**, the bridge has five
socket errors and the shore application has **zero observations**.
Count records at the application to measure end-to-end delivery.

What the map and section show
-----------------------------

The ship follows the first 495 seconds of the
:doc:`A Coruña arrival <../../../vdes/coruna/doc/index>`. The ship, sensor
and temperatures are fictional. The
`IEO station table <https://www.seriestemporales-ieo.net/documentos/mapas/tabla_radiales-ieo.pdf>`_
places sampling station E4CO at 43.363° N, 8.370° W and lists a depth of
22 m. The nearest point in the
`IHM 16 m GeoTIFF for ES400412 <https://cdihm.cnig.es/CentroDescargasIHM/detalleArchivo?sec=2066>`_
gives **20.64 m**. The station coordinates are rounded and the two depths
may have different reference levels. The section uses the IHM value,
which leaves about 5.64 m of water below the sensor.

The IHM samples are 16 m apart in World Mercator coordinates, about
11.65 m apart on the ground here. The replay keeps the original samples
and takes the IHM hydrographic reference surface (SRVH) as zero. In
**Depth grid**, numbers give depths in metres and the outlines mark
5 m depth bands. Grey covers both dry cells and gaps in the survey.

The section rotates to join the instrument and receiver. Its horizontal
scale changes with their separation. Each step on the seabed marks a grid
boundary. The solid line follows the direct acoustic link. The dashed
line illustrates a :doc:`surface reflection </doc/src/users-guide/multipath>`
using the mirror image of the receiver. Only the direct signal enters the
packet model. The grid supplies the terrain display. The model omits tides,
seabed interaction and local sound-speed variations.

The simulation uses the same geographic track for the ship and its modem.
It sets altitude to −2 m for the modem before projecting both tracks into
Earth-centred coordinates. The sensor has altitude −15 m. These offsets
approximate depth below a common surface. The radio fixes the geometry at
transmission start. The browser linearly interpolates the short legs
between the simulated ship’s great-circle waypoints.

To compare two stations sharing one receiver, continue with
:doc:`Collecting observations across the Ría de A Coruña <collection>`.

Run and verify
--------------

To open :ned:`CorunaTelemetry` with a release build of ARDORA, run from
the checkout root.

.. code-block:: sh

   source ./setenv
   cd showcases/underwater/coruna
   ardora --release -u Qtenv -i ../../vdes/coruna/images -c Telemetry -r 0
   python3 replay.py --check

Select **Message/Packet Traffic** in the lower pane. Press **Ctrl+F5**
for **Run Until** and choose **Fast (rare updates)**. Enter **1837**,
then select the next message at the left of the timeline to inspect
it. **Next** shows the event about to run. **Sender Event#** in the
log identifies the earlier send. Continue to **3089** for the acoustic
frame. Restart with ``-c UnboundPort`` for **1861** and **1881**.

Select any capture to enlarge it. To match the chart view, clear
**Animate messages** in Qtenv preferences. The icons for ``modem``,
``bridge`` and ``shore`` below the chart are schematic. The modem moves
with the ship.

The check runs both configurations in fresh directories with seed set 1.
It matches source bytes through each local handoff and checks radio
state changes, slot searches, application delivery ages and completion
results against the replay. It also checks the receiver track and each
direct path against every grid cell they cross. Neither original GeoTIFF
is needed for these checks. The :download:`data notes <../data/README.md>`
describe how to reproduce the extract.

Run ``python3 replay.py`` to refresh the embedded data after an intentional
change. The video and Qtenv captures show an earlier run. For the
07:58 observation use the times in the table and the refreshed replay.

The `IHM chart <https://ideihm.covam.es/portal/licencias/>`_ is
© Instituto Hidrográfico de la Marina, for noncommercial use only.
The `MBAR24 licence <https://ideihm.covam.es/documentos/LICENCIA_GENERICA_MBAR24_CDIHM.pdf>`_
applies to the seabed extract. Both views are unsuitable for navigation.

Obra derivada de MBAR24 2024 CC-BY-NC 4.0 ihm.es

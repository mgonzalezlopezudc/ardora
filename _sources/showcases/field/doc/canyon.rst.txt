The race down Monterey Canyon
=============================

The modem at MS2 hears a burst **less than five seconds** after MS1 reports
the sediment flow. The camera at MS2 misses the flow by four and a half
minutes.

Pause on that first burst. Who was supposed to receive it?

.. video:: field-canyon.mp4
   :width: 100%
   :align: center
   :playsinline:
   :alt: Compare the flow and alert markers in January and September, then remove the relay wait.

In the :download:`offline replay <../replay.html>` choose **Monterey Canyon**
and **Jan · wait**. The coral dot shows the second detection. The gold
dot shows when the camera application can act. In this experiment,
delivery to ``ms2.app[0]`` starts the camera immediately.

In the :download:`illustrated guide (PDF) <../Four-places-at-sea.pdf>`,
compare the runs on page 3 and follow the alert from MS1 to the camera on
pages 7–10.

Follow the first burst
----------------------

Launch ``JanuaryWindow`` in ``showcases/field`` and follow the
:ref:`Qtenv instructions <field-qtenv>`. Find MS1 on the right of the
seafloor map and follow the canyon west past the relay to MS2. The
map shows the moorings for the selected deployment. The model uses
geographic coordinates and modem depths to calculate acoustic ranges.

.. code-block:: bash

   ardora --release -u Qtenv -f canyon.ini -c JanuaryWindow -r 0

MS1 detects the flow at simulation second 1. Its radio sends a single
burst at **#9**. In the lower log, two rows share this number. One copy
travels to the relay and another travels farther down the canyon to MS2.

.. figure:: qtenv/canyon-13.png
   :width: 100%
   :alt: Qtenv at event 13 with the relay selected and both copies of sender event 9 in the packet log.

   **#13 · Relay modem.** Expand **tags → SignalTimeInd**. The first
   bit reaches the relay at 2.760790 s. The last arrives at 3.804790 s,
   so the burst lasts 1.044 s.

At **#16** the relay application accepts the 55-byte observation. The
first hop has taken 2.805 s, including 1.761 s of propagation. Keep
watching the other copy of the burst.

.. figure:: qtenv/canyon-19.png
   :width: 100%
   :alt: Qtenv selects the MS2 link layer at 5.565824 s. The IPv4 header still names the relay at 10.1.0.2.

   **#19 · MS2 modem.** Under **dissected data → Ipv4Header** the
   destination is ``10.1.0.2``, the relay. MS2 is ``10.1.0.3``.
   The frame reaches the link layer at MS2 and goes no further there.

When does the camera get its own copy?
--------------------------------------

Both radios remain powered. The gateway holds the record until forwarding
opens at **1,801 s**, exactly 30 minutes after detection. Its queue
wait is slightly shorter because the first hop took time.

.. figure:: qtenv/canyon-22.png
   :width: 100%
   :alt: The relay passes a 55-byte observation to UDP. The requested destination is 10.1.0.3 on port 3000.

   **#22 · Relay output.** Open **tags → L3AddressReq** and
   **L4PortReq**. The relay now addresses MS2 on UDP port 3000.
   The record has spent 1,797.195 s in the queue.

.. figure:: qtenv/canyon-35.png
   :width: 100%
   :alt: Qtenv stops at ms2.app[0] with destination port 3000. The log shows the original burst and the relay transmission.

   **#35 · Camera input.** The second transmission, **#25**, takes
   2.820 s to reach the application. Under **tags → L4PortInd** the
   destination port matches the one requested at the relay.

Subtract the detection time, 1 s, from the arrival time, 1,803.819790 s.
The alert takes **1,802.820 s** to reach the camera. The two logged
detections in January were only **1,532 s** apart.

Does the same delay always lose the race?
-----------------------------------------

Compare ``JanuaryWindow`` with ``SeptemberWindow``. The table gives
elapsed times from the first detection. The last row compares the
delayed alert with the second detection.

.. list-table::
   :header-rows: 1

   * - Interval
     - 15 January 2016
     - 1 September 2016
   * - Time between detections
     - 1,532 s
     - 2,277 s
   * - Immediate forwarding
     - 5.625 s
     - 5.627 s
   * - Delayed forwarding
     - 1,802.820 s
     - 1,802.830 s
   * - Camera with delay
     - 270.820 s late
     - 474.170 s early

Choose **Sep · wait**. The slower September flow leaves nearly eight
minutes to spare. For immediate forwarding, run ``January`` or
``September``. Both acoustic hops together take less than six seconds.
A real camera would also need time to wake.

What came from the field?
-------------------------

The `MBARI field log <https://www.mbari.org/data/coordinated-canyon-experiment-cce-data-report/>`_
supplies the two detection intervals. The current profilers sampled at
30-second intervals and their clocks drifted. The digits in the simulated
delays describe the computation. They do not establish subsecond timing
for the flow. MS1 broke loose during the January event. This comparison
holds each mooring at its deployment position.

The model places modems 65 m above the logged bottom depths and uses
direct sound at 1,500 m/s. The `USGS and CSUMB relief
<https://cmgds.marine.usgs.gov/data/csmp/MontereyCanyon/data_catalog_MontereyCanyon.html>`_
uses earlier surveys. Tap the offline replay map to inspect a 5 m grid
cell. At the September MS1 position the grid reads about 288 m below
NAVD 88, while the deployment log gives 278 m of water. Grid depth
only colours the map.

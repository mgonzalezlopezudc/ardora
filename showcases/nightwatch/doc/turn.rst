Blind Turn
==========

Pause at 183 s. The amber ship appears to cross another vessel's bow.
The two hulls are actually **785 m apart**. The amber outline shows
where shore expects to find the turning ship. Which piece of information
would make that outline change course?

.. container:: night-watch turn

   :download:`Download Night Watch <../night-watch.html>` to replay all
   three experiments offline. Select **Blind Turn**.

   .. raw:: html
      :file: embed.inc

Who is still reporting?
-----------------------

Select **Outage**, then **Turn**. Both ships broadcast position reports
using the Automatic Identification System (AIS). At 100 s the first
ship turns north and its station shuts down. Its last report reached
shore at 91.038 s, while the ship was heading east at 13 knots.

Press **Play**. The blue track bends north. The amber outline continues
east at the last reported speed. A ring marks each report arrival.
Watch which vessel still produces rings as you approach **Crossing**.

In Qtenv, the icons show the network layout. Use the replay for the
ships' positions. In the **Message/Packet Traffic** pane, look for the
sender in **Relevant Hops**. The last three digits of each vessel's
radio identity (MMSI) also tell the ships apart.

.. figure:: qtenv/blind-1630.png
   :width: 100%
   :alt: Blind at 183 seconds. Ship zero has a shutdown badge and its status reads down. Ship one is still transmitting to shore.

   **Blind, before event #1630.** The observer has just sampled both
   tracks. On the left, **stateStr** reads **down** for ``ship[0]``.
   At 181.013 s the burst reaching shore came from ``ship[1]``
   (244001002). It cannot correct the first ship's position.

Switch to **Continuous** at the same instant. Both ships follow exactly
the same routes. This time shore has heard about the turn.

.. figure:: qtenv/clear-2168.png
   :width: 100%
   :alt: Clear at 183 seconds. Ship zero is up and both vessels have recently sent AIS bursts to shore.

   **Clear, before event #2168.** Find ``ship[0]`` (244001001) sending
   at 180.213 s, then ``ship[1]`` at 181.013 s. The extra traffic
   explains why the event number differs at the same simulation time.

Put the ships on a chart
------------------------

At 183 s the last report in **Blind** is 91.962 s old.
:ned:`AisVesselTracker` marks a fix stale after 15 s. It can still
project the reported course and speed for up to 180 s. Here is where
that puts the first ship, in metres east and north of the shore station.

.. list-table::
   :header-rows: 1

   * - Position at 183 s
     - East (m)
     - North (m)
   * - Turning ship on its route
     - 1,556.73
     - 553.75
   * - Shore prediction in Clear
     - 1,556.73
     - 553.55
   * - Shore prediction in Blind
     - 2,111.71
     - 0.00
   * - Crossing ship on its route
     - 2,112.71
     - 0.00

Compare the last two rows. The north coordinates match and the east
coordinates differ by **1.00 m**. Now compare the two actual routes.
The ships differ by 555.98 m east and 553.75 m north, giving a
straight-line separation of **784.70 m**. With continuous reports,
the error in the turning ship's position is only **0.20 m**.

The one-metre comparison uses the crossing ship's true position,
which the experimenter can recover from its route. Shore has only
reports for both vessels. The scenario models no collision alarm.

Why does the error keep growing after restart?
----------------------------------------------

Return to **Outage** and select **Restart**. At 210 s the station
starts listening again. The mobile AIS controller waits 60 s before
selecting a transmission slot. Meanwhile, shore keeps projecting the
old eastbound course. At **Peak error**, the 270 s sample puts the
turning ship **1,605.85 m** from its true position.

.. figure:: qtenv/blind-2457.png
   :width: 100%
   :alt: A burst from ship zero at 270.133 seconds is followed by a pending AIS report at shore.reporting at 270.158 seconds.

   **Blind, before event #2457.** The last burst from ``ship[0]``
   started at 270.133 s. The **Next** and **In** fields show its
   decoded **AIS report** about to reach ``shore.reporting``.
   Step once to process the northbound fix.

The new report reaches shore at 270.158 s, less than a second before
the old fix would have expired. Select **Fresh fix**. At 271 s the
report is 0.842 s old and the position error has fallen to **0.15 m**.

Reproduce the two tracks
------------------------

With the :doc:`release build </install>` ready, start at the ARDORA root.

.. code-block:: sh

   source ./setenv
   cd showcases/nightwatch/turn
   python3 trace.py --check
   ardora --release -u Qtenv -c Blind -r 0 -Xev=1630

Inspect ``ship[0].status`` at this stop. Use **Run Until** with event
#2457 and select the pending report in the timeline. For the control,
launch again with ``-c Clear -r 0 -Xev=2168``. Qtenv stops before the
specified event.

The checker runs both cases through 300 s with seed set 0.
In ``results/Blind-0.csv``, compare the shore observer's ``DELIVERY``
rows for 244001001 with its ``TRACK`` rows for station 5.
The :download:`replay samples <../turn/trace.json>` pair predictions
with positions calculated from the fictional routes once per second
from 0 to 299 s. The local projection approximates distances near the
equator. The samples cannot establish a continuous-time minimum.

To change how long shore keeps predicting, see
:doc:`../../ais/vesseltracking/doc/index`. For another way a receiver
can lose sight of a moving transmitter, dive below the harbour in
:doc:`beam`.

Light Curtain
=============

A survey vehicle climbs past a logger at 30 m depth. Its lamp points
horizontally even as it rises. A wider beam keeps the logger in view
for longer. Why would you ever choose the narrow beam?

.. container:: night-watch beam

   :download:`Download Night Watch <../night-watch.html>` to replay all
   three experiments offline. Select **Light Curtain**.

   .. raw:: html
      :file: embed.inc

Make the same crossing twice
-----------------------------

Select **Ascent**. Switch between **25° wide** and **8° narrow**.
The number is the angle from the beam axis to its edge. Follow the
dotted line at the logger's depth. At the same instant, the logger
sits inside one cone and outside the other.

Each symbol below the vehicle represents one 16-byte reading. A
filled dot means the logger application received it. A cross marks
a missing reading. The vehicle sends its first packet at 0.5 s
and the rest one second apart. Select **Level** to find a packet
both beams deliver.

Why does a nearby packet miss?
------------------------------

Count from zero. The third reading, ``light-pulse-2``, leaves at 2.5 s.
The lamp is 20 m horizontally from the logger and 6 m deeper. Draw
a line from the lamp to the logger. Its angle above horizontal is
arctan(6/20), or **16.7°**. The logger lies outside the 8° cone and
inside the 25° cone. Its own 60° field of view admits the lamp in
both runs.

Qtenv shows the network with fixed icons. Use the replay for the
geometry. In each capture, read the radio's decision in the lower
pane and the application counter **numReceived** on the left.
A radio can start processing a signal and still reject it at the
end of the frame.

.. figure:: qtenv/narrow-56.png
   :width: 100%
   :alt: Narrow at 2.501 seconds. The radio aborts reception of light-pulse-2 and the UDP sink counter remains zero.

   **Narrow, before event #56.** At event #55 the radio logs
   **Reception aborted**. The model assigns zero power outside
   the cone. None of the first three readings has reached the sink.

.. figure:: qtenv/wide-64.png
   :width: 100%
   :alt: Wide at 2.501 seconds. The radio sends light-pulse-2 up the stack and the UDP sink counter reads two.

   **Wide, before event #64.** At event #59 the same packet arrives
   with 4.62 µW. Follow **Sending up** to the application. The sink
   has now received readings 1 and 2.

Find the three readings only the narrow beam delivers
-----------------------------------------------------

Select **Retreat** and press **Play**. The vehicle now backs away
at the logger's depth. Both cones cover the logger. The lamp still
emits 1 W, but a wider cone spreads that power over a larger area.
The water also absorbs light along the way.

At **Far end**, toggle the beam width. Compare the three symbols
just before the final packet. The narrow beam delivered all three
at 17.5, 18.5 and 19.5 s, measured by their send times. The wide
beam missed them. Play to the end and both miss the last reading
at a range of 45 m.

Take the last of those three packets, ``light-pulse-19``. At 19.5 s
the lamp and receiver face each other across **42.5 m** of water.
This time the deciding factor is the logger's **1 µW sensitivity**,
the minimum received power it needs.

.. figure:: qtenv/narrow-411.png
   :width: 100%
   :alt: Narrow at 19.501 seconds. The radio passes light-pulse-19 up the stack and the sink has received eight packets.

   **Narrow, before event #411.** At event #406 the receiver has
   **1.29 µW**. It passes the packet up. This is the eighth and
   final reading delivered by the narrow beam.

.. figure:: qtenv/wide-435.png
   :width: 100%
   :alt: Wide at 19.501 seconds. The radio aborts light-pulse-19 and the sink count stays at fourteen.

   **Wide, before event #435.** At event #434 the receiver has only
   **0.134 µW**. It rejects the packet. The counter still reads 14
   because it includes all the earlier successes.

Why such a large drop? At a given range the illuminated area on a
sphere grows in proportion to 1 − cos(half-angle). The 25° cone
covers about 9.6 times the area of the 8° cone. With the same lamp
power, alignment and water path, the logger collects roughly one
tenth as much light. Scroll right on the radio's reception line to
find the **power** value. Qtenv reports the smaller value in nanowatts,
so 134 nW is 0.134 µW.

Which beam would you take?
--------------------------

.. list-table::
   :header-rows: 1

   * - Vehicle motion
     - Packets sent
     - Delivered at 8°
     - Delivered at 25°
   * - Climb and descent, before 15 s
     - 15
     - 3
     - 12
   * - Retreat and stop, from 15 s
     - 6
     - 5
     - 2
   * - Whole route
     - 21
     - 8
     - 14

If every reading counts equally, choose 25° for this route. It gains
nine readings during the crossing and gives back three on the retreat.
If the last three readings before the stop are essential, choose 8°.

:ned:`OpticalPathLoss` uses beam geometry, projected receiver aperture
and attenuation in uniform water. The logger has a 60° field-of-view
half-angle and 1 µW sensitivity. The replay illustrates the cone.
Its brightness does not measure optical power. The results describe
this route and water model, with no competing transmitter.

Reproduce the crossing
----------------------

With the :doc:`release build </install>` ready, start at the ARDORA root.

.. code-block:: sh

   source ./setenv
   cd showcases/nightwatch/beam
   python3 trace.py --check
   ardora --release -u Qtenv -c Wide -r 0 -Xev=64

The command stops before event #64. Inspect ``logger.app[0]`` and
open the log for ``logger.wlan[0].radio``. Use **Run Until** with
event #435 for the retreat. Launch again with
``-c Narrow -r 0 -Xev=56`` and continue to #411. Match the packet
name across runs. Different numbers of successful receptions produce
different event numbers.

The checker runs ``Narrow`` and ``Wide`` for 21 s with seed set 0. It
pairs each send with a receipt by packet sequence number. In the
:download:`packet trace <../beam/trace.json>`, compare sequences
17–19 and then sequence 20. A missing receipt is marked ``null``.
The clock leaves half a second after the last send.

To compare light with sound on a shared route, continue with
:doc:`../../underwateroptical/doc/index`.

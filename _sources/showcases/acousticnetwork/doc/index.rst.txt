Why can two periodic senders lose every reading?
================================================

The channel sits idle more than half the time. The buoy misses **all 36
readings**. Before blaming the load, look at how much of the run you could
have predicted from the first two packets.

Follow the first two arrivals, then advance both clocks by five
seconds. If the sensors repeat the same timing, the next pair
overlaps in exactly the same way. In ARDORA we can change how a
sender gets access. Compare immediate transmission (ALOHA) with
carrier sense multiple access (CSMA), then increase the load until
even an ideal schedule would run out of time.

.. video:: acousticnetwork-packets.mp4
   :width: 100%
   :align: center

``Csma``, run 0. The sensors initially alternate, then start together at
7.190044 s and again at 8.654044 s. Compare the start times at the left.

Draw the intervals at the receiver
----------------------------------

Suppose each frame lasts one second. A starts at 0 s, B at 0.8 s.
Both sensors are 150 m from the buoy. At 1,500 m/s the leading and
trailing edges of each burst take 100 ms to reach it. Slide both bars
to the right by 100 ms and look for the interval they share.

.. figure:: figures/overlap.svg
   :width: 100%
   :alt: Each arrival is shifted 100 ms from its send. The sink hears both signals from 0.9 to 1.1 s.

   Worked example with 1 s frames. Reading vertically at any instant shows which
   signals are currently being emitted and which have reached the sink,
   illustrating the 0.2 s arrival overlap calculated above.

The buoy hears both signals from 0.9 to 1.1 s. Whether it can
recover one depends on the relative powers and the receiver.
With equal paths the travel time moves both bars equally. Try
:doc:`moving the buoy </doc/src/users-guide/sharing>` to see how
unequal paths can change the overlap itself.

What does each sensor hear?
---------------------------

This :ned:`SharedChannel` experiment places both senders at the
**same coordinates**, even though their icons are separated on
screen. The path to the buoy is 150 m. The path between the senders
is effectively zero. This gives carrier sensing an unusually good
chance of working. Even here, two senders can finish listening and
start at the same instant, as in the video.

.. figure:: media/qtenv-acousticnetwork.png
   :align: center
   :width: 90%
   :alt: Qtenv view of the SharedChannel network showing collocated sensorA and sensorB at upper left, sink at top center, radioMedium, and configurator.

   Use the mobility coordinates for distances. This run keeps all
   three nodes at the same height and separates the sensors from
   the buoy along the x axis.

Follow one 72-byte reading from each UDP source. With **ALOHA**,
:ned:`AcousticInterface` sends as soon as the interface is free. With
**CSMA**, :ned:`AcousticCsmaInterface` listens first and may defer. The two
interfaces also add slightly different headers.

Use the radio start times to see whether listening changed the gap between the
senders. Then count packets at the buoy’s UDP sink. A later start helps only
if the receiver can now separate the two arrivals.

.. literalinclude:: ../omnetpp.ini
   :language: ini
   :lines: 46-54

Run ``Csma`` to 14 s in Qtenv. Find one packet name in the log
and trace it to both listeners. How many readings did the buoy get?

.. figure:: media/qtenv-acoustic-packet.png
   :align: center
   :width: 92%
   :alt: Live Qtenv capture of Csma at 14 s showing UdpBasicAppData-4 through UdpBasicAppData-6 from sensorA and sensorB propagating to sink and the peer sensor.

   The same broadcast medium carries a signal to the destination
   and to the other sensor. The peer can hear the channel become
   busy even though the packet is addressed to the sink. Count
   deliveries at the sink application.

Inspect ``UdpBasicAppData-0``. UDP and IPv4 add 8 and 20 bytes to
the reading. The physical header adds 12 bytes. CSMA adds 17 header
bytes and a 4-byte frame check sequence, bringing the total to 133
bytes. At 1,000 bit/s plus a 100 ms preamble, that takes **1.164 s**.
ALOHA adds 23 MAC bytes instead, for 135 bytes and **1.180 s**.

Solve the five-second puzzle
-----------------------------

Look at run 10, the first repetition with a five-second period.
Under ALOHA the first starts are 1.5721 and 2.7178 s. Their
separation is only 1.1457 s. The last **34 ms** of the first frame
meet the second. The separation stays the same for all 18 pairs.
The sink records zero deliveries.

Shortening both bursts to 1.164 s alone would still leave about
18 ms of overlap. In the paired CSMA run the first starts move to
1.6721 and 2.9361 s. A finishes at 2.8361 s, leaving 100 ms before
B starts. The sink receives all 36 readings. To see the starts,
run either configuration with ``-r 10 --cmdenv-express-mode=false``
and look for ``Transmission started`` in the log.

Estimate saturation before running
----------------------------------

With two sources each sending once every :math:`T` seconds,
the fraction of channel time they would need without any sharing
overhead is

.. math::

   G = \frac{2 \, T_{\text{tx}}}{T}.

At five seconds ALOHA needs 47.2% of the time. Coordination could
fit both frames. At two seconds it needs 118%. Even the shorter
CSMA frames need 116.4%. A schedule that serves one frame at a time
cannot keep up indefinitely.

Run all three loads
-------------------

From ``showcases/acousticnetwork``, use a fresh directory. The
analysis needs Matplotlib and SciPy.

.. code-block:: sh

   runs=$(mktemp -d)
   for c in Aloha Csma; do
       ardora --release -u Cmdenv -c "$c" -r 0..29 --result-dir="$runs" || exit 1
   done
   python3 analyze.py "$runs" --output "$runs/analysis"

Each source draws a start between 1 and 3 s on its own random
stream. This lets you pair the same application starts across
protocols. Within each period, repeat with ten different pairs.
Check the first pair at each load before reading the averages.

.. list-table:: Reports received by the buoy in the first repetition
   :header-rows: 1

   * - Run
     - Period
     - Offered
     - ALOHA
     - CSMA
   * - 0
     - 2 s
     - 90
     - 0
     - 62
   * - 10
     - 5 s
     - 36
     - 0
     - 36
   * - 20
     - 10 s
     - 18
     - 18
     - 18

Generation stops at 90 s. The simulation continues to 120 s so
queued packets have another 30 s to drain. Some successful deliveries
can therefore come after the sources fall silent.

Does the first pair represent the other nine?
----------------------------------------------

.. figure:: figures/csma-delivery.svg
   :align: center
   :width: 100%
   :alt: CSMA delivers a larger share of packets at all three offer intervals.

   Means and 95% Student-t confidence intervals across ten runs per setting. The
   two widest intervals extend below zero because the symmetric Student-t
   formula does not clamp bounds to the [0, 1] range of a ratio.

At the five-second period ALOHA delivers 30% on average.
Run 10 alone would have given a very different impression. CSMA
delivers every report at that period. At two seconds even CSMA
delivers only about 68%, against about 0.4% for ALOHA.

Why did twice as much idle time fail to help?
----------------------------------------------

Read the ten-second result again. Halving the offered rate leaves
ALOHA at the same **30%**. To find out why, plot the first send
time of A against the first send time of B. Each pair fixes the
timing for a whole run.

.. figure:: figures/start-times.svg
   :width: 100%
   :alt: Each period has three pairs in the clear corners and seven pairs in the central band of repeated overlap. Run 10 falls just inside that band.

   Each mark comes from the first two application packetSent events
   of one run. Along the dashed diagonal the two sensors start
   together. Only the two corners allow a full 1.180 s between them.
   Two runs in the right panel have nearly identical starts.

Both start times are still drawn from 1 to 3 s. Even at the shorter
period, the next pair cannot catch up with the current one. Adding
another five seconds simply repeats the same arrangement less often.
The two samples happen to put three pairs each in the clear corners.

**Predict a much larger experiment.** Independent uniform starts
make equal areas of this square equally likely. The square has side
2 s. Each clear triangle has two short sides of length
:math:`2-1.18=0.82` s. Their combined area as a fraction of the
square is :math:`(0.82/2)^2 \approx 0.168`. With these equal paths
and loss of every overlapping pair, expect about **17%** of runs to
deliver everything. Ten trials give a rough estimate. The two-second
case needs a different calculation because the next cycle can intrude.

Try spreading the initial starts over a *whole* period. That changes
the area in which pairs can fall. Adding independent timing jitter
to every report would also break the repetition.

Keep every zero in the delivery average. In a run with no deliveries
there is no delay sample and no way to divide energy by delivered
bytes. Report how many runs contribute to each mean. Then
:doc:`separate the sensors </showcases/underwater/scheduling/doc/index>`
and see when listening can still help.

For the complete set of measurements and analysis details, see the
:download:`README <../README.md>`.

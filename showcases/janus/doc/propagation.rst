How long does a JANUS signal spend in the water?
================================================

A buoy receives the first complete JANUS report at 3.4 s. How
much of that time did the sound spend in the water?

The sensor is 150 m directly below the buoy. At 1,500 m/s the
flight accounts for only 100 ms. Follow the listening interval,
the ANEP-87 baseline frame and its propagation separately. Then
change only the sound speed in ARDORA. Predict which timestamps
will move and which will stay fixed.

A JANUS frame is a short acoustic message that different underwater devices
can exchange. In :ned:`JanusNetwork` the sender’s :ned:`JanusMac` listens
before :ned:`JanusRadio` starts sending. At the buoy :ned:`JanusApplication`
gets the decoded frame only after its last bit arrives. Comparing the
application clocks alone would count both listening and transmission as
travel.

.. figure:: figures/propagation-link.svg
   :width: 100%
   :alt: A 1.1 second frame takes 100 milliseconds to travel 150 meters.

   Spacetime diagram of a 1.1 s JANUS baseline frame crossing a 150 m link.
   Following either the leading or trailing edge of the shaded region shows
   that both boundaries arrive 100 ms later at the buoy.

.. video:: propagation-packets.mp4
   :width: 100%
   :align: center

``PointToPoint``, run 0. The leading edge takes 100 ms to reach the buoy.
Wait another 1.1 s for the complete JANUS frame.

Which timestamps measure range?
-------------------------------

Picture an acoustic packet as a continuous train of sound stretched along the
water column. After :math:`\tau = d / c = 100\text{ ms}` the first bit reaches
the buoy. The sensor still has 1.0 s of the frame left to send. The buoy has
to wait for the last bit before it can deliver the packet. Here, with frame
duration :math:`T_{\text{tx}} = 1.1\text{ s}`, the propagation-to-transmission
ratio is :math:`\beta = \tau / T_{\text{tx}} = 0.1 / 1.1 \approx 0.091`.

On a stationary link, there are two equivalent ways to measure true one-way
propagation delay:

.. math::

   \tau = t_{\text{rx,start}} - t_{\text{tx,start}} = t_{\text{rx,end}} - t_{\text{tx,end}} = \frac{d}{c}.

Both differences yield the exact same travel time. By contrast, subtracting the
start of transmission from the *end* of reception adds the entire 1.1 s frame
duration—an error that at 1,500 m/s would inflate a range estimate by 1,650 m.

Now reduce the sound speed. Both ends of the reception interval should move
later by the extra travel time :math:`\Delta \tau`. The interval stays 1.1 s
wide because the modem sends the same signal.

Inside a JANUS transmission
---------------------------

At t = 0 s, the sensor queues an eight-byte NATO JANUS ANEP-87
baseline packet in the original acoustic frequency band. Both stations operate
in half-duplex mode: each listens before transmitting to verify an idle
channel, and neither can receive while its own transducer is active.

Open ``examples/janus/JanusNetwork.ned`` to inspect the node architecture.
Each :ned:`JanusNode` composes an application, a medium access control module
(MAC), a radio, and a mobility module. The application supplies the payload.
The MAC listens and decides when the radio may send. The radio transmits for
1.1 s. The acoustic medium determines when the signal reaches the peer and how
much power arrives.

.. literalinclude:: ../../../examples/janus/omnetpp.ini
   :language: ini
   :lines: 23-30

The buoy's application start time is set to 31 s—past the 30 s simulation
horizon—so the buoy remains a pure listener throughout the run. Both nodes
share identical horizontal coordinates and differ only in height, forming a
strictly vertical path; the showcase projects height onto the Qtenv canvas so
the two icons appear separated even though their physical :math:`y` coordinates
are identical.

Where the first 3.4 seconds go
------------------------------

Before emitting its first packet, a JANUS ANEP-87 MAC performs an initial
channel observation of 22 consecutive 100 ms windows, totaling
:math:`T_{\text{listen}} = 2.2\text{ s}` on an idle channel. The baseline frame
then occupies :math:`T_{\text{tx}} = 1.1\text{ s}` on the air, and its leading
edge reaches the buoy after τ = 0.1 s. Consequently, the
complete delivery time of the first packet decomposes cleanly as

.. math::

   t_{\text{rx,end}} = T_{\text{listen}} + T_{\text{tx}} + \tau = 2.2\text{ s} + 1.1\text{ s} + 0.1\text{ s} = 3.4\text{ s}.

To verify this timeline in the event log, locate the transmission start on node
0 and match it to the reception start and end on node 1 using the transmission
identifier carried by the reception object. Avoid matching by local application
event numbers, because the two nodes maintain independent counters.

As a quick check of your intuition, imagine doubling the range to 300 m in the
1,500 m/s scenario while keeping the channel idle. Provided the buoy can still
decode the weaker signal, the first packet finishes at 3.5 s—not 6.8 s—because
only the 100 ms propagation leg doubles while :math:`T_{\text{listen}}` and
:math:`T_{\text{tx}}` stay unchanged.

Run the following commands from
``showcases/janus`` using run 0 for the comparison.

Compare the two speeds
----------------------

.. code-block:: sh

   ardora --release -u Qtenv -c PointToPoint
   ardora --release -u Qtenv -c LowerSoundSpeed

In both configurations the sensor listens for 2.2 s, then transmits for 1.1 s.
The buoy starts receiving when the wavefront has crossed 150 m of water. It
delivers the packet when the last bit arrives.

.. list-table::
   :header-rows: 1

   * - Configuration
     - Sound speed
     - First transmission starts
     - First reception starts
     - First reception completes
   * - ``PointToPoint``
     - 1500 m/s
     - 2.2 s
     - 2.3 s
     - 3.4 s
   * - ``LowerSoundSpeed``
     - 1450 m/s
     - 2.2 s
     - 2.303448276 s
     - 3.403448276 s

Dividing 150 m by 1,500 m/s and 1,450 m/s yields propagation delays of 100 ms
and approximately 103.448 ms, respectively—a shift of about 3.448 ms. Both the
first transmission timestamp and the 1.1 s frame duration remain invariant, and
the buoy application delivers six packets in each 30 s run.

.. figure:: figures/propagation.svg
   :alt: The first-packet propagation delay is 100 milliseconds at 1500 metres per second and 103.448 milliseconds at 1450 metres per second.

   Measured first-arrival propagation delay for each configured sound speed.

.. figure:: figures/qtenv-propagation.webp
   :alt: Qtenv at 2.3 seconds shows a JANUS transmission from the lower sensor to the buoy above it.

   Qtenv side view of ``PointToPoint`` at 2.3 s, capturing the instant the first
   signal arrives at the buoy (``node[1]``), 100 ms after departing at 2.2 s.

Inspecting multiple JANUS packets in Qtenv
------------------------------------------

Running ``PointToPoint`` forward to ``25 s`` populates Qtenv's bottom packet
log with the full sequence of periodic 64-bit ``JANUS baseline`` packets:

.. figure:: figures/qtenv-propagation-packets.png
   :align: center
   :width: 92%
   :alt: Live Qtenv capture of PointToPoint at 25 s showing five periodic JANUS baseline packets from node[0] to node[1] at 2.2, 7.2, 12.2, 17.2, and 22.2 s.

   Live Qtenv view of ``PointToPoint`` at ``25 s``. Events ``#24``, ``#54``,
   ``#84``, ``#114``, and ``#144`` transmit ``JANUS baseline`` (protocol
   ``JANUS``, type ``Baseline``) every 5.000 s from ``node[0]`` to ``node[1]``.
   Double-clicking any row opens INET's packet inspector to view the 64-bit
   ANEP-87 header, application payload, and 8-bit CRC alongside the 1.100 s
   ``WirelessSignal`` duration.

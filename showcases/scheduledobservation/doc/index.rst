Where does a reading wait on its way to shore?
==============================================

A seabed sensor takes a reading at 4.430 s. The gateway has it at 5.685 s.
Shore gets it at 14.002 s. Suppose you could shave half a second off the
trip through the water. In this schedule you’d give the reading another
half second to sit in the queue.

Follow source 42, sequence 1. The acoustic path accounts for
**1.255 s**. Another **8.317 s** elapse after the reading reaches
the gateway. In ARDORA, check when the underwater relay has a
usable depth estimate and when each bundle link can send.
Those two conditions govern different parts of the trip.

.. figure:: figures/route.svg
   :width: 100%
   :alt: Acoustic packets pass through a depth-based relay. At the gateway the data enters two scheduled bundle links to shore.

   Two distinct relays govern the observation's fate: an underwater relay that
   requires a valid depth fix, and a DTN bundle relay that requires an open
   contact window. Depths are labeled in meters; the diagram is schematic.

.. video:: scheduledobservation-packets.mp4
   :width: 100%
   :align: center

   ``DbrLive``, run 0. Samples 1 and 3 arrive at the surface four seconds
   apart. The two scheduled bundle transfers reduce the gap to 100 ms at
   shore.

The first relay decides what survives
-------------------------------------

The seabed sensor generates four synthetic observations at 2.430, 4.430, 6.430,
and 8.430 s. Because the direct acoustic link to the surface is too weak,
packets must ascend via Depth-Based Routing (DBR) through an intermediate relay
at 11 m depth. DBR forwards a packet only when the relay has a valid
localization estimate :math:`\hat{z}_{\text{relay}}` showing positive upward
progress toward the surface:

.. math::

   \Delta z = z_{\text{sender}} - \hat{z}_{\text{relay}} > 0

Ranging and observations use separate acoustic media. The first reading
(2.430 s) reaches the relay before it has a position fix. An anchor outage
leaves it without a fix for the third reading (6.430 s). Only sequences 1
and 3 reach the surface.

.. figure:: figures/qtenv-scheduledobservation.png
   :align: center
   :width: 82%
   :alt: Qtenv view of ScheduledObservation showing source, relay, shore, anchor[2], acousticMedium, rangingMedium, recorder, configurator, and the scenario manager.

   The :ned:`ScheduledObservation` topology in Qtenv. Separate
   ``acousticMedium`` and ``rangingMedium`` modules decouple observation
   traffic from localization ranging, while the scenario manager schedules the
   anchor outage.

When each surviving observation enters the surface gateway, the gateway
encapsulates it into a DTN bundle while preserving its *original* subsea
creation timestamp. Every record still expires 30 s after creation regardless
of how long it spent underwater.

At the underwater relay :ned:`RuntimeRangePositionEstimator` turns acoustic
distance measurements into a position. :ned:`RuntimeDepthAdapter` supplies its
depth to :ned:`UnderwaterDbr`. If the estimate is missing, the relay cannot
establish that it is closer to the surface. Look for a transmission here
before investigating the schedule at the buoy. An earlier shore contact cannot
help a reading that never reached the surface.

The second relay decides when to send
-------------------------------------

.. figure:: figures/contacts.svg
   :width: 100%
   :alt: Sequence 1 reaches the gateway at 5.685 s and sequence 3 at 9.685 s. Both wait for the first contact at 11 s and the second at 14 s.

   Blue marks the underwater acoustic journey, teal marks waiting at the
   gateway, navy begins at the first bundle submission, and orange squares mark
   shore delivery. Shaded bands show the two scheduled contact windows.

Both readings wait for the first DTN contact at 11 s. They leave the gateway
100 ms apart and wait at the bundle relay for the shore link to open at 14
s. The sensor took reading 3 a full 4 s after reading 1, but the two reach
shore just 0.1 s apart. Reading 3 is **5.672 s** old on arrival and reading
1 is **9.572 s** old.

Changing packet format at the surface
-------------------------------------

The node named ``sink`` ends the underwater DBR path and starts the DTN
transfer to shore. Expand ``sink`` in Qtenv to see how
:ned:`MarineDbrObservationAdapter` passes the identity of each decoded
observation to :ned:`MarineDtnMultiBearerGateway`. The gateway queues the
observation before offering it to the local bundle agent.

The source advertises a depth of 12 m. The relay estimates its own depth at
11 m, giving it just 1 m of upward progress (Δz = 1 m). The next node is at
10 m. A small depth error can erase that margin, and the source has no
direct acoustic link to the surface.

Track the reading by *(source ID, sequence number)*. Its payload carries
the original creation time. Sequence 1 expires at 4.430 + 30 = 34.430 s
even though it reached the surface at 5.685 s. Restarting the 30 s clock
at the gateway would extend the deadline by the time spent underwater.

Reading the contact plan before the capture
-------------------------------------------

.. literalinclude:: ../contacts.csv
   :language: text

The contact plan defines directed transmission opportunities between bundle
endpoints. Look for two decisions. The gateway can give a record to its local bundle
agent even while the next link is unavailable. The convergence layer, which
carries bundles over that link, decides when it may send the bytes to the next
hop.

Both bundle agents space departures 0.1 s apart. The bundles leave the
gateway at 11.0 s and 11.1 s, wait at the relay and leave again during the
14 s contact. Count delivery when the shore application at
``dtn://shore/app`` decodes the observation. Group events by observation
identity, then by node. In time order alone, the departure of sequence 3 can
look like the next hop of sequence 1.

Which improvement reaches shore sooner?
---------------------------------------

Where did sequence 1 spend its 9.572 s on the way to shore?

.. math::

   D_{\text{e2e}}
   = \underbrace{(5.685 - 4.430)}_{\text{acoustic } 1.255\text{ s}}
   + \underbrace{(11.000 - 5.685)}_{\text{gateway wait } 5.315\text{ s}}
   + \underbrace{3.002}_{\text{DTN transfer \& relay wait}}
   = 9.572\text{ s}

Suppose the acoustic hop takes 0.5 s less. If the first contact still opens
at 11 s, the gateway waits an extra 0.5 s and shore receives the reading at
the same time. Moving the first contact earlier could shift the wait to the
second relay. Find the **last contact window that constrains arrival** and
check whether the earlier hops can get the reading there in time.

Conversely, adding just enough underwater delay to push arrival past the close
of the first contact forfeits the entire opportunity. On scheduled links, a
mean hop delay says very little about end-to-end timeliness near a window
boundary.

Removing one prerequisite at a time
-----------------------------------

Run from ``showcases/scheduledobservation`` with seed set 0. Each run
lasts 40 s, long enough for every observation to reach its 30 s deadline.

.. code-block:: sh

   runs=$(mktemp -d)
   for c in DbrLive NoRelay NoFix; do
       ardora --release -u Cmdenv -c "$c" -r 0 --result-dir="$runs" || exit 1
   done
   python3 summarize.py "$runs"

``DbrLive`` delivers 2 of the 4 readings. ``NoRelay`` disables underwater
forwarding. ``NoFix`` prevents the relay from getting a four-anchor fix. In
both controls, the gateway receives nothing, so the scheduled contacts carry
no readings to shore.

Inspecting ranging, DBR, and DTN packets in Qtenv
-------------------------------------------------

Run ``DbrLive`` in Qtenv to ``15 s`` to observe the concurrent ranging
exchanges, underwater DBR broadcasts, and scheduled DTN bundles in Qtenv's
packet log:

.. figure:: figures/qtenv-scheduled-packets.png
   :align: center
   :width: 92%
   :alt: Live Qtenv capture of DbrLive at 15 s showing synthetic ranging request and reply messages between relay and anchor[0..3] alongside the underwater-to-shore topology.

   Live Qtenv view of ``DbrLive`` at ``15 s``. The bottom packet log captures
   the sequential ``synthetic ranging request`` and ``synthetic ranging reply``
   exchanges (``relay <-> anchor[0..3]``, events ``#900`` and ``#916``) that
   maintain the relay's live depth estimate while the separate data medium
   carries DBR observations upward to ``sink``, ``dtnRelay``, and ``shore``.

See :doc:`../../underwaterranging/doc/index` for localization timing,
:doc:`../../dtncollection/doc/index` for DTN contact expiry, and the
:download:`reproduction notes <../README.md>` for details of the generated
channel.

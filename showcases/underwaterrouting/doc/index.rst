When should a second underwater relay stay silent?
==================================================

One relay gets a reading from a sensor 200 m down to a receiver 20 m below
the surface. The direct signal is too weak. Add a second relay and you’ve
given the reading another way out. You’ve also given it something to
collide with.

Another path gives the reading a second chance, but both relays
use the same acoustic channel. Follow one copy until the other
relay either hears it or decides to send. Check both the number
of readings delivered and the airtime spent on duplicates.

Start with both relays present. Flooding lets both repeat the
message. Depth-based routing (DBR) gives the shallower relay
a head start. Vector-based forwarding (VBF) checks how close
each relay is to the line from source to destination. Compare
the number of transmissions needed for the same three readings.

.. figure:: figures/dense-forwarding.svg
   :align: center
   :width: 100%
   :alt: Both relays forward under flooding. Only relay A forwards under DBR.

   Forwarding paths for the three records in the dense runs (horizontal spacing
   is exaggerated for clarity). Frame counts include the original source
   transmissions.

A packet count can tell you that B stayed silent. To discover why,
look at what B heard and when it decided to wait.

.. video:: underwaterrouting-packets.mp4
   :width: 100%
   :align: center

``DbrDense``, run 0. Follow two selected observations through relay A. The
gap between arrows includes the relay’s forwarding delay.

Each :ned:`MeasuredUnderwaterForwarder` can hear a broadcast from the source
and another copy from a neighbouring relay. Set ``algorithm = "dbr"`` on
:ned:`UnderwaterForwarder` to make this decision from the depth in each
copy. Follow one sequence number at both relays.
At the sink separate the first arrival from later copies. Extra copies consume
airtime even when the count of distinct readings stays at three.

Which relay should spend airtime?
---------------------------------

**Flooding** lets each relay repeat a reading once. The source and
two relays make three transmissions per reading. If one relay can
reach the sink alone, silencing the other saves a third of that
airtime. Which relay should wait?

**Depth-based routing** favours a relay that can carry the packet
farther up. Depth increases downwards. To measure progress, subtract
the candidate's depth from the previous sender's depth.

.. math::

   \Delta d = d_{\text{prev}} - d_{\text{self}}.

From 200 m depth, A at 100 m makes 100 m of progress. B at 130 m
makes 70 m. Both make positive progress and both start a timer.
A gets the shorter wait. B can cancel if it hears A's forwarded
copy in time. Later we will check that last condition in the log.

**Vector-based forwarding** uses the direction to the destination.
Draw a line from the source to the target, then draw a cylinder of
radius :math:`W` around it. This imaginary cylinder is called the
routing pipe. Here the line points straight up, so you only need
the relay's horizontal distance from it.

.. figure:: figures/pipe.svg
   :width: 720px
   :alt: The source and sink lie at x equals zero. The only radio is 20 metres off the axis. An estimated offset of 25 metres still passes the pipe test, but 25.001 metres fails.

   The left panel shows the sparse layout with only relay A.
   Horizontal distances are exaggerated. In the right panel the
   radio stays put. Each row gives the forwarding
   application a different estimate of the very same position.
   The final millimetre is enlarged to show the decision.

A is 20 m from the axis, inside the 25 m pipe. In the dense layout
B also lies 20 m from the axis, on the other side. Both qualify on
distance. A relay can still fail other tests, including hop range.

**What if the pipe tilts?** Measure perpendicular to its axis. Call
the source and destination positions :math:`\mathbf{s}` and
:math:`\mathbf{t}`. The unit vector along the pipe is
:math:`\mathbf{u}=(\mathbf{t}-\mathbf{s})/\|\mathbf{t}-\mathbf{s}\|`.
The magnitude of the cross product gives the perpendicular distance
of the estimated position :math:`\hat{\mathbf{p}}` from that axis.

.. math::

   p_\perp = \|(\hat{\mathbf{p}}-\mathbf{s}) \times \mathbf{u}\| \le W.

Hop-by-hop VBF (HH-VBF) draws a new axis from each forwarder to the
destination. A relay that was outside the original pipe can now be
close to the new axis.

Following a broadcast through the network
-----------------------------------------

Open ``UnderwaterRoutingComparison.ned``. With automatic static
and default IP routes disabled, the application at each node
decides whether to repeat the broadcast. Follow that decision
in :ned:`MeasuredUnderwaterForwarder`.

.. figure:: media/qtenv-underwaterrouting.png
   :align: center
   :width: 90%
   :alt: Qtenv depth cross-section of UnderwaterRoutingComparison showing seabed source, mid-water relays relayA and relayB, and surface buoy sink sharing acousticMedium.

   Qtenv view of :ned:`UnderwaterRoutingComparison` showing the seabed ``source``,
   mid-water relays ``relayA`` and ``relayB``, and surface buoy ``sink``
   sharing ``acousticMedium``.

.. literalinclude:: ../omnetpp.ini
   :language: ini
   :lines: 38-50

At 1, 6 and 11 s source 42 sends the same five bytes, ``water``.
Are those three copies of one observation? Check the sequence
number. It changes for each new reading. A relay preserves both
the source identifier and the sequence number. Use the pair to
count distinct observations at the sink.

The packet permits one relay hop. A and B are alternatives. Neither
can build a longer route through the other. Inspect ``relaySubmitted``
and ``cancelled`` together. A silent relay could have cancelled after
hearing a better copy, rejected the depth in the first packet or
never decoded anything. In :doc:`/doc/src/users-guide/relay-timing`
you can change the relative timing without moving either relay.

Three controls for one forwarding decision
------------------------------------------

1. In the **sparse** layout, B has no acoustic interface or forwarding
   application. Measure the cost of waiting at A when it is the only
   candidate.
2. In the **dense** layout, both relays participate. Count how many
   extra copies the sink hears. Can B finish decoding A's copy before
   its own timer fires?
3. In the **void** layout, both relays have their interfaces and
   applications disabled. Check that the source still submits three
   frames. Changing a timer cannot restore a missing path.

The configuration gives the pipe radius in millimetres. Use 25,000
for 25 m. A relay inside the pipe can still cancel its transmission
if it hears a better copy in time.

Count transmission time too. A VBF frame carries position fields.
Nine VBF frames and nine flooding frames can occupy the channel for
different lengths of time.

Why does B cancel if it hears the source first?
-------------------------------------------------

Run ``DbrDense`` in Qtenv to ``2.5 s`` to inspect the broadcast forwarding
packet emitted by the seabed source:

.. figure:: media/qtenv-dbr-packet.png
   :align: center
   :width: 92%
   :alt: Live Qtenv capture of DbrDense showing event #17 at 1.000 s broadcasting underwater observation from source to relayA, relayB, and sink on 255.255.255.255:5555.

   Event ``#17`` at 1.000 s is a single UDP broadcast from
   ``10.0.0.1:5555`` to ``255.255.255.255:5555``. The arrows show the
   destinations of the signal. Each receiver finishes listening at
   a different time.

Open ``underwater observation`` in the packet inspector. Inside the
UDP payload, find ``originId`` (42) and ``sequenceNumber``. Follow
that pair through the packet log. The sender changes at each hop.
The pair still identifies the original reading.

B finishes receiving at 1.098534 s, about **19.45 ms before A**.
A's timer is 200 ms shorter, so A still sends first at 1.451320 s.
B finishes decoding that copy at 1.534654 s and cancels its own
transmission, scheduled for 1.631867 s. Check ``cancelled`` at B
as well as the packet count at the sink. A lost copy would also
leave the sink with a single receipt.

Use :doc:`the relay timing calculation </doc/src/users-guide/relay-timing>`
to predict how short you can make the wait before both relays transmit.
For DBR look for the previous forwarder's depth in the packet. For
VBF and HH-VBF inspect the source, target and forwarder positions
and the pipe radius. All three also carry a creation time and a
remaining hop budget.

Running the showcase
--------------------

Run from ``showcases/underwaterrouting``.

.. code-block:: sh

   result_dir=$(mktemp -d)
   for config in FloodingSparse DbrSparse VbfSparse FloodingDense DbrDense VbfDense FloodingVoid DbrVoid VbfVoid; do
       ardora --release -u Cmdenv -c "$config" -r 0 --result-dir="$result_dir" || exit 1
   done
   python3 summarize.py "$result_dir"

What did the second relay buy?
-------------------------------

In these runs, all three readings arrive with either one relay or two.
With neither relay, none arrive. The extra relay changes the cost of
delivery. Here are the measurements for the dense layout.

.. list-table:: Three readings with both relays available
   :header-rows: 1

   * - Rule
     - Frames sent
     - Extra copies at sink
     - Total transmit time
   * - Flooding
     - 9
     - 3
     - 450 ms
   * - DBR
     - 6
     - 0
     - 300 ms
   * - VBF
     - 9
     - 3
     - 568 ms

Divide the last column by the number of frames. A flooding frame
lasts 50 ms, a VBF frame about 63 ms. The total counts each radio's
transmit time even if two radios transmit simultaneously. These
runs tell us the cost when A is reliable. To measure the value of
a backup, you would also need cases where A cannot reach the buoy.

Move the estimate and leave the radio alone
--------------------------------------------

Go back to the single relay in the pipe diagram. Predict which
estimates prevent forwarding. Reuse the directory from the first
experiment so the two sparse baselines are available.

.. code-block:: sh

   for config in DbrDeeperEstimate DbrNoProgressEstimate VbfPipeEdgeEstimate VbfOutsidePipeEstimate; do
       ardora --release -u Cmdenv -c "$config" -r 0 --result-dir="$result_dir" || exit 1
   done
   python3 summarize.py --estimate-bias "$result_dir"

* **DBR.** Give A a depth of 130 m. It now waits like B and mean
  delivery time rises from 0.556 to 0.756 s. At 200 m estimated
  depth it sees no progress. All three source frames reach A, yet
  A forwards none.
* **VBF.** Give A an x coordinate of −25 m. All three readings still
  arrive, though the mean delay rises from 0.813 to 0.858 s. At
  −25.001 m the relay rejects all three. The millimetre tests the
  inclusion of the boundary. It says nothing about the precision of
  an underwater positioning system.

Now let the relay estimate its position from
:doc:`acoustic replies <../../underwaterranging/doc/index>`.
Will an error along the pipe have the same effect as an error
across it?

What if the source discovers a route first?
--------------------------------------------

Ad hoc On-Demand Distance Vector (AODV) routing sends a route
request and waits for a reply before sending data along a unicast
route. Its timer must allow for the acoustic journey in both
directions. Try the three cases with the AODV feature enabled.

.. code-block:: sh

   routes=$(mktemp -d)
   for config in AodvAcoustic AodvDefaultTimers AodvVoid; do
       ardora --release -u Cmdenv -f aodv.ini -c "$config" -r 0 --result-dir="$routes" || exit 1
   done
   python3 summarize.py --aodv "$routes"

With a 200 ms estimate of the time to traverse one hop, the network
sends four control frames. With the 40 ms default the source retries
before the first reply arrives. The network sends six control frames
and spends an extra 89 ms transmitting. Both runs deliver three
records with the same mean delay of 0.343 s. A delivery plot alone
would hide the premature retry.

The :download:`README <../README.md>` includes the full set of AODV controls and
the summary command.

Underwater Forwarding at a Coastal Observatory
==============================================

A sensor at 200 m depth sends three readings to a receiver 20 m
below the surface. The receiver cannot decode the source directly.
One relay could do the job. Would a second one help?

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

What happens when a relay must estimate its own depth from live acoustic
measurements rather than a static configuration? Compare these configured
positions with :doc:`live acoustic ranging <../../underwaterranging/doc/index>`.

.. video:: underwaterrouting-packets.mp4
   :width: 100%
   :align: center

``DbrDense``, run 0. Follow two selected observations through relay A. The
gap between arrows includes the relay’s forwarding delay.

Which relay should spend airtime?
---------------------------------

Consider a single observation in the dense two-relay layout. Flooding with
duplicate detection allows each relay to forward a given sequence number once,
producing one source frame plus two relay frames—three frames per observation,
or nine frames across three observations. Eliminating one redundant relay per
observation cuts total transmissions from nine to six, provided the surviving
relay can still reach the sink.

**DBR coordinates relays through vertical depth progress.** Upon receiving a
packet advertising the previous sender's depth :math:`d_{\text{prev}}`, a
candidate relay at depth :math:`d_{\text{self}}` computes its upward progress

.. math::

   \Delta d = d_{\text{prev}} - d_{\text{self}}.

Only candidates with positive progress (Δd > 0) are eligible to
forward, and each schedules a holding time :math:`T_{\text{hold}}(\Delta d)`
that decreases monotonically with :math:`\Delta d`. Here, a relay at 100 m
hearing a sender at 200 m achieves Δd = 100 m, whereas a
relay estimating its depth as 130 m sees only Δd = 70 m and
therefore waits longer. That extra hold gives the shallower candidate time to
transmit first; if the deeper relay overhears that forwarded copy before its own
timer expires, it cancels its scheduled transmission.

**VBF constrains relays to a virtual routing pipe.** Imagine stretching a
straight line from the source :math:`\mathbf{p}_{\text{src}}` to the target
:math:`\mathbf{p}_{\text{dst}}` along unit vector
:math:`\hat{\mathbf{v}} = (\mathbf{p}_{\text{dst}} - \mathbf{p}_{\text{src}}) / \|\mathbf{p}_{\text{dst}} - \mathbf{p}_{\text{src}}\|`.
A relay at estimated position :math:`\hat{\mathbf{p}}` belongs to a virtual
cylinder of radius :math:`W` only if its perpendicular offset from the routing
axis satisfies

.. math::

   p_\perp = \bigl\|(\hat{\mathbf{p}} - \mathbf{p}_{\text{src}}) \times \hat{\mathbf{v}}\bigr\| \le W.

In this vertical layout you can put the equation aside and read the
horizontal distance on the chart. Both relays are 20 m from the
axis, so both fit inside the 25 m pipe. Move the *estimate* of one
relay outwards by 6 m. Its radio can still hear the source, but at
26 m the relay rules itself out. You can try this with just one
relay below.

Hop-by-hop VBF (HH-VBF) draws a new axis from each forwarder to the
destination. A relay that was outside the original pipe can now be
close to the new axis.

Following a broadcast through the network
-----------------------------------------

Begin with the dense layout in ``UnderwaterRoutingComparison.ned``. Automatic
static and default IP routes are intentionally disabled in the common
configuration; instead, every node runs :ned:`MeasuredUnderwaterForwarder`, which
implements the forwarding decision directly at the application layer so that
relay selection remains transparent and independent of IP route discovery.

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

The source carries identifier 42 and emits the five-byte payload ``water`` at
1, 6, and 11 s. An incrementing sequence number distinguishes each observation
even though the payload bytes are identical, and forwarders preserve both the
origin identifier and sequence number when relaying. Counting deliveries purely
by payload string would collapse all three observations into one, whereas
counting raw receptions would erroneously credit duplicate copies as new data.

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

Evaluate protocol efficiency using both frame counts and total airtime. Because
Flooding, DBR, and VBF carry different control metadata in their headers, equal
frame counts do not necessarily consume equal channel airtime. The final AODV
control shifts away from stateless broadcast forwarding altogether by
discovering a unicast route before sending application data.

Inspecting Underwater Forwarding Packets in Qtenv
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

Running the Showcase
--------------------

Run from ``showcases/underwaterrouting``.

.. code-block:: sh

   result_dir=$(mktemp -d)
   for config in FloodingSparse DbrSparse VbfSparse FloodingDense DbrDense VbfDense FloodingVoid DbrVoid VbfVoid; do
       ardora --debug -u Cmdenv -c "$config" -r 0 --result-dir="$result_dir" || exit 1
   done
   python3 summarize.py "$result_dir"

Results
-------

All three forwarding protocols deliver all three observations in both the sparse
(one-relay) and dense (two-relay) topologies. In the dense topology, Flooding
and VBF each transmit nine frames in total and produce three duplicate receipts
at the sink, whereas DBR suppresses the redundant relay, transmitting only six
frames with zero extra receipts. In the void topology without a reachable relay,
all three configurations deliver nothing.

Complete latency and airtime measurements for every configuration are reported
in the :download:`README <../README.md>`.

Static Relay Estimate Bias
--------------------------

Holding the physical node positions fixed in the single-relay layout, we can
perturb the depth or position estimate supplied to the forwarding application to
quantify sensitivity to localization error. Supplying a depth estimate 30 m
deeper adds 0.2 s to DBR delivery latency because the reduced apparent upward
progress lengthens the holding timer; setting the depth estimate equal to the
source depth eliminates upward progress entirely and stops relaying. Under VBF,
the relay still forwards when its estimate sits exactly on the 25 m pipe
boundary, but rejects packets as soon as the estimate moves 1 mm outside it—even
though all three source packets reach the relay in every run.

The :download:`README <../README.md>` lists all six bias configurations, the
summary command, and the measured results.

AODV on the Sparse Route
------------------------

With the AODV feature enabled, an alternate configuration routes unicast UDP
traffic through the single relay. Both a 200 ms acoustic traversal-time estimate
and the default 40 ms estimate deliver all three records, but the overly short
40 ms terrestrial default triggers a premature route-request retry before the
first route reply has time to return across the acoustic channel. Moving the
relay out of range prevents delivery as expected.

.. code-block:: sh

   ardora --debug -u Cmdenv -f aodv.ini -c AodvAcoustic -r 0

The :download:`README <../README.md>` includes the full set of AODV controls and
the summary command.

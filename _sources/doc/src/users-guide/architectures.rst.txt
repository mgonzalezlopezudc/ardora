25. Underwater network architectures
====================================

.. image:: ../chapter-art/users-guide/architectures.webp
   :class: chapter-art
   :width: 100%
   :alt: A seabed sensor, a hovering vehicle and a gateway buoy form a path toward a coastal laboratory.

A seabed instrument must deliver a reading to a shore laboratory. A buoy
is at the surface, and a vehicle can visit the instrument. Which path should
you provision? First decide when the reading must arrive and which contacts
exist. A relay, a mobile collector and a direct link can have the same
endpoints but very different waiting times and failure modes.

Three ways to reach the surface
-------------------------------

A **direct link** sends from instrument to buoy in one acoustic hop. It
requires a sufficiently strong, decodable signal over the entire path. A
**relay chain** uses intermediate receivers. Each receives and retransmits
on a shorter hop, consuming airtime and power while potentially improving
the link budget. A **mobile collector** travels close enough to collect a
reading and carries it to another contact. The sensor must store the reading
until the encounter, and the delivery time includes the vehicle's travel.

.. figure:: maritime/underwater-routing-geometry.svg
   :width: 100%
   :alt: Underwater source, candidate relays and surface receiver with depth and geographic forwarding geometry.

   The left and middle panels show alternative ways to select a relay.
   The right panel shows anchors used to estimate position. A forwarding
   protocol can only use that position if an estimate is available to it.

Consider a 1 km straight path at 1,500 m/s. Propagation alone takes 0.667 s.
Two 500 m hops have the same total propagation time, but the relay must also
finish receiving and transmit a second frame. If each hop succeeds with
probability 0.9 independently and there is no retry, delivery is 0.81.
Compare this with the direct link's actual success probability. Shorter
paths do not by themselves prove higher end-to-end reliability. The
independence assumption can fail when both hops share interference or
geometry changes.

A mobile collector that meets the instrument every hour can wait almost an
hour before receiving a newly sampled reading. If collection and delivery
contacts are separate, their order matters. A delivery contact before
collection cannot carry the future reading. Later chapters develop this
store-carry-forward timing and expiration in :doc:`Chapter 40 <ch-bundles>`.

Test whether a relay is necessary
---------------------------------

The :doc:`underwater routing experiment </showcases/underwaterrouting/doc/index>`
provides sparse, dense and void layouts with the same source workload. The
source offers three readings. The sparse layout enables one relay and
the dense layout enables two. The **void** layout disables the acoustic
interfaces and forwarding applications on both relays. Their icons
can still appear on the canvas.
For the supplied geometry three readings reach the sink in sparse and dense
runs, and none in void runs. The direct signal alone is insufficient in
this scenario. This is a result for the specified geometry and receiver,
not a universal acoustic range.

Run from ``showcases/underwaterrouting`` with an activated release build.

.. code-block:: sh

   results=$(mktemp -d)
   for config in FloodingSparse DbrSparse VbfSparse FloodingDense DbrDense VbfDense FloodingVoid DbrVoid VbfVoid; do
       ardora --release -u Cmdenv -c "$config" -r 0 --result-dir="$results" || exit 1
   done
   python3 summarize.py "$results"

Read the three flooding rows first. A relay forwards the first copy
of each reading it hears. Compare source submissions, unique deliveries
and total transmissions. Then repeat for depth-based routing (DBR)
and vector-based forwarding (VBF), which restrict who can forward.
Compare ``airtime_s`` as well as ``acoustic_frames``. In this experiment
a flooding or DBR frame is 98 bytes and a VBF frame is 130 bytes.
At 19,600 bit/s with a 10 ms preamble, that means **50.0 ms** and
**63.1 ms** respectively. Equal packet counts can occupy different
amounts of channel time.

If the void result differs, check which interfaces are enabled and whether
the sink receives the direct signal. Duplicate receipts are not new readings.
The relay rule and actual holding times are examined in :doc:`Chapter 26 <relay-timing>`.

Exercises and sources
---------------------

1. With two independent 0.8-success hops and no retry, calculate end-to-end
   success. It is 0.64. A direct link with 0.7 success would deliver more
   often under those assumptions.
2. A collector arrives at minute 30 and reaches the buoy at minute 50.
   A sample ready at minute 31 misses that collection. It cannot reach
   shore at minute 50 through that visit.
3. Run the sparse and void controls above. Check the source offered three
   readings in both before treating the missing deliveries as a routing gap.

See :doc:`Chapter 20 <channel-models>` for the physical link assumptions and the
:doc:`routing experiment </showcases/underwaterrouting/doc/index>` for the
scenario and counters. Continue with :doc:`Chapter 26 <relay-timing>` to decide which
eligible relay should transmit.

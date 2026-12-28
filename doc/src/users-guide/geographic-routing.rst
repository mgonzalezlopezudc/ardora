27. Geographic and link-aware routing
=====================================

.. image:: ../chapter-art/users-guide/geographic-routing.webp
   :class: chapter-art
   :width: 100%
   :alt: A source and several moored relays stand at different depths along a steep underwater ridge.

A relay hears a packet but estimates that it lies just outside the forwarding
corridor. Should it transmit? Geographic forwarding uses an estimated position
to restrict who may relay. This can save transmissions, but a position error
or a gap in eligible relays can block a usable acoustic path.

From position to a forwarding decision
--------------------------------------

Vector-based forwarding (VBF) draws a line from source to destination and a
cylindrical **routing pipe** around it. A relay must lie close enough to the
axis to qualify. Hop-by-hop VBF (HH-VBF) instead draws a new pipe from the
previous forwarder to the destination. It can admit a relay outside the
original pipe, though a new pipe cannot create a missing physical link.

.. figure:: maritime/underwater-routing-geometry.svg
   :width: 100%
   :alt: Depth based forwarding and a geographic forwarding pipe shown alongside position estimation anchors.

   Depth-based routing uses upward progress. VBF needs a position relative
   to the pipe. A receiver inside the pipe still needs to decode the packet
   and pass the other forwarding checks.

Let source and target positions be :math:`\mathbf{s}` and :math:`\mathbf{t}`.
The unit direction is :math:`\mathbf{u}=(\mathbf{t}-\mathbf{s})/\|\mathbf{t}-\mathbf{s}\|`.
For estimated relay position :math:`\hat{\mathbf{p}}` and pipe radius
:math:`W`, the perpendicular-distance test is

.. math::

   \| (\hat{\mathbf{p}}-\mathbf{s}) \times \mathbf{u} \| \leq W.

The length of this cross product gives the perpendicular distance
because the axis vector has length one.
For a vertical pipe, the test reduces to horizontal distance from its axis. A relay
20 m off the axis is inside a 25 m pipe. An estimate of 25 m is on the
boundary and 25.001 m is outside. The relay has not moved. A
millimetre boundary check verifies a rule, not millimetre positioning
accuracy at sea.

A route also needs usable links. A geometrically attractive next hop may be
unreachable or have a stale quality estimate. A link-aware choice needs a
specified measurement window, direction and age as well as a target. Depth
progress, pipe membership and observed reception measure different things.
None alone proves a complete route or guarantees the next packet will decode.

Which relay should forward the packet?
---------------------------------------

In these examples, each receiver decides whether to pass on a packet.
The forwarding logic runs above UDP and uses its own rules to choose
relays. The IPv4 routing table alone cannot tell you which relay will
transmit next.

Give each participant a distinct ``originId``. At the source, set the
payload, the maximum number of hops and the age limit. Keep these
settings fixed when you compare forwarding rules.

In ``showcases/underwaterrouting``, compare the dense, sparse and void
topologies. For each packet a relay hears, ask what information it
needs before it can forward that packet.

* **Has it seen the packet before?** :ned:`UnderwaterFlooding` forwards
  the first copy after a small random delay. Count relay transmissions
  as well as distinct deliveries to measure the cost of flooding.
* **Is it shallower than the previous sender?** :ned:`UnderwaterDbr`
  uses depth-based routing (DBR). A relay at 100 m receiving from a
  sender at 200 m makes Δd = 200 − 100 = 100 m of upward
  progress. More progress gives a shorter wait. A deeper candidate
  can cancel its transmission if it hears a qualifying copy in time.
* **Is it close enough to the source-to-sink line?** :ned:`UnderwaterVbf`
  uses vector-based forwarding (VBF). It limits participation to a
  cylinder around that line. Compare ``VbfPipeEdgeEstimate`` with
  ``VbfOutsidePipeEstimate``. A small position error can put a relay's
  estimate outside the cylinder even when its radio hears the packet.
* **What if the previous relay is off that line?** :ned:`UnderwaterHhVbf`
  draws a new cylinder from the previous forwarder to the target at
  each hop. A relay outside the original cylinder may now qualify.
  A gap with no eligible neighbors can still stop delivery.

A shallower relay may hear the packet later than its deeper neighbour.
The :doc:`relay timer chapter <relay-timing>` calculates whether it can still
win the race and prevent a duplicate. Configure positions in metres.
Radius and range parameters ending in ``Mm`` take millimetres.

.. figure:: maritime/qtenv-underwaterrouting.png
   :width: 72%
   :alt: Qtenv canvas of the DbrDense multi-hop underwater routing showcase.

   ``DbrDense`` in ``showcases/underwaterrouting`` opened in Qtenv, showing the
   multi-hop seabed-to-surface relay geometry.

Compare estimates without moving the radio
------------------------------------------

In ``showcases/underwaterrouting`` use a release build and run the following.

.. code-block:: sh

   results=$(mktemp -d)
   for config in DbrSparse VbfSparse DbrDeeperEstimate DbrNoProgressEstimate VbfPipeEdgeEstimate VbfOutsidePipeEstimate; do
       ardora --release -u Cmdenv -c "$config" -r 0 --result-dir="$results" || exit 1
   done
   python3 summarize.py --estimate-bias "$results"
   grep -E 'relayA.app\[0\] (outOfRange|relaySubmitted) ' "$results"/Vbf*Estimate*.sca

Read the mean delay alongside the delivery count. The radio stays
20 m off the axis at 100 m depth throughout.

* **DBR.** Raising the estimated depth from 100 to 130 m reduces
  upward progress by 30 m. That adds one round trip to the
  :doc:`holding time <relay-timing>`. The mean delay rises from
  0.556 to 0.756 s. At 200 m the relay sees no progress and
  forwards nothing.
* **VBF.** Moving the estimated offset from 20 to 25 m increases
  mean delay from 0.813 to 0.858 s. All three readings still arrive.
  The relay gives positions nearer the axis a shorter wait. Moving
  the estimate to 25.001 m takes it outside the pipe. Now the relay
  rejects all three.

In the last run, ``outOfRange`` rises from zero to three while
``relaySubmitted`` falls from three to zero. The relay decoded each
packet well enough to test its coordinates. The same counter can also
flag an estimated hop longer than 150 m. Here the estimated hop is
only about 103 m, so the pipe test explains the rejection.
See the :doc:`routing experiment
</showcases/underwaterrouting/doc/index>` for the full control set.

Exercises and sources
---------------------

1. For a vertical pipe of radius 25 m, classify offsets 20, 25 and
   25.001 m. The first is inside, the second is on the included boundary
   and the third is outside.
2. Move the estimated position along the pipe without changing its
   perpendicular offset. The pipe-distance test is unchanged, though
   other hop or progress checks may change.
3. Use the 100 m depth difference and 25.001 m estimated offset to
   check the hop length. The result is about **103.08 m**. The physical
   offset remains 20 m, so the actual path is still **101.98 m**.

The :doc:`routing experiment </showcases/underwaterrouting/doc/index>`
describes the modeled algorithms and fixtures. Position estimates and their
availability are developed in :doc:`Chapter 29 <ch-underwater>`. Continue with
:doc:`Chapter 28 <reliability>` to account for retries and their cost.

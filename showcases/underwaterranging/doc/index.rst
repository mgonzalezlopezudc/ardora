Why can a better position fix stop forwarding?
==============================================

A sensor 120 m deep sends four readings towards a receiver at
60 m. A relay at 90 m could help. Give that relay its exact depth
and it forwards nothing. Give it a biased estimate and all four
readings arrive. Which depth did the source put in its packet?

Depth-based routing compares the sender's advertised depth with
the relay's local estimate. The evaluator alone can compare those
two values with the physical positions. Trace the comparison
through the first ranging fix in ARDORA.

First inspect the depths in the packets. Then change just one number
and repeat the experiment. Keep separate records of where the relay
is, where it thinks it is and whether it has any estimate at all.

.. figure:: figures/fix.svg
   :width: 100%
   :alt: The fix is valid from 2.562 to 5.743 s and again from 8.215 s. Only records 1 and 3 reach the sink.

   Event timeline for ``DbrLive``. Follow each sequence number from left to
   right. Did the relay have a usable fix when it received the frame?
   Compare readings 0 and 1 before looking at the sink.

.. video:: underwaterranging-packets.mp4
   :width: 100%
   :align: center

``DbrLive``, run 0. Watch the first two anchor exchanges, then compare
samples 0 and 1. Only the second of these reaches the sink through the
relay.

Trace a single decision through :ned:`RuntimeRouting`.
:ned:`RuntimeRangePositionEstimator` turns timed acoustic replies into a
position. :ned:`RuntimeDepthAdapter` supplies its depth to
:ned:`UnderwaterDbr`. Read the depth in the incoming packet next to that
estimate. The relay cannot use the sensor’s position on the simulation map to
correct what the sensor wrote.

Navigation studies
------------------

Explore how a moving vehicle uses individual ranges, schedules the next
exchange and decides when it has reached a waypoint.

.. toctree::
   :maxdepth: 1

   fusion
   adaptive-ranging
   waypoint-navigation
   anchor-selection

From a timed reply to a position
--------------------------------

An **anchor** is a station whose surveyed coordinates the relay
knows. The relay asks the anchor to reply. In this experiment the
relay starts timing at the **end** of its request and stops at the
**start** of the returning reply. That interval already excludes
both frames' airtime. Subtracting either duration again would
underestimate the distance.

The anchor includes its own turnaround time in the reply. Each
station measures a duration on its own clock, so the two clocks can
have different origins. Their rates still matter. With durations
corrected to seconds, symmetric travel and sound speed
:math:`c = 1500` m/s, the range is

.. math::

   r_i = \frac{c}{2}\bigl(t_{\text{RTT},i} - t_{\text{turnaround}}\bigr).

For instance, a remaining round-trip flight time of 120 ms corresponds to 60 ms
each way, or a range of 90 m.

Geometrically, each range :math:`r_i` constrains the unknown 3D relay position
:math:`\mathbf{p} = (x, y, z)` to a sphere centered on anchor
:math:`\mathbf{a}_i`:

.. math::

   \|\mathbf{p} - \mathbf{a}_i\| = r_i, \qquad i \in \{1, 2, 3, 4\}.

A second sphere intersects the first in a circle, and a third generally reduces
that circle to two mirror-image candidate points. Adding a fourth anchor outside
the plane of the first three resolves the mirror ambiguity and yields a unique
3D fix. Because the relay polls the anchors sequentially, multilateration
assumes all four ranges describe a single common position—an assumption satisfied
here because every node is stationary.

Now imagine shifting every surveyed anchor coordinate upward by the same
constant offset :math:`\boldsymbol{\delta}`:
:math:`\mathbf{a}_i' = \mathbf{a}_i + \boldsymbol{\delta}`. Every relative
vector :math:`\mathbf{p}' - \mathbf{a}_i' = (\mathbf{p} + \boldsymbol{\delta}) - (\mathbf{a}_i + \boldsymbol{\delta}) = \mathbf{p} - \mathbf{a}_i`
remains unchanged, so the shifted solution :math:`\mathbf{p}' = \mathbf{p} + \boldsymbol{\delta}`
fits every measured range with zero residual. No internal consistency check can
detect a common datum shift in the anchor survey—yet because DBR relies on
absolute depth, that otherwise invisible survey error directly alters routing.

The depth written into the packet
---------------------------------

DBR compares the depth advertised by the previous sender against the relay's
local depth estimate, forwarding only when the relay appears shallower
(:math:`\Delta d = d_{\text{prev}} - d_{\text{self}} > 0`). In this experiment,
the **source advertises 34 m**, whereas the physical source, relay, and sink
actually sit at depths of 120, 90, and 60 m. Decoupling the configured packet
depth from the physical geometry creates a sharp diagnostic test:

.. list-table::
   :header-rows: 1

   * - Relay input
     - Progress at the relay
     - Delivered
   * - ``DbrIdeal``
     - 34 − 90 = −56 m
     - 0 of 4
   * - ``DbrReplayBias``
     - 34 − 4 = +30 m
     - 4 of 4
   * - ``DbrLive``
     - +30 m while a fix is available
     - 2 of 4

In ``DbrLive``, the relay ranges sequentially against four anchors whose
surveyed positions are shifted 86 m upward relative to the simulated physical
geometry. Because all inter-node distances are preserved, multilateration
converges cleanly—but shifts the estimated relay depth from its true 90 m to
4 m. The relay therefore believes it offers +30 m of upward progress whenever it
holds a valid fix, demonstrating that a mathematically valid fix can still carry
a severe absolute bias.

How the relay acquires and loses a fix
--------------------------------------

The relay performs two concurrent tasks on separate acoustic media: its
observation application listens for data packets from the source, while its
ranging endpoint polls the four anchors and feeds range measurements into a
position estimator. Separating the two acoustic media guarantees that a dropped
data packet during a fix outage cannot be confused with an acoustic collision
against a ranging probe.

The first ranging cycle begins at 100 ms, polling anchors a, b, c, and d in
sequence with a 10 ms inter-anchor interval (with each cycle's total duration
also including requests, replies, and acoustic flight times). The estimator's
anchor survey places three anchors at a height of −5 m and the fourth at −1 m,
compared with their physical heights of −91 m and −87 m. Subtracting anchor a's
surveyed coordinates from the other three yields three mutually orthogonal
vectors of length 4 m, forming a well-conditioned non-coplanar 3D geometry.

.. figure:: figures/ranging-architecture.svg
   :align: center
   :width: 100%
   :alt: Architecture diagram of RuntimeRouting showing four noncoplanar anchors on a dedicated rangingMedium feeding endpoint, estimator, and adapter into UnderwaterDbr on the relay, which forwards packets from source to sink over a separate acousticMedium.

   Dual-medium architecture of :ned:`RuntimeRouting` in
   ``showcases/underwaterranging``. Four noncoplanar anchors on the dedicated
   ``rangingMedium`` supply sequential two-way ranges to the relay's
   ``endpoint`` and ``estimator``; ``adapter`` feeds live depth into
   :ned:`UnderwaterDbr`, gating forwarding over the separate data
   ``acousticMedium``.

An anchor can stop answering while the relay still has a usable fix.
The estimator accepts ranges up to five seconds old. A newer failed
exchange can invalidate a range sooner. To tell which happened, compare
the last valid estimate's ``expiry_tick`` in the CSV with the time of
the next ``ranging deadline`` event in the Cmdenv log.

.. literalinclude:: ../omnetpp.ini
   :language: ini
   :lines: 105-118

The adapter passes a valid depth estimate to the forwarding application.
Both ``DbrReplayBias`` and ``DbrLive`` specify 4 m, but only the replay
keeps that estimate available throughout the run. The live relay stops
forwarding when it loses its fix.

Follow the gap
--------------

The source sends four readings at 2 s intervals, starting at 2.430 s.
Use the sequence numbers in ``DbrLive-#0.csv`` to follow them. Divide
the timestamps in ticks by one billion to get seconds for this run.

* **Reading 0** reaches the relay before it has a position. The fourth
  range arrives at 2.562 s, too late to forward this reading.
* **Reading 1** gets through. Anchor 0 stops at 3.472 s, but the relay
  still has a fix when it forwards the reading at 5.300 s. The sink
  receives it at 5.370 s.
* **Reading 2** arrives during the gap. To see what caused it, add
  ``--cmdenv-express-mode=false`` to the run. At 5.743 s a request
  times out and the estimator marks that anchor's range unavailable.
  The preceding estimate had an expiry time of 7.844 s. The timeout
  invalidated the fix more than two seconds early.
* **Reading 3** gets through. Anchor 0 restarts at 6.472 s, but the
  relay needs a new reply. It regains its fix at 8.215 s and the sink
  receives the last reading at 9.370 s.

Both delivered readings took 0.940 s to reach the sink. That delay
tells you nothing about readings 0 and 2. Report how often the relay
had a valid fix and how far that fix was from the true position.
Here the relay had a fix for about half of the 10 s run, and its depth
was wrong by 86 m whenever a fix was available.

Run the comparison
------------------

From ``showcases/underwaterranging``, run the three 10 s configurations at seed set 0:

.. code-block:: sh

   runs=$(mktemp -d)
   for c in DbrIdeal DbrReplayBias DbrLive; do
       ardora --release -u Cmdenv -c "$c" -r 0 --result-dir="$runs" || exit 1
   done
   python3 ../underwaterrouting/summarize.py --runtime-estimates "$runs"

The summary script also reports the fraction of the run with a valid fix
(49.67%) and the acoustic airtime consumed to acquire it; see the
:download:`capture notes <../README.md>` for details.

Correct the source, then try the boundary
------------------------------------------

The physical path from source to relay rises 30 m. Give the source
its actual depth in the packet and leave the relay at its true
90 m. The difference is now 120 − 90 = 30 m. That is exactly the
progress the two incorrect depths produced together (34 − 4).
What should happen to the timer?

.. code-block:: bash

   for depth in 90 120 240 241; do
       ardora --release -u Cmdenv -c DbrIdeal -r 0 --result-dir="$runs/$depth" \
           "--*.source.app[0].depth=${depth}m" || exit 1
       echo "$depth m advertised"
       grep -E 'relay.app\[0\] (relaySubmitted|outOfRange) |sink.app\[0\] sinkUnique ' \
           "$runs/$depth"/*.sca
   done

.. list-table:: Four readings offered with the same physical geometry
   :header-rows: 1

   * - Advertised depth
     - Progress
     - Relay decision
     - Unique at sink
   * - 90 m
     - 0 m
     - No upward progress
     - 0
   * - 120 m
     - 30 m
     - Wait 800 ms
     - 4
   * - 240 m
     - 150 m
     - Forward immediately
     - 4
   * - 241 m
     - 151 m
     - Reject all four as out of range
     - 0

The last two depths are deliberately fictitious. At the configured
150 m limit, the :doc:`holding timer </doc/src/users-guide/relay-timing>`
is zero. One metre beyond it the relay refuses the claim. In that last
run ``outOfRange = 4`` tells you that the forwarding application
**received** four packets. Reducing acoustic loss would leave the
inconsistent depth header unchanged.

To trace surviving observations across two scheduled links in a
different geometry, continue with :doc:`../../scheduledobservation/doc/index`.

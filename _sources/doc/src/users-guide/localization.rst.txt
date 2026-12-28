31. Localization from multiple measurements
===========================================

.. image:: ../chapter-art/users-guide/localization.webp
   :class: chapter-art
   :width: 100%
   :alt: An underwater vehicle hovers among four acoustic reference stations at different heights.

Each measured range constrains a vehicle to a sphere around a surveyed
anchor. With multiple anchors, look for a common intersection of
the spheres. Measurement errors generally prevent a perfect
intersection. This geometric method is called **trilateration**. An
excellent fit can still leave the position uncertain. The arrangement
of the anchors matters too.

For each anchor, correct for clock rates and subtract the turnaround
time before calculating :math:`r_i = c\,\Delta t_i / 2`. Here
:math:`\Delta t_i` is the two-way travel time and :math:`c` is the
sound speed. The static estimator looks for a position
:math:`\mathbf{p} = (x, y, z)` consistent with the measured ranges to
surveyed anchors :math:`\mathbf{a}_i`. With error-free measurements,
the position satisfies

.. math::

   \left\|\mathbf{p} - \mathbf{a}_i\right\|_2 = r_i, \qquad i = 1, \dots, N, \quad N \ge 4.

Why use four noncoplanar anchors? A point off the plane of three
noncollinear anchors and its reflection across that plane have the
same ranges to all three. A fourth anchor outside that plane
distinguishes the two positions. This assumes
the anchor coordinates and ranges are known. With noisy measurements,
look for a best fit. If the vehicle moves between replies, the ranges may
describe different positions. Test the geometry first, then introduce motion.

The resulting position estimate is called a **fix**.
Even four anchors can give a poor fix. Picture all four nearly
overhead. Moving sideways changes their ranges very little, so a small
range error can hide a large horizontal error. A small **residual**
(the mismatch between measured ranges and ranges predicted by the
estimated position) tells you that the solution fits the measurements.
It cannot by itself tell you how tightly the geometry constrains it.

.. figure:: maritime/sequential-ranging-trilateration.svg
   :width: 100%
   :align: center
   :alt: Left panel shows a two-way acoustic RTT ladder subtracting 40 ms turnaround from 240 ms to obtain a 150 m range. Right panel illustrates why three coplanar anchors leave a mirror ambiguity resolved by a fourth out-of-plane anchor.

   Cover anchor D on the right. From A, B and C the vehicle and its
   mirror image are equally far away. Uncover D. Which position is
   closer to it? Only the upper one agrees with the short amber range.

Connecting a ranging system in ARDORA
-------------------------------------

A relay running VBF needs a position in the same frame as the
source and sink. You can supply the distances in two ways.

* Replay the XML ranges in ``examples/syntheticacousticranging``.
  The replay produces ranges only. Follow its README to pass the
  results to ``compare_range_fixtures.py`` for the position check.
* For live ranging, the initiator queries one anchor at a time. If an
  anchor fails to reply, the initiator waits for a timeout. Earlier
  measurements keep aging during that wait.

From the first request to a position fix
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

Follow a distance measurement through a ranging node.
:ned:`SyntheticRangingEndpoint` asks each anchor for a reply in turn.
:ned:`RuntimeRangePositionEstimator` checks the age of the measurements and
how closely the estimated position fits the distances.

An adapter passes the result to :ned:`UnderwaterDbr` or
:ned:`UnderwaterForwarder`. If a relay stays silent, check whether the
estimator published a usable position before inspecting the forwarding rule.

The next three snippets illustrate a node named ``requester``
in a small test tank. They show how the modules fit together.
The live experiment later in the chapter uses ``relay`` and
different anchor coordinates.

Start with one anchor. In the first row of ``anchorList``, ``2,a,1``
tells the requester to call responder 2, label its range ``a`` and use
a clock rate of 1. The estimator will use that label to look up the
anchor's surveyed position.

Set ``acquisitionMode = "sequential"`` on the initiating
:ned:`SyntheticRangingEndpoint` to poll all four anchors in order.

.. code-block:: ini

   *.requester.endpoint.initiator = true
   *.requester.endpoint.acquisitionMode = "sequential"
   *.requester.endpoint.anchorList = "2,a,1\n3,b,1\n4,c,1\n5,d,1"
   *.requester.endpoint.acquisitionStartTime = 100ms
   *.requester.endpoint.interAnchorInterval = 10ms

The first request starts at 100 ms. After a reply or timeout, the
requester waits 10 ms before moving to the next anchor. A full cycle
also includes the time spent transmitting and waiting for replies.
If a separate coordinator starts each exchange, keep the default
external mode.

Now find ``a`` in ``anchorPositions``. The entry ``a,0,0,0`` places
that anchor at the origin. Supply all four positions in meters in the
same coordinate frame to :ned:`RuntimeRangePositionEstimator`.

.. code-block:: ini

   *.requester.estimator.anchorPositions = "a,0,0,0\nb,4,0,0\nc,0,4,0\nd,0,0,4"
   *.requester.estimator.maxObservationAge = 5.5s
   *.requester.estimator.maxRangeResidual = 0.1m

The estimator squares each range equation and subtracts the first
from the others. The squared position terms cancel, leaving linear
equations in x, y and z. It needs at least four usable ranges and
three independent coordinate constraints. It then checks the
distances from the resulting position to the anchors.

Try a vehicle at (1, 1, 1) m in this tank. Its squared distances
to ``a`` and ``b`` are 3 and 11 m². Subtract the first equation
from the second. The y and z terms cancel because both anchors
have the same y and z coordinates. With coordinates in metres,
that leaves

.. math::

   (x-4)^2 - x^2 = 11-3, \qquad 16 - 8x = 8.

This recovers **x = 1 m**. The distances to ``c`` and ``d`` give
y and z in the same way. Other layouts can mix all three
coordinates in each equation. Two further checks determine whether
the estimator can use the result.

* ``maxObservationAge`` limits the age of each range. In this example,
  a range older than 5.5 s can no longer contribute to the solution.
* ``maxRangeResidual`` limits the root mean square difference between
  the measured ranges and the distances implied by the fitted position.
  A fit with a residual above 0.1 m fails this check.

Even a perfect fit can put the relay in the wrong place. Shift all
four surveyed anchors 1 m upward and the fitted position can move
1 m upward too, leaving every distance unchanged. The next experiment
shows how that kind of error affects forwarding.

Connect the endpoint to the estimator and identify the endpoint as
the estimator's data source.

.. code-block:: ini

   *.requester.endpoint.estimatorModule = "^.estimator"
   *.requester.estimator.producerModule = "^.endpoint"

Use the same frame identifier and reference keys at both ends.
Stopping the requester withdraws its measurements. After a restart,
it needs fresh replies. A new estimate leaves the simulated vehicle
in place. To let a forwarding protocol use the estimate, connect an
adapter as shown below.

Can a worse depth estimate deliver more packets?
------------------------------------------------

In ``showcases/underwaterranging``, the source is physically 120 m deep
but deliberately advertises **34 m** in each packet. The relay is
90 m deep. Depth-based routing (DBR) compares the advertised depth
with the relay's own depth. Predict whether the relay sees upward
progress before checking the three outcomes below.

.. figure:: maritime/dbr-depth-bias-scenario.svg
   :width: 100%
   :align: center
   :alt: Left panel shows vertical depths for DbrIdeal (90 m true relay rejecting 34 m source), DbrReplayBias (biased 4 m estimate advancing 4/4), and DbrLive (live 4 m fix advancing 2/4). Right panel shows the four-module live-depth pipeline.

   Scenario geometry for the depth-bias trap (left) and the four-module
   pipeline that feeds live ranging estimates into :ned:`UnderwaterDbr`
   (right). Delivery counts alone would reward the biased survey.

.. list-table:: Why delivery counts alone can reward a bad depth estimate
   :header-rows: 1
   :widths: 20 24 22 34

   * - Configuration
     - Relay depth input
     - Computed progress (:math:`\Delta d`)
     - Sink outcome (4 packets offered)
   * - ``DbrIdeal``
     - True depth (90 m)
     - 34 − 90 = **−56 m** (downward)
     - **0 / 4** delivered — relay correctly declines
   * - ``DbrReplayBias``
     - Constant biased estimate (4 m)
     - 34 − 4 = **+30 m** (upward)
     - **4 / 4** delivered — bias masks bad source depth
   * - ``DbrLive``
     - Live ranging (anchors shifted 86 m up → 4 m)
     - 34 − 4 = **+30 m** while fix is valid
     - **2 / 4** delivered (readings 1 and 3, with no fix for 0 and 2)

The biased estimate helps only because the source advertises the wrong
depth in this experiment. Report position error alongside delivery counts
so the extra deliveries don’t look like evidence of better navigation.

To connect the live estimate, use the relay settings from ``DbrLive``.

.. code-block:: ini

   *.relay.liveDepth = true
   *.relay.app[0].dbrEstimateFrame = "tank"
   *.relay.app[0].useLiveDepth = true
   *.relay.app[0].depthAdapterModule = "^.adapter"

The first line enables the relay's ranging components. The remaining
lines tell the forwarder to read depth from the adapter in the
``tank`` frame. When the estimate becomes unavailable, the forwarder
cannot fall back to a configured depth.

In run 0, reading 0 leaves at 2.430 s. Add 50 ms for its frame
and 20 ms for the 30 m path. The relay has the reading at **2.500 s**,
about 62 ms before the fourth reply completes the first fix.
Reading 1 reaches the relay at 4.500 s, while the fix is valid.
Its 30 m of apparent progress gives a :doc:`DBR hold <relay-timing>`
of 0.800 s. The relay forwards at 5.300 s and the sink receives
the reading at 5.370 s.

At 5.743 s a request times out. The estimator immediately replaces
the earlier range for that anchor with an invalid measurement.
It does not wait for the old range to reach the 5 s age limit.
The relay has no usable fix when reading 2 arrives at 6.500 s.
It regains a fix at 8.215 s, in time for reading 3 at 8.500 s. See the
:doc:`ranging trace </showcases/underwaterranging/doc/index>` to follow
the timeout and recovery on separate data and ranging channels.


Watch the relay decide
----------------------

At the harbour we used the track to calculate distance. Imagine
asking a submerged relay to infer its own depth before it forwards.
Which arrival first gives the relay enough information to act?

.. video:: /showcases/underwaterranging/doc/underwaterranging-packets.mp4
   :width: 100%
   :playsinline:
   :alt: A relay exchanges acoustic messages with anchors and estimates its depth before forwarding observations.

Follow the first two anchor exchanges in ``DbrLive``. The first
valid fix arrives at 2.562 s. Compare observations 0 and 1. The
clip covers the opening of the run. The :doc:`complete trace
</showcases/underwaterranging/doc/index>` accounts for all four observations.
Only 1 and 3 arrive. For each decision, check both the availability
of a fix and the estimated depth advantage.

Exercises
---------

1. Three anchors lie in one horizontal plane. Reflect a candidate across
   the plane. Its three distances are unchanged. A fourth anchor outside
   that plane can distinguish the mirror positions.
2. Translate every anchor and the fitted vehicle position upward by 1 m.
   All fitted distances stay the same. A small residual therefore cannot
   detect that common survey error.
3. Compare ``DbrIdeal``, ``DbrReplayBias`` and ``DbrLive`` in the
   :doc:`ranging showcase </showcases/underwaterranging/doc/index>`.
   The supplied four packets yield 0, 4 and 2 deliveries respectively.
   Inspect the advertised source depth and unavailable fixes before
   interpreting the larger count as better localization.

The showcase supplies its configurations and recorded trace. The estimator
uses the configured anchor survey and a residual test, so an accepted fix
remains conditional on those inputs. Continue to :doc:`Chapter 32 <fusion>` to account
for motion between replies.

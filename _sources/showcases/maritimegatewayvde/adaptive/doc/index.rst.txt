Can one observation overtake another?
=====================================

In the energy-weighted run the shore log starts with reading 1. Then come 2
and 3. Stop the run there and you’ll count reading 0 as lost. At **96.421
s** it turns up by satellite. The next three readings had all taken the
terrestrial route.

The sensor chooses between light and sound. At the surface the
gateway can use wired UDP, terrestrial VHF data exchange (VDE-TER)
or a satellite (VDE-SAT). Follow both decisions for one identifier
in ARDORA. Compare the order of the requests at the gateway with
the order of the receipts at shore.

.. figure:: figures/choices.svg
   :width: 100%
   :alt: Optical and acoustic links lead to one gateway. Wired UDP, terrestrial VDE and satellite VDE lead from it to a common shore sink.

   Read from left to right. Both underwater links feed the same queue.
   At the surface, follow one of three routes to the shore receiver.

.. video:: adaptive-packets.mp4
   :width: 100%
   :align: center

``WeightedEnergy``, run 0. Sample 0 takes the satellite path. Samples 1–3
reach shore first via terrestrial VDE. The animation selects transmissions
on both routes.

Two decisions on different clocks
---------------------------------

:ned:`MarineObservationSource` chooses light or sound when it takes the
sample. Only readings that reach the surface can enter the queue at
:ned:`MarineSatMultiBearerGateway`. When the gateway makes its choice, part
of the delivery budget has already gone.

Find both decisions in the CSV file from :ned:`MarineBearerRecorder`.
Read the ``bearer`` column to see which link carried the reading.
The ``sent`` row shows the sensor's choice. The ``handoff`` row shows
the gateway's choice. Match the same source and sequence number to
a ``receipt`` at :ned:`MarineDeadlineObservationSink`. Which reading
arrived first?

.. figure:: figures/qtenv-adaptive.png
   :align: center
   :width: 82%
   :alt: Qtenv view of the AdaptiveObservation network showing acousticMedium, radioMedium, opticalMedium, geographicCoordinateSystem, recorder, configurator, groundBridge, terBridge, and shore.

   The :ned:`AdaptiveObservation` network in Qtenv, illustrating the three
   coexisting wireless media (``acousticMedium``, ``opticalMedium``, and
   ``radioMedium``), the terrestrial and satellite shore bridges, and the wired
   link to ``shore``.

A *bearer* is a service that can carry the packet. How can the
gateway choose a slower service when a faster one is available?
First it rules out services that are closed, busy or too slow to
meet the estimated deadline. Then it ranks the services that remain.
A high score cannot displace an earlier transmission.

.. literalinclude:: ../omnetpp.ini
   :language: ini
   :lines: 128-142

The network designer supplies three estimates for each bearer
:math:`b`. These are the probability of delivery :math:`p_b`, the delay
:math:`D_b` and the energy per attempt :math:`E_b`. One policy favours
delivery per second of delay. Another favours delivery per joule.

.. math::

   U_{\text{delay}}(b) = \frac{p_b}{D_b}, \qquad
   U_{\text{energy}}(b) = \frac{p_b}{E_b}

Consider the sensor. An acoustic attempt takes an estimated 4 s and
costs 2 J. Its assumed delivery probability is 0.95. An optical
attempt takes 1 s and costs 0.05 J, with a probability of just 0.10.

* Divide by time and sound wins. The two scores are 0.95 / 4 = 0.2375
  and 0.10 / 1 = 0.10 per second.
* Divide by energy and light wins. The scores are 0.95 / 2 = 0.475
  and 0.10 / 0.05 = 2 per joule.

Both calculations use the inputs above. Four readings cannot tell us
whether those estimates are realistic for a particular stretch of water.

To see where the paths diverge, start with a run that allows just one
route. Compare the ``admission`` times at the gateway. If a reading
arrives later, look at its underwater journey. If it arrives at the
same time but leaves on another link, inspect the gateway's ranking.
A long wait after ``handoff`` calls for a look at the service schedule.

For VDE, match each ``handoff`` to its ``completion`` using both the
bearer and the request number. The two radio services can each issue
request 1. Sorting the rows by time alone can pair a request with the
wrong acknowledgment.

Starting with one path open
---------------------------

In the four single-path controls, the sensor emits a 10-byte observation at
63 s and the gateway submits it at 64 s. Terrestrial and satellite VDE also
emit local completion events. Before inspecting the table, consider which event
actually confirms delivery to the shore application.

.. list-table::
   :header-rows: 1

   * - Control
     - Ingress
     - Shore receipt
     - Gateway outcome
   * - ``ShoreUdp``
     - Acoustic
     - 64.000007 s
     - No acknowledgment
   * - ``ShoreTer``
     - Optical
     - 64.053 s
     - Ack at 64.186 s
   * - ``ShoreSat``
     - Optical
     - 96.421 s
     - Ack at 101.192 s
   * - ``ShoreClosed``
     - Optical
     - No receipt
     - Expires at 113 s

Check the **shore receipt** column first. Over satellite VDE the
reading reaches shore nearly 5 s before the gateway learns of success.
Wired UDP has no return acknowledgment. In ``ShoreClosed`` the reading
reaches the gateway, waits in the queue and expires there.

Letting both nodes choose
-------------------------

Now the sensor takes four readings, at 63, 66, 69 and 72 s.
Repeat the same traffic with each policy.

* ``Legacy`` follows a static priority order.
* ``Earliest`` treats every eligible bearer as certain (:math:`p_b = 1`) and
  picks the smallest estimated delay :math:`D_b`.
* ``WeightedDelay`` maximizes :math:`U_{\text{delay}} = p_b / D_b`.
* ``WeightedEnergy`` maximizes :math:`U_{\text{energy}} = p_b / E_b`.

**Predict the gateway's choice at 64 s.** All three links to shore
can carry the reading. With ``WeightedEnergy``, wired UDP scores
0.10 / 1 = 0.10 per joule. Terrestrial VDE scores 0.95 / 3 ≈ 0.317.
Satellite VDE scores 0.90 / 0.5 = 1.8 and wins.

Would the gateway make the same choice with ``WeightedDelay``?
The estimated delays are 1, 5 and 12 s. The scores become 0.10,
0.19 and 0.075 per second. Terrestrial VDE now wins.

.. figure:: figures/order.svg
   :width: 100%
   :alt: In WeightedEnergy, sequences 1, 2 and 3 arrive over terrestrial VDE before sequence 0 arrives via satellite at 96.421 s.

   In ``WeightedEnergy``, vertical ticks mark generation, circles mark shore
   receipts, and the square marks completion of the satellite request. At this
   time scale, the short terrestrial delays are barely visible.

In ``WeightedEnergy``, sequence 0 keeps the satellite service busy.
Sequences 1–3 take terrestrial VDE and overtake it. Sequence 0
finally arrives **33.421 s** after generation, well beyond its
12 s estimate. Count the timely receipts twice on this same trace,
first with a 30 s limit and then with a 50 s limit.

.. list-table::
   :header-rows: 1

   * - Policy
     - Gateway submissions
     - Age < 30 s
     - Age < 50 s
   * - ``Legacy``
     - 4 UDP
     - 4 of 4
     - 4 of 4
   * - ``Earliest``
     - 4 UDP
     - 4 of 4
     - 4 of 4
   * - ``WeightedDelay``
     - 4 terrestrial
     - 4 of 4
     - 4 of 4
   * - ``WeightedEnergy``
     - 3 terrestrial, 1 satellite
     - 3 of 4
     - 4 of 4

Measure age from generation. A reading exactly at the limit is late.
These runs use configured estimates of energy per attempt. To compare
battery life you would also need a model of actual energy use.

When does the preferred path flip?
----------------------------------

How low could the estimated satellite delivery probability :math:`p`
fall before the gateway prefers terrestrial VDE? Keep both energy
costs fixed and equate the two scores.

.. math::

   \frac{p}{0.5} = \frac{0.95}{3} \implies p \approx 0.158

When both services are eligible, satellite wins above this threshold.
Terrestrial VDE wins below it. An estimate that moves back and forth
across the threshold could cause frequent switching. One possible
extension is *hysteresis*. Keep the current service until a new
one beats its score by a margin :math:`\delta`, that is,
:math:`U_{\text{new}} > U_{\text{cur}} + \delta`.

Finally, how old is the latest reading on the shore display? This is
the *age of information*. Subtract the generation time of the newest
reading received so far from the current time,
:math:`\Delta(t) = t - t_{\text{gen}}^{\text{latest}}(t)`.

At 96.421 s, sequence 0 reaches shore. Sequence 3, sampled at 72 s,
has already arrived. The display is still 96.421 − 72 = **24.421 s**
out of date. Sequence 0 meets the 50 s deadline and fills a gap in
the archive, yet it tells the operator nothing new about present
conditions.

Inspecting multi-bearer messages in Qtenv
-----------------------------------------

Run ``WeightedEnergy`` in Qtenv past ``50 s`` to watch terrestrial VDE
bulletins, satellite signaling, and shore-bound observations traverse the
multi-bearer network:

.. figure:: figures/qtenv-adaptive-packets.png
   :align: center
   :width: 92%
   :alt: Live Qtenv capture of WeightedEnergy showing VDE-TER bulletin broadcasts from baseStation to vessel and satellite in event #1092 at 50.560 s.

   Live Qtenv view of ``WeightedEnergy`` at ``50.560 s``. Event ``#1092``
   broadcasts ``VDE-TER bulletin`` (protocol ``VDES Terrestrial VHF``) from
   ``baseStation`` to ``vessel`` and ``satellite`` across the shared VHF
   medium; stepping forward through ``64–98 s`` shows the gateway's acoustic
   ingress, VDE-SAT uplink for sequence 0, and VDE-TER handoffs for sequences
   1–3 in the same packet log.

Reproducing the comparison
--------------------------

From ``showcases/maritimegatewayvde/adaptive``, run all 17 configurations at seed
set 0 (the nine additional controls verify agreement or hold one node's choice
fixed to isolate the other):

.. code-block:: sh

   runs=$(mktemp -d)
   for c in ShoreUdp ShoreTer ShoreSat ShoreClosed Legacy; do
       ardora --release -u Cmdenv -c "$c" -r 0 --result-dir="$runs" || exit 1
   done
   for prefix in "" Agreement Source Gateway; do
       for policy in Earliest WeightedDelay WeightedEnergy; do
           ardora --release -u Cmdenv -c "$prefix$policy" -r 0 --result-dir="$runs" || exit 1
       done
   done
   python3 compare-bearers.py "$runs" --mode release --seed 0 --revision "$(git rev-parse HEAD)"

Open ``WeightedEnergy.csv`` and trace source 42, sequence 0 from ``sent`` to
``receipt``, matching ``completion`` by both bearer and request ID (since
terrestrial and satellite services can both issue request 1 independently).
See the :download:`comparison notes <../comparison.md>` and the
:doc:`single terrestrial path <../../doc/index>`.

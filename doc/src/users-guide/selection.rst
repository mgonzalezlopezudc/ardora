42. Selecting among multiple communication technologies
=======================================================

.. image:: ../chapter-art/users-guide/selection.webp
   :class: chapter-art
   :width: 100%
   :alt: An underwater vehicle faces an instrument with an optical port and an acoustic transducer amid drifting particles.

A vehicle can send the same record by sound or light. The acoustic
link succeeds more often in the model. The optical transmitter needs
less energy. Which would you choose for a battery-powered survey?
Now imagine that a late record has no value. Does the same choice
still make sense?

Filter before ranking
---------------------

Each delivery option is called a **bearer**. The adaptive selector
first excludes bearers that are unavailable or have zero estimated
delivery probability. With a deadline in force, it also excludes any
bearer whose predicted arrival is at or after the deadline.

For each remaining bearer :math:`i`, divide its estimated delivery
probability :math:`\hat{p}_i` by its estimated delay :math:`\hat{D}_i`
or energy per attempt :math:`\hat{E}_i`. The two formulas use a
minimum denominator of one simulation tick or the configured energy
floor, respectively.

.. math::

   U_i^{\text{delay}} = \frac{\hat{p}_i}{\max(\hat{D}_i, \delta_{\text{tick}})},
   \qquad
   U_i^{\text{energy}} = \frac{\hat{p}_i}{\max(\hat{E}_i, E_{\text{floor}})}

A higher score is better. To avoid switching on small differences,
set ``bearerSwitchMargin``. A margin of 0.1 requires a challenger
to beat the current bearer's score by **more than 10%** while that
bearer remains eligible. If the current score is 2.0, a score of
2.2 keeps the current bearer and 2.21 triggers a switch.

Compare scores only within the same metric. A score per second
and a score per joule answer different questions. The worked
example below uses the same two links for both decisions.

Which record goes next, and which link carries it?
--------------------------------------------------

The gateway makes two decisions. First it chooses a queued record.
Then it compares the services that could carry that record.

.. figure:: maritime/gateway-queue-pipeline.svg
   :width: 100%
   :align: center
   :alt: Top panel compares wire-size payload budgets across 256 B acoustic IPv4 and 217 B VDE-TER short links. Bottom panel shows gateway queue admission, EDF/oldest-first record picking, bearer readiness filtering, and utility ranking.

   Cross-link wire-size budget (top) and the two-stage decision pipeline inside
   :ned:`MarineMultiBearerGateway` and :ned:`MarineSatMultiBearerGateway`
   (bottom). Always check the narrowest payload limit along the route before
   tuning queue sizes or bearer scores.

On :ned:`MarineMultiBearerGateway`, set ``exactRecordSelection = true``
to compare UDP and terrestrial VDE (VDE-TER) for the same record.
By default, the oldest queue entry goes first. With a positive
``maxRecordAge``, you can set ``udpOldestFirstInterval`` to 2 or more.
For example, 3 gives the first two turns to the earliest deadlines
and the third to the record waiting longest. Arrival order breaks
ties. Set the interval to 0 for first-in, first-out service.

To see how ranking works with just two links, start at the sensor.
Give :ned:`MarineObservationSource` separate acoustic and optical IPv4
interfaces and destinations. Configure an optical availability window,
then supply these estimates.

.. code-block:: ini

   *.source.app[0].bearerSelectionMode = "adaptive"
   *.source.app[0].bearerUtilityMetric = "delay"
   *.source.app[0].adaptiveRecordAge = 10s
   *.source.app[0].acousticDeliveryProbability = 0.9
   *.source.app[0].acousticEstimatedDelay = 2s
   *.source.app[0].acousticAttemptEnergy = 1J
   *.source.app[0].opticalDeliveryProbability = 0.8
   *.source.app[0].opticalEstimatedDelay = 1s
   *.source.app[0].opticalAttemptEnergy = 0.2J

Which link wins if both are available? Sound has the higher estimated
delivery probability, 0.9 versus 0.8. Light takes less time and energy.

* With ``bearerUtilityMetric = "delay"``, divide probability by delay.
  Sound scores 0.9 / 2 = 0.45 per second. Light scores
  0.8 / 1 = 0.80 per second.
* With ``bearerUtilityMetric = "energy"``, divide probability by energy
  per attempt, subject to ``bearerEnergyFloor``. With the floor below
  both estimates, sound scores 0.90 per joule and light scores 4.00.

.. list-table:: Compare the two links across each row
   :header-rows: 1

   * - Goal
     - Sound
     - Light
     - Higher score
   * - Probability of delivery in one attempt
     - 0.90
     - 0.80
     - Sound
   * - Delivery probability per second
     - 0.45
     - 0.80
     - Light
   * - Delivery probability per joule
     - 0.90
     - 4.00
     - Light

The estimated probability for light is 0.8. Divide by the estimated
0.2 J per attempt to get 4 per joule. The probability cannot exceed
one, but the score can.
The source requires all six values even if you only use one metric.
The bulk source supports legacy selection only.

Now suppose the oldest sample in a batch is 9 s old. With a 10 s
age limit, even the faster link would arrive exactly at the deadline.
Neither qualifies. With ``adaptiveRecordAge = 0s``, the source skips
that deadline check.

Trace a multi-bearer decision to shore
--------------------------------------

At the gateway, enable ``exactRecordSelection = true`` and
``bearerSelectionMode = "adaptive"``. Supply probability, delay and energy
estimates for ``udp`` and ``ter``. On :ned:`MarineSatMultiBearerGateway`,
add the ``sat`` estimates for satellite VDE (VDE-SAT).

The satellite socket must be bound and idle, with room in its submission
history. A full history can temporarily rule out satellite service while
other links remain available. A duplicate matching a live satellite entry
is discarded before ranking and consumes no service interval. Configure
a positive history limit and record lifetime.

In ``showcases/maritimegatewayvde/adaptive``, start with ``ShoreSat``
for one satellite transfer. Then run ``WeightedEnergy`` to see what
happens when a second reading arrives while the first is in flight.
From an activated release environment, keep the captures together in
a fresh directory::

   cd showcases/maritimegatewayvde/adaptive
   results=$(mktemp -d); echo "$results"
   for cfg in ShoreSat WeightedEnergy; do
       ardora --release -u Cmdenv -c "$cfg" -r 0 --result-dir="$results" || break
   done

The recorder writes ``ShoreSat.csv`` and ``WeightedEnergy.csv`` in that
directory, alongside the simulation results.
Read the ``ready_mask`` column of the gateway's ``handoff`` rows. Add
1 for UDP, 2 for terrestrial VDE and 4 for satellite VDE. A value of
7 means all three are locally ready. The deadline check comes next.

.. figure:: maritime/qtenv-adaptive.png
   :width: 74%
   :alt: Qtenv canvas of the adaptive multi-bearer showcase combining underwater sensor, surface buoy gateway, coastal station, and satellite.

   ``ShoreSat`` in ``showcases/maritimegatewayvde/adaptive`` opened in Qtenv,
   showing the multi-bearer coastal and satellite topology.

.. figure:: maritime/sequence.svg
   :width: 100%
   :alt: Shared simulation-time axis showing Record 42/0 on VDE-SAT arriving at shore at 96.421 s while Record 42/1 on VDE-TER overtakes it at 66.053 s, 30.368 s earlier, even though both sockets assign request ID 1.

   In ``WeightedEnergy`` (run 0), the satellite request for record 42/0
   stays open from 64.000 s to 101.192 s. Record 42/1 takes terrestrial
   VDE at 66.001 s and reaches shore 30.368 s ahead of 42/0. Each socket
   assigns request ID 1 independently.

Follow source 42 in ``WeightedEnergy.csv``. The time scale is
``scale_exp = -12``, so divide ``time_ticks`` by a trillion for seconds.

1. At **64 s**, all three services are ready for sequence 0 (mask 7).
   Divide the configured probabilities by the attempt energies in
   joules. Satellite scores 0.9 / 0.5 = **1.8**, terrestrial VDE
   scores 0.95 / 3 ≈ **0.317** and UDP scores 0.1 / 1 = **0.1**.
   The satellite socket wins and assigns request ID 1.
2. At **66.001 s**, sequence 1 finds the satellite busy. The mask is
   now 3, leaving UDP and terrestrial VDE. The gateway chooses terrestrial
   VDE. Its socket also assigns request ID 1.
3. At **66.053 s**, shore receives sequence 1. The terrestrial service
   reports completion later, at **66.266 s**.
4. At **96.421 s**, shore finally receives sequence 0. By then sequences
   2 and 3 have also arrived. Count all four deliveries, but keep
   sequence 3 on the display because it has the latest creation time.

Check the prediction for sequence 0. At 64 s the gateway estimates
delays of 1, 5 and 12 s for UDP, terrestrial VDE and satellite VDE.
All three predicted arrivals (65, 69 and 76 s) precede the deadline
of 113 s, 50 s after sampling. The selected satellite path takes
**32.421 s** from handoff to receipt. It meets the deadline despite
taking over 20 s longer than predicted. This trace gives no observed
delay for the two alternatives for that record.

To match ``handoff`` with ``completion``, use ``(bearer, request_id)``
within the socket's lifetime. To find the corresponding ``receipt``,
use ``(source_id, sequence)``. A request ID alone would pair two
different readings. If you collect these events directly, copy the
fields you need while the signal is being delivered.

Forward through an underwater relay and store between contacts
--------------------------------------------------------------

With depth-based routing (DBR), a seabed instrument sends a reading towards
the surface via shallower relays. Place :ned:`MarineDbrObservationForwarder`
at the source. Inside the buoy connect the DBR sink’s ``observationOut`` gate
to ``observationIn`` on :ned:`MarineDbrObservationAdapter`.

Point ``gatewayModule`` at the local observation gateway and bind its IPv4
address. Match the sink’s ``maxAge`` to the gateway’s ``maxRecordAge``. The
adapter keeps the original sampling time, so waiting underwater uses part of
the time the gateway has left. Compare ``DbrLive``, ``NoRelay`` and ``NoFix``
in ``showcases/scheduledobservation``. All three offer the same four readings.

If the link to shore opens only occasionally, use
:ned:`MarineDtnMultiBearerGateway` with :ned:`MarineDtnObservationSink`.
The gateway supports legacy preferences and adaptive ranking. For
the adaptive case, follow Step 4 of the
:doc:`tutorial </tutorials/maritime/doc/index>`. Alongside the UDP
and VDE-TER estimates, configure the probability, delay and energy
for delivery through the Bundle Protocol.

Set a positive ``maxRecordAge`` and an explicit ``egressIpv4Mtu``.
Match ``dtnProducerId`` to the local bundle producer and ``dtnDestination``
to the shore service's endpoint ID. Include the 23-byte observation
header in ``maxDtnAduBytes``.

.. tip::

   Follow one record through three events. At ``dtnHandoff`` the gateway
   asks the local agent to store it. At ``dtnAdmitted`` the agent accepts
   it. Check ``unique`` and ``expiredAtDestination`` at shore to find
   out whether it arrived in time. A record can expire while waiting
   for the next contact.

In :doc:`DbrLive </showcases/scheduledobservation/doc/index>`, the gateway
offers only DTN. The contact plan determines when the bundle can move.
Follow source 42, sequence 1 in ``DbrLive-#0.csv``. Here the ticks are
nanoseconds. Divide by a billion to read the times in seconds.

* The sensor samples at 4.430 s. After 1.255 s underwater, the
  reading reaches the surface. At 5.685 s ``gatewayModule`` records
  the gateway handing it to the local DTN service.
* The bundle waits **5.315 s in the DTN service**. At 11 s the
  first contact opens and ``surfaceClaModule`` records the bundle
  adapter's UDP submission. The gateway's own UDP counter stays
  at zero because it handed the reading to DTN.
* The relay forwards at 14 s. Shore receives the reading at 14.002 s.

Check the choice against an outcome
-------------------------------------

In the scheduled example, subtract 4.430 s from 14.002 s. The sample
is **9.572 s old**. A nine-second deadline would exclude this arrival
even though the whole journey from gateway to shore took 8.317 s.
That interval includes two scheduled hops and waiting at the DTN relay.
Now check sequence 3. It was taken four seconds later, at 8.430 s,
but arrives only 0.1 s later, at 14.102 s. At **5.672 s old** it
would meet the same nine-second target. Both readings used the same
contacts. The later one spent less time waiting for them.

A useful check is to change an estimate without changing the radio.
The chosen link can change while its true performance stays the same.
For an example with two installed modems, revisit :doc:`Chapter 3 <at-sea>`.
In :doc:`Chapter 43 <freshness>` the comparison moves from one choice to a whole
watch at the receiving station.

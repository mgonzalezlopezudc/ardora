Compare access protocols
========================

Decide what would justify a change before launching a campaign. For
example, would a gain of ten percentage points in the fraction of
datagrams received justify the cost of listening? Ten points is an
illustrative decision threshold. A power-constrained mission also needs
a measurement of listening energy.

Recall the :doc:`blind interval <../users-guide/sharing>`.
A listening sender can defer only after the other signal reaches it.
If every sensor starts at once, listening may buy nothing. If one
starts partway through a neighbour's burst, listening may prevent
a collision. Keep the start times matched so that both protocols
face the same opportunities.

Keep the run as the unit of comparison. Ten periodic readings from
a single sensor may repeat one lucky or unlucky choice of start time.
See how :doc:`two initial times can determine 36 outcomes
</showcases/acousticnetwork/doc/index>` before treating packets
as independent observations.

Match the workload
------------------

The ``SensorFleet`` network in ``tests/maritime`` uses four stationary
sensors in this example. Each starts at a random time between 1 and 5 s
and sends ten 48-byte datagrams at 5 s intervals. All are offered to
one buoy over a 60 s simulation. ALOHA allows immediate access, while
carrier sense multiple access (CSMA) checks the channel first.

.. figure:: sensor-fleet-scenario.svg
   :width: 100%
   :align: center
   :alt: Left panel shows four stationary seabed sensors sending 10 datagrams each to one surface buoy. Right panel shows matched seed pairing between ALOHA and CSMA yielding one paired difference per seed.

   Scenario and paired-seed design for ``SensorFleet``. Running both protocols
   against the same application send times lets the channel access rule
   change the actual transmission times. Each pair contributes one
   difference to the interval.

.. code-block:: bash

   work=$(mktemp -d)
   python3 tests/maritime/maritime.py benchmark --sizes 4 --pairs 5 \
       --output "$work/pairs"
   cat "$work/pairs/paired.json"

Each random seed gives you a **pair** of runs, one per protocol.
The driver checks that each sensor offers packets of the same size
at the same times in both runs. It alternates which protocol runs first.

Each run offers 4 × 10 = 40 packets. For seed 0, the buoy received
40 with CSMA and 20 with ALOHA. Divide each count by 40 and subtract
the ALOHA fraction from the CSMA fraction. The gain for this pair is
1.00 − 0.50 = 0.50, or **50 percentage points**.

.. figure:: paired.svg
   :width: 100%
   :alt: CSMA gains 50 percentage points for seeds 0, 3 and 4 and zero for seeds 1 and 2. The mean is 30 points and the interval extends from minus 4 to 64 points.

   Read the five differences on the left first. Their average is
   (3 × 50 + 2 × 0) / 5 = 30 percentage points. The interval on
   the right concerns the mean gain. It does not predict where the
   next individual marker will fall.

Interpret the interval
----------------------

For these seeds, CSMA delivered all 40 packets in every run.
ALOHA delivered 20, 40, 40, 20 and 20. The paired gains are
**50, 0, 0, 50 and 50 percentage points**.

You can recover the interval from those five numbers. Their sample
standard deviation is 27.39 points. Divide by :math:`\sqrt{5}` to get
a standard error of 12.25 points. With four degrees of freedom the
two-sided 95% multiplier is about 2.776, giving a half-width of
34 points. The negative lower end reflects uncertainty about the
mean. None of these five runs showed a negative gain. With so few
pairs and only two distinct outcomes, treat the interval as approximate.

Is a 30-point mean enough to justify switching protocols? Look at the
approximate 95% Student's *t* interval on the right side of the figure: it
spans **−4 to 64 percentage points**. Because the interval straddles both zero
and our proposed 10-point decision threshold, five pairs leave too much
uncertainty to call the winner—even for this single four-sensor geometry.

.. tip:: Why is the sample size 5 instead of 400?

   Although the sensors transmit 400 packets in total across the five pairs,
   packets inside the same simulation share a traffic schedule and collide with
   one another on the same channel. Treating correlated packets as independent
   Bernoulli trials (*pseudoreplication*) shrinks the confidence interval
   artificially. Always reduce each run to one summary metric first, then pair
   across independent seeds—and keep failed runs visible rather than dropping
   incomplete pairs silently.

Plan a larger study
-------------------

Choose the number of independent pairs in advance or use the runner's
precision option. For example, ``--sizes 4 8 --minimum-pairs 20 --pairs 200
--precision 0.3`` requests an interval half-width of 30 percentage points
at two sensor counts. The sequential calculation accounts for repeated
looks and both groups. Check ``precision_reached`` for each group.
The cap can be reached before the target. For a fixed-size interval,
avoid repeatedly testing whether the result has crossed a decision
threshold.

Next, verify that the physical-layer equations and stochastic receivers match
independent references in :doc:`validation`.

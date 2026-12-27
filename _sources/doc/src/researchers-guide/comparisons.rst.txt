A paired comparison of underwater access protocols
==================================================

.. image:: ../chapter-art/photorealistic/a-matched-pair.svg
   :alt: With the same 40 packets in the first pair of runs, sending immediately delivers 20 and listening before sending delivers 40.

In the first pair of runs, the buoy receives 20 packets with immediate
access and 40 when the sensors listen first. Try the next pair and the
advantage disappears. Both protocols deliver all 40.

Would you change the fleet for a gain of ten percentage points? Use that as
a target. Estimate the gain across five pairs and decide how many more you
need. The battery decision also needs a measurement of listening energy.

Why pair the runs?
------------------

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

Matching the workload in ARDORA
-------------------------------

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
   change the actual transmission times. The interfaces also differ
   by two bytes of overhead. Interpret the gain as a comparison of the
   complete interfaces. Each pair contributes one
   difference to the interval.

.. code-block:: bash

   work=$(mktemp -d)
   python3 tests/maritime/maritime.py benchmark --sizes 4 --pairs 5 \
       --output "$work/pairs"
   cat "$work/pairs/paired.json"

Each random seed gives you a **pair** of runs, one per protocol.
The driver checks that each sensor offers packets of the same size
at the same times in both runs. It alternates which protocol runs first.

.. admonition:: One difference for seed 0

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

The approximate 95% Student's *t* interval extends from **−4 to
64 percentage points**. Both zero and the proposed 10-point target
lie inside it. The five pairs leave the decision open even for
this one geometry.

.. admonition:: Why are there five observations?

   The two protocols together sent 400 packets. Within a run,
   packets from one sensor share a schedule, and a collision
   involves several senders. Counting every packet as an independent
   trial would overstate the precision. The five independent inputs
   are the five schedules. Calculate one delivery fraction per run
   and one difference per complete pair. Report failed runs and any
   incomplete pairs separately.

Plan a larger study
-------------------

For a fixed sample, choose the number of independent pairs in advance.
Checking after every run and stopping as soon as the result crosses your
target can give a misleading interval.

To stop at a chosen precision, use the runner’s sequential calculation. For
example, ``--sizes 4 8 --minimum-pairs 20 --pairs 200 --precision 0.3``
studies fleets of four and eight sensors. It starts checking after 20 pairs
and aims for an interval extending at most 30 percentage points either side of
the estimate. It accounts for repeated checks and both fleet sizes. Look at
``precision_reached`` for each size. The run can reach 200 pairs before it
meets the target.

Before adding another seed, check that the two runs offered the same
packets at the same times. Then use :doc:`validation` to check the receiver
assumptions behind the gain.

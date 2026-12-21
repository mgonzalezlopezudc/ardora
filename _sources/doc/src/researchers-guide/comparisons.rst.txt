Compare access protocols
========================

Decide what would justify a change before launching a campaign. For
example, would a gain of ten percentage points in the fraction of
datagrams received justify the cost of listening? Ten points is an
illustrative decision threshold. A power-constrained mission also needs
a measurement of listening energy.

Match the workload
------------------

The ``SensorFleet`` network in ``tests/maritime`` uses four stationary
sensors in this example. Each starts at a random time between 1 and 5 s
and sends ten 48-byte datagrams at 5 s intervals. All are offered to
one buoy over a 60 s simulation. ALOHA allows immediate access, while
carrier sense multiple access (CSMA) checks the channel first.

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

   Each marker on the left represents one pair of simulations. The
   interval on the right summarizes five independent seed differences.

Interpret the interval
----------------------

CSMA delivered all 40 packets in each run. ALOHA delivered 20, 40,
40, 20 and 20. The paired gains were therefore 50, 0, 0, 50 and 50
percentage points, for a mean gain of **30 percentage points**.

Is that enough to justify a switch? The approximate 95% Student's
t interval for the mean gain spans **−4 to 64 percentage points**.
It includes both zero and the proposed 10-point threshold. Five pairs
leave considerable uncertainty, even for this one geometry.

Why only five pairs when the sensors sent 400 packets? Packets in a
run share a traffic schedule and compete for the same channel. Counting
each as an independent trial would overstate precision. Keep failed
runs visible and investigate missing partners before summarizing a study.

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

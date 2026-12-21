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

The driver checks the time and size of each sensor's offers within each
pair and alternates execution order. It divides the buoy's packet count
by 40 for each run. Subtract the ALOHA fraction from the CSMA fraction
within each seed. Positive differences favor CSMA.

.. figure:: paired.svg
   :width: 100%
   :alt: CSMA gains 50 percentage points for seeds 0, 3 and 4 and zero for seeds 1 and 2. The mean is 30 points and the interval extends from minus 4 to 64 points.

   Each marker on the left represents one pair of simulations. The
   interval on the right summarizes five independent seed differences.

Interpret the interval
----------------------

In this release example, CSMA delivered 40 of 40 packets in each run.
ALOHA delivered 20, 40, 40, 20 and 20. The five differences average
0.30. The fixed-size 95% Student interval is approximately −0.04 to
0.64. It includes zero and the proposed 0.10 threshold. This small
example cannot settle the protocol choice. The interval is approximate
for five discrete outcomes and covers variation over seeds in this
geometry only.

The independent unit is a seed pair. The 400 offered packets share
traffic timing and contention within runs. Treating them as independent
replications would overstate precision. Keep failed runs visible and
investigate missing partners before summarizing a comparison.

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

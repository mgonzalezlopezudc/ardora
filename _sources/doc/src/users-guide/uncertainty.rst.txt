48. Understanding uncertainty and model limitations
===================================================

.. image:: ../chapter-art/users-guide/uncertainty.webp
   :class: chapter-art
   :width: 100%
   :alt: A lone instrument buoy rides the boundary between a passing squall and clear morning light.

The buoy heard every report with carrier sensing. With immediate
access it missed 60 of 200. Would you promise an improvement of at
least ten percentage points on the next deployment? Three questions
stand between these observations and that promise.

How much does the start time matter?
-------------------------------------

Recover the five differences in ``paired.json`` from
:doc:`Chapter 46 <controlled-experiments>`. If you have only the totals, try to
reconstruct the individual outcomes. Could every ALOHA run have lost
12 packets? That would also account for 60 losses. It would tell a
very different story about how the choice of start time affects
delivery.

.. figure:: ../researchers-guide/paired.svg
   :width: 100%
   :alt: Gains are 50, zero, zero, 50 and 50 percentage points. The interval around their mean extends below zero.

   Each marker on the left represents a pair of runs under the
   same simulated conditions. The interval on the right estimates
   uncertainty in the mean across start times.

The five gains sum to 150 percentage points. Divide by five to get
30. To measure their scatter, subtract 30 from each gain. Three
deviations are +20 and two are −30. The sample standard deviation
and the estimated standard error of the mean, in points, are

.. math::

   s = \sqrt{\frac{3(20)^2+2(-30)^2}{5-1}} = 27.39,
   \qquad \mathrm{SE} = \frac{s}{\sqrt{5}} = 12.25.

The first describes variation between pairs. The second concerns
precision of the estimated mean, treating pairs as independent.
Why use five here? The instruments repeat the same relative timing
every five seconds. A single unlucky start can spoil many successive
reports. Counting each packet as an independent trial would give
the repeated timing too much weight.

The benchmark uses a two-sided Student *t* interval. With four
degrees of freedom its 95% multiplier is about 2.776. Reproduce the
endpoints by taking 30 plus and minus 2.776 times 12.25. The result
runs from roughly **−4 to +64 percentage points**. The JSON file
expresses the endpoints as fractions. Both zero and our target of
ten points are inside. We have seen a large average gain, but these
runs leave open whether the mean gain exceeds our target.

Treat this interval as an approximation. Five differences taking
only two distinct values give little support for a normal model.
A quick sensitivity check needs no distributional assumption.
Omit one 50-point pair and the remaining mean is 25. Omit a tie
and it is 37.5. Neither calculation provides a guaranteed minimum.

Did we choose realistic inputs?
--------------------------------

Hold the protocol code fixed. Suppose every sensor is synchronized
to start on the minute after a common wake-up. A listening sensor
may hear silence because its neighbour's transmission is still
travelling. Five hundred random starts drawn from the old distribution
would still represent the wrong workload.

Return to the two ``Sense`` runs in :doc:`Chapter 22 <carrier-sensing>`. B has
a report ready at 1.4 s in one run and 1.6 s in the other. A's
signal reaches B at 1.5 s. Compare actual transmission times and
buoy deliveries on either side of that boundary. Treat this as a separate experiment. It
changes the network and cannot supply more pairs for the fleet mean.
For the fleet itself, obtain start-time logs from the instruments
before choosing which distribution to use.

What could the model never show?
---------------------------------

Suppose the instruments rely on a common clock and the simulation
keeps it perfect. No amount of seed variation will tell you when
clock drift erodes a guard interval. Likewise, an assumed fixed
acoustic speed cannot reveal refraction by a changing water column.
For a first check, compare the size of the omitted effect with the
timing margin. Two clocks separating at 20 microseconds per second
use up a 10 ms margin in **500 s**. This hypothetical rate gives
a test case for resynchronization. Measure the actual clocks before
selecting an interval at sea.

Plan a follow-up
----------------

Repeat the benchmark with ``--pairs 20`` and a fresh output directory.
Check the seed column. If seeds 0 through 4 recur, the expanded set
adds only 15 new pairs. Compute their mean separately before combining
the results. Report whether the interval still crosses ten points.
A narrower interval is plausible, although a change in scatter can
offset the increase in sample size.

In the release example seeds 5 through 19 give a mean gain of
34.33 points. Over all 20 pairs the mean is 33.25 points and the
approximate 95% interval runs from 19.12 to 47.38. The lower end
now exceeds the ten-point target for this workload. The extra runs
still tell us nothing about the energy needed to listen.

For each conclusion, name the evidence that could change it. More
independent pairs address sampling variation. Instrument logs address
the workload. A comparison with drift enabled addresses a missing
mechanism. Bring all three questions to :doc:`Chapter 49 <monitoring-mission>`,
where you will have just one matched pair and a decision to defend.

Before presenting the interval, check the :doc:`reporting guide
<../researchers-guide/reporting>` for the inputs another group will need.

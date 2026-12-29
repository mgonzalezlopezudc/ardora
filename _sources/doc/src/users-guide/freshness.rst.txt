.. _age-of-information-at-the-shore-station:

43. Information freshness and observation quality
=================================================

.. image:: ../chapter-art/users-guide/freshness.webp
   :class: chapter-art
   :width: 100%
   :alt: At a shore station overlooking a buoy, an operator watches a clock and a graph that stops at the last reading received.

A shore station monitors salinity, a measure of how much salt the
water contains. Its operator will use a sample for at most ten seconds
after collection. That limit is a choice for this exercise. A suitable
limit in the field would depend on how quickly the water changes and
what decision the operator has to make.

Consider two ways of carrying the samples ashore. Both deliver every
reading. At the end of a 36 s observation period, or **watch**, both
displays show the same value and both say it is 25 s old. Can we tell
which link served the operator better?

We need the history of the display. Start by drawing the interval during
which a single sample is useful. Then combine the intervals for a whole
watch and compare the result with a count of timely packets.

Which timestamp should the display keep?
-----------------------------------------

**At shore, track the freshest reading from each source.** Suppose a
sample taken at 7 s arrives at 10 s. At 11 s a delayed sample taken
at 4 s arrives. You have received two readings, but the freshest one
is still the 7 s sample. Its **Age of Information (AoI)** at 11 s
is 11 − 7 = 4 s.

In general, :math:`\Delta(t) = t - t_{\text{gen}}^{\text{latest}}(t)`.
Age grows by one second per second until a fresher reading arrives.
It then drops to that reading's delivery delay. This produces the
sawtooth below. Before the first sample arrives, the receiver
has no sample age to report.

.. figure:: maritime/display-age.svg
   :width: 100%
   :alt: Age rises from 3 s at time 10 to 6 s just before time 13. A late observation at 11 changes nothing. A fresh arrival at 13 drops the age to 2 s.

   At 11 s the newly arrived sample is seven seconds old. The
   display already has one only four seconds old. At 13 s a sample
   taken at 11 s arrives, so the age falls to two seconds.

How long does a sample remain useful?
--------------------------------------

Take a measurement at 6 s. With a ten-second age limit the last
instant at which the operator can use it is **16 s**. Delivery at
9 s leaves seven seconds on the display. Delivery at 15.706 s leaves
only 294 ms. Both copies meet the deadline. The difference matters
if the next measurement takes several seconds to arrive.

In the :doc:`observatory experiment </showcases/maritimegateway/freshness/doc/index>`
the instrument sends three readings by sound. The buoy starts
forwarding at 8 s. One path uses a cable. The other uses terrestrial
VHF data exchange (VDE-TER) followed by a short wired hop. Follow
the first 36 s on both paths.

Keep a log of one source
-------------------------

Here is the log for source 42. The first column identifies the
reading even when the gateway changes packet formats. Times are
seconds on the simulation clock, rounded to the nearest millisecond.

.. list-table::
   :header-rows: 1

   * - Sequence
     - Sample taken
     - Deadline
     - Ashore via cable
     - Ashore via VDE-TER
   * - 0
     - 1
     - 11
     - 8.000
     - 12.826
   * - 1
     - 6
     - 16
     - 9.000
     - 15.706
   * - 2
     - 11
     - 21
     - 11.976
     - 17.306

Cover the last two columns. At 14 s, which sample would you want on
the screen? Any sample taken at or after 4 s would meet the age limit.
Now uncover the columns. The cable has delivered all three. The radio
path has delivered only the first. Its reading is **13 s old**, even
though it arrived just over a second ago.

Count readings, then count seconds
----------------------------------

For the archive, count unique receipts. Both paths score **3 out of 3**.
For a ten-second delivery deadline, compare each receipt with the
deadline in its own row. The cable scores **3 out of 3** and the radio
path **2 out of 3**. The first radio delivery misses by about 1.826 s.

Now ask what fraction of the watch the operator could actually use
the display for this source. A reading taken at time :math:`g` and delivered at
:math:`a` can satisfy the age limit from :math:`a` until
:math:`g+10`. If it arrives later than that, it contributes no fresh
time. Draw an interval for each reading, then take their **union**.
Two usable readings at once still give the operator only one second
of service per second.

.. figure:: maritime/fresh-time.svg
   :width: 100%
   :alt: The cable provides one continuous fresh interval from 8 to 21 seconds. The radio path is fresh from 15.706 to 16 seconds and from 17.306 to 21 seconds.

   Follow each row across the same watch. Grey means there is no
   reading yet. Orange means the last reading is already too old.
   The short green interval before 16 s is the second radio reading's
   entire useful life on screen.

* **Cable.** The usable intervals are approximately 8–11, 9–16 and
  11.976–21 s. They overlap. The display stays fresh for almost
  13 s, or **36.1%** of the watch.
* **Radio path.** The first reading arrives too late. The next one
  contributes 16 − 15.706 = 0.294 s. The last contributes
  21 − 17.306 = 3.694 s. Together they give about 3.988 s, or
  **11.1%** of the watch.

As a check, imagine adding the three cable intervals separately.
You would get about 19 s. From 9 to 11 s alone, that calculation
credits two samples for the same two seconds. Taking the union counts
exactly what the operator experienced.

The denominator is the entire 36 s, including the time before the
first receipt. For a mean age, the age before that first receipt
is undefined. Report how long the display had data alongside that
mean. The experiment's analysis script reports those quantities and
deadline counts. The fresh fractions above are a separate calculation
from the receipt times.

Here we count a reading exactly ten seconds old as usable, following
the deadline analysis. The :doc:`tutorial's DTN sink
</tutorials/maritime/doc/index>` rejects a record at its expiry time.
That distinction can change a packet count at a boundary. A single
instant contributes no duration to the intervals above.

Recalculate the two displays
~~~~~~~~~~~~~~~~~~~~~~~~~~~~

Use the rounded log above. The coloured spans show when the latest
reading meets the age limit. Start at 10 s and reduce the limit to
7 s. In the rounded log the first cable sample is exactly seven
seconds old at receipt. It counts as timely but adds no display time.
The next two intervals overlap, giving **9 s** of continuous service
from 9 to 18 s. On the radio path only the last sample qualifies,
from 17.306 to 18 s, or **0.694 s**. Raise the limit to 36 s.
Neither path earns credit before its first receipt or after the
watch ends.

.. raw:: html
   :file: ../instruments/freshness.html

Measuring freshness in ARDORA
------------------------------

Run ``RecordedObservatoryUdp`` in ``showcases/maritimegateway``
and ``RecordedObservatoryVdeTer`` in ``showcases/maritimegatewayvde``.
Both use ``recorded-surface-observatory.ini``. The
:doc:`recorder commands </showcases/maritimegateway/freshness/doc/index>`
save the events for each path to a separate CSV file.

Match each receipt to the creation event by source and sequence.
Use ``observation_freshness.py`` with ``--start 0 --horizon 36 --deadline 10``.
Check sequence 1 first. Its 294 ms of useful time on radio would
disappear from a display sampled only at whole seconds strictly
before its deadline. The arrival timestamps let you integrate the
whole interval.

Decide what to change
---------------------

**At 14 s** an earlier radio opportunity could help. **At 30 s** the
last sample is 19 s old on both paths. Even an instantaneous link
would have the same problem. The sensor stopped sampling at 11 s.
If the watch must stay current, first arrange for more samples.

Try a design calculation. Suppose a new measurement is available
every :math:`P` seconds, every one arrives in order and each takes
the same time :math:`D` to deliver. Age falls to :math:`D` at each
arrival and approaches :math:`D+P` just before the next. With a
3 s delivery delay you could sample every 7 s and just meet a 10 s
age target after the first arrival. Lose one update and the peak
approaches 17 s. A regular schedule with no spare time is fragile.

Return to the :doc:`ferry <chart>`. Two reports may both be 30 s old. A
straight-line prediction can still fit the ferry that kept its course and miss
the one that turned. A navigator may therefore need the error in metres. For a
salinity display, count the seconds without a usable reading.

For a final experiment, try the :doc:`two-source capstone
</showcases/maritimecapstone/doc/index>`. Before comparing total
deliveries, separate the fixed sensor's records from the vehicle's.
The buoy sends one reading every half second once the contact opens.
Pick a reading near the back of the queue. If three older readings
ahead of it disappear, how much earlier could it leave? With the same opening
time and no empty slots, removing three departures saves **1.5 s**.
In :doc:`Chapter 49 <monitoring-mission>`, test whether that saving
improves the display while leaving gaps in the laboratory's archive.
The :doc:`researcher’s guide </doc/src/researchers-guide/index>`
shows how to test whether a difference survives another set of runs.


A display can also be fresh and incomplete. In :doc:`Chapter 38 <representation>`
the threshold policy omitted three values on purpose. If the task is
to reconstruct the entire temperature curve, report the fraction of
samples represented and the reconstruction error as well as age.

We have used the receiver's log throughout this chapter. Could the
sender reconstruct the same history from acknowledgements alone?
Test that assumption in :doc:`Chapter 44 <confirmation>`.

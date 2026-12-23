How long is the reading fresh enough?
======================================

The operator at a coastal observatory wants a salinity reading at
most ten seconds old. A colleague studying the tide wants the complete
record at the end of the day. They buy the same instrument. Do they
need the same service?

Use the first 36 seconds of the :doc:`observatory experiment
</showcases/maritimegateway/freshness/doc/index>` to decide. The
instrument sends three samples. They cross the water by sound.
At 8 s the surface gateway opens for business. One run uses a cable
from the gateway to shore. The other uses a terrestrial VHF data
exchange followed by a short wired hop. Both deliver every reading.
The payload even has the same value each time.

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
the display. A reading taken at time :math:`g` and delivered at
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

Return to the :doc:`ferry <chart>`. A missed report also makes that
track older, but a straight course and an abrupt turn give very
different prediction errors at the same age. Choose the quantity
the operator needs. For a chart it may be metres of position error.
For a sensor it may be seconds without a usable reading.

For a final experiment, try the :doc:`two-source capstone
</showcases/maritimecapstone/doc/index>`. Before comparing total
deliveries, separate the fixed sensor's records from the vehicle's.
Would a faster optical transfer help both senders? Look at the
listening energy of the vehicle as well as the receipts ashore.
The :doc:`researcher’s guide </doc/src/researchers-guide/index>`
shows how to test whether a difference survives another set of runs.

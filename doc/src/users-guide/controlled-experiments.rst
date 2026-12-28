46. Designing controlled simulation experiments
===============================================

.. image:: ../chapter-art/users-guide/controlled-experiments.webp
   :class: chapter-art
   :width: 100%
   :alt: Four matching sensors on the seabed face one buoy in a sheltered, sunlit inlet.

Four seabed instruments send regular reports to a single buoy.
In one run the buoy receives only 20 of the 40 reports. Could a
single pair of closely timed senders account for all 20 losses?
Should all four listen before transmitting? Before you
run anything, decide how much improvement would justify a change.
We will use **ten percentage points** of additional delivery as a
trial target. Keep the cost of listening as a separate question.

What must stay the same?
------------------------

Imagine replaying a morning at sea. In the first replay a sensor
starts transmitting immediately. In the second it listens, detects
a neighbour and waits. Which times should match across replays?

Match the times when the applications **offer** their messages.
Allow the times when the radios start transmitting to differ. Forcing
the second set of times to match would remove the very effect we
want to measure. This distinction also matters when replaying vehicle
tracks. If a protocol steers the vehicle, fixing its entire future
track would prevent us from observing that response.

.. figure:: ../researchers-guide/sensor-fleet-scenario.svg
   :width: 100%
   :alt: Four instruments offer identical traffic in the two runs of a pair. The buoy measures delivery.

   Follow one instrument through the two runs. Keep its location,
   first report time, period and message length. Change the access
   rule for the whole fleet and account for the difference in frame
   length.

Write the comparison before collecting results
-----------------------------------------------

In ``SensorFleet`` each stationary instrument chooses a first report
time between 1 and 5 s. It then sends ten reports at 5 s intervals.
Each carries 48 bytes of application data before UDP, IP and link headers.
A 60 s run gives the last report, offered by 50 s, at least
10 s to arrive. Count packets received at the buoy by the end of the
run. Keep all 40 offered datagrams in the denominator, even if a
radio still has work waiting.

Use immediate transmission (ALOHA) as the baseline. In the comparison,
carrier sense multiple access (CSMA) gives each sender a chance to
defer. Recall the :doc:`blind interval <sharing>`. If a second sensor
listens before the first signal reaches it, both can still transmit.
Predict a small difference when the reports are already well separated.
Explain why closely spaced reports might produce either a large gain
or no gain at all.

Check the geometry in ``tests/maritime/omnetpp.ini``. The instruments
lie 1 m apart in a line at 15 m depth. Even the two farthest apart
hear one another after just 2 ms at 1,500 m/s. Compare that with
the 200 ms blind interval in :doc:`Chapter 22 <carrier-sensing>` before applying
the result to a widely spaced fleet.

The two configurations select
``AcousticInterface`` and ``AcousticCsmaInterface``. As in the
:doc:`two-sensor experiment <carrier-sensing>`, the first adds 23 MAC
bytes and the second adds 21. At this fleet's 10 kbit/s the difference
is 1.6 ms per frame. We can compare the two interfaces as supplied.
To isolate the effect of listening we would have to match the frame
durations too.

For each seed :math:`s`, let :math:`C_s` and :math:`A_s` count the
received packets under CSMA and ALOHA. Express the paired gain in
percentage points.

.. math::

   d_s = 100\,\frac{C_s-A_s}{40}.

A gain of ten points corresponds to four additional packets per run
on average. Could one pair of senders account for all 20 losses?
Yes. The same two frames could overlap at the buoy every five
seconds. Losing both in ten successive rounds would cost 20 reports.
Five losses from each of four sources give the same total. Use
per-source counts and arrival times to distinguish the explanations.

Run five matched pairs
----------------------

With the release build available, start in the repository root.

.. code-block:: bash

   source ./setenv
   work=$(mktemp -d)
   python3 tests/maritime/maritime.py benchmark --sizes 4 --pairs 5 \
       --output "$work/pairs"
   cat "$work/pairs/paired.json"

The driver checks the offered sizes and times in each pair and
alternates which protocol runs first. Merely reusing the seed would
leave a risk that an extra random draw in the access protocol changed
the traffic. If the pairing check fails, compare the first differing
application event before trying to explain the reception counts.

Read ``delivery_fractions`` first. In the release example, seed 0
gives 0.5 for ALOHA and 1 for CSMA. Recover 20 and 40 receptions.
The increase is 50 percentage points, or a doubling relative to the
baseline. Seed 1 gives 40 under both rules. Inspect the remaining
pairs and keep the differences, including ties, for :doc:`Chapter 48 <uncertainty>`.

Test your interpretation
------------------------

Suppose the four radios together report 39 data transmissions and the buoy receives
all 39. The fleet still offered 40. For this question the delivery
fraction is 39/40, or 97.5%. A conditional success rate of 39/39
would conceal the missing opportunity. Find the queue or expiry
event before attributing the shortfall to the channel.

Save the command, revision, build mode, seed list and output with
your prediction. The :doc:`paired comparison <../researchers-guide/comparisons>`
extends this design to other fleet sizes. First ask whether the
channel in these carefully matched runs resembles a real site.
That question leads to :doc:`Chapter 47 <measured-links>`.

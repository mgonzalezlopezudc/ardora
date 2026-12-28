38. Marine observations and their representation
================================================

.. image:: ../chapter-art/users-guide/representation.webp
   :class: chapter-art
   :width: 100%
   :alt: An oceanographer inspects a caged temperature probe on a research vessel, with a buoy and coast station beyond.

A buoy receives a temperature reading by sound and sends it on by
radio. The coast station puts the reading in a new UDP datagram.
A survey vessel later arrives with a stored copy of the same reading.
How many measurements should the laboratory archive?

At each change of service the packet headers can change. Even the
payload value makes a poor identifier. Imagine three successive samples
of water at exactly 12 °C and one retransmission. Counting distinct
temperatures gives one. Counting received messages gives four. To
recover the three observations we need information that originates
at the instrument and survives every transfer.

Observation identity and age
-----------------------------

Give each instrument a source identifier and number its readings in
order. If source 42 sends sequences 0, 1, 1 and 2, the shore archive
contains **three distinct observations**. Both copies of sequence 1
refer to the same measurement. Sequence 1 from source 43 would be a
fourth observation.

Keep the original creation time with the pair. Even if a buoy sends
a new packet for the final hop, time already spent underwater counts
towards the age of the sample.

The purpose of the measurement matters too. An oceanographer reconstructing yesterday's
temperature curve may want every missing sample. An operator deciding
whether to dispatch a vehicle wants the latest usable reading now.
A late packet can improve the historical record without changing
what the operator sees.

Make the units travel with the value
--------------------------------------

Imagine the console shows the number 12. It might mean 12 °C, 12 m of
water below the instrument or the twelfth sample. A source identifier
and timestamp establish provenance. The data format must also tell
the receiver which quantity it has and how to interpret the number.

For a temperature time series in ARDORA, the input column ``valueC``
defines degrees Celsius and ``timeNs`` defines nanoseconds. The first
time in the example is 1,000,000,000. Divide by a billion to compare
it with the 1 s mark in the event log. A timestamp expressed in the
wrong unit can make all of the following age checks meaningless.

Read the sampling policy
-------------------------

Start with the sensor. Is every measurement meant to produce a packet?

Sampling and reporting
~~~~~~~~~~~~~~~~~~~~~~

:ned:`MarineObservationSource` can send a periodic synthetic payload
or read a time series from a CSV file. Compare ``NumericEverySample``
and ``NumericThreshold`` in ``numeric-workload.ini``. Both use the same
absolute sampling times (``timeNs``) and temperatures (``valueC``).

.. admonition:: A temperature that rises by 0.4 °C per sample

   The source reports 12.0 °C. With a change threshold of 1.0 °C,
   the next values, 12.4 and 12.8 °C, stay below the threshold.
   At 13.2 °C the source reports again. The reference is still
   **12.0 °C**, the last value that generated a report.

   What if the temperature stays steady? Set ``maxSilence`` to
   request a periodic reminder. With a report at 1 s and a 5 s
   limit, the first sample at or after 6 s triggers a report.
   If the next sample comes at 8 s, the source waits until 8 s.
   An empty input stream produces no reminder.

To share the framing cost across samples, set a positive
``maxBatchItems`` and bound the wait with ``maxBatchWait``. Match
the limits on :ned:`MarineObservationSink`. The outer header dates
the batch when the source sends it. Each item retains its own sample
index and creation time. If the source batches samples taken at 1
and 2 s and sends them at 3 s, the batch is new but the first sample
is already two seconds old. Check age limits for individual items.

Reconstruct the reporting sequence
------------------------------------

Use ``examples/maritimegateway/numeric-workload.csv``. The instrument
samples once a second from 1 through 6 s. The temperatures are 10,
10.4, 11, 11, 10.5 and 12 °C. With a one-degree threshold, mark every
sample that differs by at least one degree from the last report.
Keep the first sample. Predict how many distinct readings the
laboratory will receive.

.. code-block:: bash

   cd examples/maritimegateway
   work=$(mktemp -d)
   for c in NumericEverySample NumericThreshold; do
       ardora --release -u Cmdenv -f numeric-workload.ini -c "$c" -r 0 \
           "--*.recorder.outputFile=\"$work/$c.csv\"" --result-dir="$work/$c" || break
       grep -E ' (generated|suppressed|unique) ' "$work/$c"/*.sca
       cut -d, -f1-3 "$work/$c.csv"
   done

Read the ``sent`` and ``received`` rows separately. The CSV also
includes source metadata. Counting every row would count events
at both ends of a transfer.

In ``NumericThreshold``, number the six samples from zero. The
selected samples have indices **0, 2 and 5** in the numeric payload.
Only generated reports consume a header sequence number, so their
sequences are **0, 1 and 2**. A gap between sample indices can
therefore occur even when the network delivers every report.

With every sample enabled, six records reach shore. Under the threshold
rule the source sends at **1, 3 and 6 s**. Three readings are suppressed
and the other three reach shore. Counting against six samples gives 50%
representation in the archive. Counting against three generated reports
gives 100% delivery. Write down the denominator before describing a loss.

.. _a-decision-made-underwater:

When a station misses a change
------------------------------

An empty queue at the buoy is ambiguous. Has the water stayed at the
same temperature, or has the instrument sent an update that the buoy
missed?

Run the three stations in ``showcases/livingocean``. In ``Missed``,
station 1 measures a rise from 12 to 16 °C at 10 s. The gateway
deliberately discards the report before recording it as an arrival.
The station remembers the value it sent. With a 1 °C threshold it has
no reason to send 16 °C again. The buoy never learns of the rise.

Run ``Lost`` with the same missing packet. This time the sensor sends
every sample. Look for station 1's next reading at 11.2932 s in the
buoy's ``ingress0`` rows. The difference between the two runs is the
reporting policy. In ``Adaptive`` the acquisition times themselves change.

From an activated checkout with SciPy, NumPy and GNU time, run

.. code-block:: bash

   python3 showcases/livingocean/check.py --mode release

Open ``results.json`` in the printed directory. Compare radio joules,
acquisitions, unique shore samples and the fraction of uncovered points.
For oxygen, use ``OxygenGap/quality.csv``. A missing value at the buoy
cannot by itself tell you whether the sensor sampled the water.

Two other examples isolate failures on the path. In
``showcases/oceanaccess``, compare ``Collision`` and ``Separate`` to see
why different departure times can produce identical arrival times.
In ``showcases/oceantransfer``, compare ``Handover`` and ``LostProgress``
to see how a missing bitmap changes which object segments a vehicle
must retransmit after leaving optical range.

To watch the loss in Qtenv, select Fusion and reset its palette. In
``showcases/livingocean`` run ``WatchFront`` and ``WatchMiss`` at 1× zoom.
Pause just before 10 s and follow the first station's sent count and
the buoy's estimate through 11.6 s.

For the scale comparison use ``python3 tests/maritime/maritime.py ocean``
from the repository root. Read ``ocean/devices/results.json`` in the
printed output directory. Both 48-station runs send 192 reports. With
only 24 slots assigned to stations, pairs overlap at the buoy and no
readings reach shore. Check the transmission vectors before attributing
a missing reading to a silent sensor.


Consider a long interval with no reports. To distinguish an unchanging
temperature from a lost update, compare acquisition times with generation
and reception events. Then try the :doc:`autonomous observatory
</showcases/autonomousobservatory/doc/index>`. Follow the report that
triggers a coastal warning and the copy sent back through the buoy.

So far the source could attempt a transmission immediately. In
:doc:`Chapter 39 <contacts>` even a willing sender has to wait for a ship.

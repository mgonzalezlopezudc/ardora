.. _what-does-a-field-comparison-establish:

47. Comparing simulation results with field measurements
========================================================

.. image:: ../chapter-art/users-guide/measured-links.webp
   :class: chapter-art
   :width: 100%
   :alt: A technician lowers an instrument from a survey vessel to measure the water column.

Suppose a model reproduces the typical signal level across a stretch
of sea to within a decibel. Would you trust it to predict how often a
weak, distant transmitter interferes with a ship?

An occasional strong signal matters more to that question than a typical
one. We need a measurement of the upper part of the distribution. The
first comparison below shows how different the answer can be when we
change the fraction of time we examine.

For each comparison, identify what the instrument observed, what we
calculated from it and what quantity the simulation predicts. The radio,
water level and sound speed records come from different sites. Each
recipe identifies its inputs and runs locally after download.

How strong was the radio signal?
--------------------------------

Radio field strength is the electric field at the receiving site.
Here the reference for 0 dBµV/m is one microvolt per metre. Read a
**time exceeded** of 1% as the field level surpassed during approximately
one hundredth of the observation time. That row describes strong signals.

On the Kippure–Dalton crossing of the Irish Sea, the measured field
exceeded 19 dBµV/m for half the observation period. The P.1812-8
calculation gives 18.143 dBµV/m. Before treating that as a good fit,
compare the stronger signals that occur less often.

.. list-table:: Fixed 95.30 MHz path, normalized to 1 kW
   :header-rows: 1

   * - Time exceeded
     - Measured (dBµV/m)
     - Predicted (dBµV/m)
     - Difference (dB)
   * - 1%
     - 39
     - 49.719
     - +10.719
   * - 10%
     - 21
     - 39.968
     - +18.968
   * - 50%
     - 19
     - 18.143
     - −0.857

Subtract the measurement from the prediction in each row. At 50%
the model is low by less than 1 dB. At 10% it is high by almost
19 dB. Applying a constant correction to fit the median would make
the latter discrepancy larger.

Use the recipe in ``showcases/maritimecoast/MEASUREMENTS.md`` to
recompute the fields from ITU-R Study Group 3 record 200534. The
terrain profile is 235.1 km long, compared with 234.3 km in the
archive. Terrain and terminal heights are approximate. One fixed
broadcast link cannot predict AIS packet delivery to a moving vessel.

What caused the gap in AIS reports?
------------------------------------

To explore a moving vessel, use the synthetic crossing in
``showcases/maritimecoast/crossing.ini``. Run
``python3 tests/maritime/harbour_services.py`` from the ARDORA root
and open ``crossing.csv`` in the printed directory. Compare
``TrackOpen`` with ``TrackRidge``. Both runs transmit the same 26
reports. With the ridge, shore misses nine in a row.

Find the transmission at 120.400 s. :ned:`CoastalTrackPathLoss`
uses the vessel position and carrier frequency to look up a loss of
121.716 dB. Subtract it from the transmitted 40.969 dBm. The resulting
−80.747 dBm falls below the chosen −80 dBm sensitivity. Repeat the
comparison with ``TrackSensitive``. Lowering the threshold to −90 dBm
lets shore decode this report and the other eight. This comparison
isolates the effect of receiver sensitivity for the invented terrain.
The Irish Sea record above provides no calibration for this voyage.

Did the gauge reading survive transmission?
--------------------------------------------

A tide gauge records water height relative to a local reference
level, or **datum**. Mean lower low water averages the lower of the
daily low waters over a reference period. A positive height above
that datum tells us where the surface lies. We still need the seabed
elevation to determine water depth.

The San Francisco gauge measured 1.265 m above mean lower low water at
00:18 UTC on 1 July 2023. The exercise rounds ties away from zero.
The fourth AIS weather message should therefore carry **127 cm**.
Use the NOAA download commands in ``showcases/maritimecoast/README.md``
and run ``check_tide.py``. It checks five measurement times and heights
on the receiving side of the A Coruña radio exercise.

Keep the two comparisons separate. Across 239 directly observed
six-minute samples, the mean absolute difference from NOAA's tide
predictions was 10.259 cm. All five transmitted levels agreed with the
rounded observations. This second check tells us about the radio
message. A depth calculation would also need a chart at the same
site with a compatible height reference.

How much time did the sound spend in water?
--------------------------------------------

A **cast** records conditions as an instrument moves through the
water column. For a vertical ray, a layer of thickness :math:`h` and
constant sound speed :math:`c` contributes :math:`h/c` seconds. Slower
layers take more time to cross than equally thick faster layers.

Follow ``showcases/maritimecoast/acoustic/README.md`` to run a vertical
link through the depth range of a HydrOffice cast. For each of 79
layers, integrate the reciprocal of speed over depth. The layer times
sum to 11.448005 ms. ARDORA gives 11.740000 ms at a constant 1500 m/s
and 11.446660 ms when speed varies linearly between the endpoints.
The cast supplies sound speeds. Arrival times are calculated.

Measure from the start of transmission to the start of reception.
Using the end of reception would add 1.1 s of airtime to an 11 ms
propagation measurement. See :doc:`Chapter 17 <ch-acoustic>` for the radio states.

When does the buoy learn of a change?
--------------------------------------

With the optional MIoT checkout built as described in the repository
README, run ``make check-miot MODE=release``. This separate synthetic
150 m link uses the Constrained Application Protocol (CoAP) to carry
Sensor Measurement Lists (SenML). At 5 s the temperature rises to
14 °C. With polling the buoy learns of it at 7.485 s. A subscription
with Observe delivers it at 5.253 s. A noise pulse masks the update
in ``SenmlLoss`` and the retry arrives at 7.690 s.

Compare ``SenmlDelayed`` to ``SenmlLoss``. Both use 291 CoAP bytes.
Holding the next sample at the sensor for 1.5 s increases the total
time displaying old values from 2.943 to 4.443 s. The measured
quantity is now the :doc:`freshness <freshness>` of the display. The cast above
cannot tell us how long the sensor waits before sending.


From measurements to an experiment
-----------------------------------

Return to the :doc:`25 m path <at-sea>`. A stopwatch at the application
includes the preamble and frame bits. A sound-speed profile can help
predict the travel time of the leading edge. To check that prediction,
compare the starts of transmission and reception. To decide whether
the reading arrived in time to use, keep the application timestamps too.

Try correcting every predicted field level by adding 0.857 dB.
Which residual vanishes? The median now matches exactly, while the
10% residual grows to +19.825 dB. A fit at the median can make the
strong-signal prediction worse. Reserve a second path or observation
period for checking a correction chosen from the first.

In :doc:`Chapter 48 <uncertainty>` we return to the five fleet comparisons. Would
running another hundred seeds tell us whether we used the right
propagation model for the crossing?

Use the :doc:`validation guide <../researchers-guide/validation>` to
separate observations used for fitting from those used to test a prediction.

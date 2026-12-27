Checking a packet receiver against independent references
=========================================================

.. image:: ../chapter-art/photorealistic/where-a-packet-disappears.svg
   :alt: Check sensitivity before interpreting packet errors. Even an eligible signal can fail to decode.

The receiver reports 1,022 decoding failures. You expected 1,000. Before
chasing those extra 22, check the denominator. Did the radio try to decode
every packet you counted?

ARDORA’s six reference cases let you check received power and packet error
sampling separately. Start with the power that reached the antenna.

A power calculation and a probability
--------------------------------------

An analytical link budget predicts the desired signal power at a
specific position. Compare that prediction with the recorded power
before interpreting packet counts. A signal below sensitivity may
never reach the packet error rate (PER) model.

For an eligible attempt the PER table specifies a probability.
At PER 0.1, 10,000 attempts give an expected **1,000 failures**.
A random sample need not contain exactly 1,000. The test therefore
checks a range of counts. The power test and the probability test
can pass independently. Neither establishes the range of a modem
at sea.

Running the ARDORA validation suite
------------------------------------

.. figure:: validation-scenarios.svg
   :width: 100%
   :align: center
   :alt: Left panel shows three stochastic PER links of 10,000 eligible attempts checked against binomial bounds. Right panel shows FreeSpace, LossyFlatSea two-ray reflection, and SphericalEarth diffraction geometries.

   The six qualification scenarios executed by ``make validation``: stochastic
   PER table sampling (left) and deterministic over-water RF link budgets
   (right).

.. code-block:: bash

   work=$(mktemp -d)
   make validation OUTPUT="$work/validation"
   python3 -m json.tool "$work/validation/report.json"

Omit ``OUTPUT`` to write to a fresh temporary directory, or add ``MODE=debug``
for matching debug builds. Always pass a new destination directory so runs from
different builds never mix, and archive the report, input snapshots, logs, and
raw results together.

1. Check stochastic packet drops
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

.. list-table:: Synthetic packet error rate (PER), run 0, seed set 42
   :header-rows: 1

   * - Configuration
     - Target PER
     - Observed failures
     - Accepted failures
   * - ``SyntheticPer01``
     - 0.1
     - 1,022
     - 913–1,089
   * - ``SyntheticPer05``
     - 0.5
     - 5,011
     - 4,853–5,147
   * - ``SyntheticPer09``
     - 0.9
     - 8,994
     - 8,911–9,087

Read the counters on ``receiver.receiver``. The transmitter's
radio also exposes them. Require **10,000 attempts** and **zero
out-of-table queries**. A signal rejected before the attempt
increments neither attempts nor PER failures.

.. figure:: sampling-bounds.svg
   :width: 100%
   :alt: The observed 1,022 failures and expected 1,000 lie inside the test bounds of 913 to 1,089 failures.

   Read the first row as a test of the failure count in a new run. The bounds
   apply to this number of attempts and this configured probability.

The two-sided binomial bounds divide a family-wise significance
level of 0.01 across three profiles. In the first row the observed
1,022 lies between 913 and 1,089. Another seed can give a different
count and, occasionally, a value outside the interval even with
correct sampling. Investigate such a result before changing any
bounds.

2. Check analytical link budgets
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

.. list-table:: Desired signal power, run 0, seed set 0
   :header-rows: 1

   * - Configuration
     - Reference (dBm)
     - Sample count
   * - ``FreeSpace``
     - −46.639
     - 2
   * - ``LossyFlatSea``
     - −51.598
     - 2
   * - ``SphericalEarth``
     - −119.660
     - 2

The runner converts each positive watt sample via
:math:`10\log_{10}(P_{\text{W}}) + 30` and checks agreement within **0.0005 dB**
(half the last published decimal place) against the recorded
:doc:`link budgets </showcases/wireless/maritimepropagation/doc/index>`. Both
samples come from the same stationary link. They test repeatability under
fixed conditions. Measuring variation across sea states would require
independent observations in different conditions.

Separate travel time from packet delay
--------------------------------------

In the :doc:`first acoustic experiment <../users-guide/ch-maritime>` the frame took
188.8 ms to send. A useful test is to recover that value from the
receiver without consulting the transmitter. Vary range and sound
speed independently, subtract the predicted travel time and look
for any systematic change in the remainder.

.. code-block:: bash

   work=$(mktemp -d)
   python3 tests/maritime/research.py sensitivity "$work/grid"

.. figure:: validation-grid.svg
   :width: 100%
   :align: center
   :alt: Twelve-cell sensitivity matrix across three ranges, two sound speeds, and two thresholds, alongside a bar chart showing constant 188.8 ms frame overhead plus slant-range travel time.

   Left: delivery counts and mean delays across all 12 cells (two 3,000 m cells
   at −80 dBm fall below sensitivity and leave delay undefined). Right:
   subtracting slant-range travel time leaves a fixed overhead constant to
   within 10 ns across all six full-delivery controls.

Keep the receiver 15 m above or below the transmitter. Choose a horizontal
separation of 20, 1,000 or 3,000 m. At each separation, try both sound speeds
(1,450 and 1,550 m/s) and both sensitivity settings (−130 and −80 dBm). That
gives 3 × 2 × 2 = 12 cases. Use the sloping distance between the endpoints for
the travel time.

* At 3,000 m, the −80 dBm threshold drops all three datagrams at both
  sound speeds. At −130 dBm, all three arrive at every range and speed.
  Leave mean delay **undefined** when nothing arrives. A zero would make a
  broken link look instantaneous.
* For the six controls at −130 dBm, compute the slant range
  :math:`d = \sqrt{x^2 + 15^2}` and divide by the sound speed :math:`c`.
  Subtract this travel time from the application delay. The remaining
  time for serialization and processing varies by less than **10 ns** across
  the controls. Check ``delay_offset_span_s`` in ``sensitivity.json``.

In :doc:`reporting`, use these results to explain which parts of your
experiment you checked independently and what a reader would need to
repeat it.

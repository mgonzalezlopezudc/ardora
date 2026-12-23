Qualify a receiver model
========================

If a packet goes missing, did too little power reach the receiver
or did the receiver reject a signal it could hear? Check the two
mechanisms independently. A link budget predicts power at the antenna.
A packet error table specifies a probability for an eligible attempt.
One can be correct while the other is wrong. Neither check establishes
how a particular modem performs at sea.

Run six reference cases
-----------------------

The built-in validation suite checks three stochastic packet-error-rate (PER)
profiles and three over-water radio propagation budgets in one pass:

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

Each receiver must record **10,000 attempts** and **zero out-of-table queries**.
Read counters on ``receiver.receiver`` (the transmitter's radio also exposes
these counters). Notice an important boundary: a signal rejected before
eligibility—for instance, below sensitivity—increments neither attempts nor PER
failures. The two-sided binomial bounds split a family-wise significance level
of 0.01 across the three profiles; changing the seed shifts the exact count
inside those bounds without invalidating the sampling model.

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
:doc:`link budgets </showcases/wireless/maritimepropagation/doc/index>`. The two
samples repeat a stationary link; they check determinism, not independent sea
states.

Separate travel time from packet delay
--------------------------------------

In the :doc:`opening example <../users-guide/at-sea>` the frame took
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

The 12 cells cross horizontal ranges of **20, 1,000, and 3,000 m**, sound
speeds of **1,450 and 1,550 m/s**, and sensitivity thresholds of **−130 and
−80 dBm** with a 15 m vertical depth offset.

* **Cutoff check:** At 3,000 m, the −80 dBm threshold drops all three datagrams
  at both sound speeds, while −130 dBm delivers all three at every range and
  speed. Keep mean delay **undefined** in zero-delivery cells—substituting zero
  would make a broken link look instantaneous.
* **Overhead invariance check:** For the six full-delivery controls, compute
  slant range :math:`d = \sqrt{x^2 + 15^2}`, divide by sound speed :math:`c`,
  and subtract that travel time from application delay. The residual
  serialization and processing time stays constant to within **10 ns** across
  the entire grid—verify ``delay_offset_span_s`` in ``sensitivity.json``.

Once your receiver and link budgets pass qualification, continue to
:doc:`reporting` to package evidence tiers, provenance, and plots.

Qualify a receiver model
========================

Choose a reference independent of the code being checked. Sampling a
synthetic probability table tests the receiver's random decisions.
Checking the received power against a link budget tests a physical
calculation. Neither establishes accuracy for a deployed modem.

Run six reference cases
-----------------------

.. code-block:: bash

   work=$(mktemp -d)
   make validation OUTPUT="$work/validation"
   python3 -m json.tool "$work/validation/report.json"

Omit ``OUTPUT`` for a fresh temporary directory. To use matching debug
builds, add ``MODE=debug``. A named destination must be new to avoid
mixing runs. Keep the report, input snapshots, simulation logs and raw
results together.

.. list-table:: Synthetic packet error rate (PER), run 0, seed set 42
   :header-rows: 1

   * - Configuration
     - Target PER
     - Observed failures
     - Accepted failures
   * - SyntheticPer01
     - 0.1
     - 1,022
     - 913–1,089
   * - SyntheticPer05
     - 0.5
     - 5,011
     - 4,853–5,147
   * - SyntheticPer09
     - 0.9
     - 8,994
     - 8,911–9,087

Each receiver must report 10,000 attempts and zero out-of-table queries.
Use ``receiver.receiver``. The transmitter's receiver also reports these
counters. A packet rejected before eligibility contributes to neither
attempts nor PER failures. The historical two-sided binomial bounds divide
a total significance level of 0.01 across three profiles. A different
seed can give a different count inside the same bounds.

.. list-table:: Desired signal power, run 0, seed set 0
   :header-rows: 1

   * - Configuration
     - Reference (dBm)
     - Sample count
   * - FreeSpace
     - −46.639
     - 2
   * - LossyFlatSea
     - −51.598
     - 2
   * - SphericalEarth
     - −119.660
     - 2

The runner converts each positive watt sample using
``10 log₁₀(P in watts) + 30``. The tolerance of 0.0005 dB is half
the last published decimal place. This compares against the recorded
:doc:`link budgets </showcases/wireless/maritimepropagation/doc/index>`.
The two samples repeat a stationary link. They are not independent
measurements of sea conditions.

Separate travel time from packet delay
--------------------------------------

.. code-block:: bash

   work=$(mktemp -d)
   python3 tests/maritime/research.py sensitivity "$work/grid"

The 12 cells cross horizontal ranges of 20, 1,000 and 3,000 m, speeds
of sound of 1,450 and 1,550 m/s and sensitivity thresholds of −130 and
−80 dBm. These synthetic choices exercise a cutoff. At 3,000 m, the
higher threshold loses all three datagrams at both speeds in the example.
The lower threshold delivers all three at every range and speed.

For those six full-delivery controls, compute the slant range from the
horizontal distance and 15 m depth. Divide by sound speed and subtract
that travel time from application delay. The remaining serialization and
processing time should stay constant to within 10 ns across the grid.
Inspect ``delay_offset_span_s`` in ``sensitivity.json``. Keep missing
delays undefined when delivery is zero.

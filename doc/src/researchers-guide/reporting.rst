Report a reproducible result
============================

Would you recommend changing the fleet's access protocol? Here is
one way to report the :doc:`paired experiment <comparisons>`.

   With four fixed sensors, listening before sending improved delivery
   by 30 percentage points on average. The five paired gains were 50,
   0, 0, 50 and 50 points. The approximate 95% interval (−4 to 64 points)
   includes gains below our 10-point target. We would collect more
   independent pairs and measure listening energy before switching.
   Moving vehicles would require a separate study.

The reader can see the effect, the decision and what could change it.
Give the same care to the evidence behind the receiver model.

.. figure:: evidence-pipeline.svg
   :width: 100%
   :align: center
   :alt: Top panel lists five evidence tiers from Synthetic to Field-validated. Bottom panel contrasts leaky random packet splits against session-grouped holdouts.

   Qualify each claim according to its evidence tier (top), and hold out entire
   recording sessions—not random subsets of packets—when validating a fitted
   channel or modem model (bottom).

Separate calibration from validation
------------------------------------

Suppose you record three sea trials to fit a packet error rate (PER)
table. In the first trial the sea is calm. In the second the receiver
moves. In the third a passing ship raises the noise level. A random
split of packets gives the fitted model examples of all three
conditions. A good score may tell you little about a new day at sea.

Use the first two sessions to fit and select a model, then evaluate
the frozen choice on the third. This tests transfer to one particular
unseen session. To judge performance across many sea states, collect
more independent sessions.

* Compare every candidate on the exact same held-out sessions, keeping the
  previous model as a control.
* Report residuals stratified by range, packet size, and signal quality—and
  flag any regime with too few observations.
* Apply the :doc:`five evidence categories </doc/project/rule/scientific-modelling>`
  to each sub-claim individually. Record unsupported parameter regions in your
  qualification note even when the simulator accepts them without error.

Package the reproducibility artifact
------------------------------------

Another investigator should be able to rerun your reduction from raw files
without guessing hidden state. Preserve four items together:

1. **Execution provenance:** Exact command line, INET and ARDORA revisions,
   local patches, both library digests, optional features, Python/SciPy
   versions, simulation horizon, warm-up, event window, and seed mapping.
2. **Inputs and conventions:** Conversion scripts, units, coordinate frames,
   missing-data policy, and usage rights. Use the manifest commands in
   ``tests/maritime/research.md`` to catch accidental file drift.
3. **Metric definitions:** Eligibility rule, numerator, denominator, and
   weighting. Keep per-packet averages separate from equally weighted per-run
   means. Include zero-delivery runs in delivery fractions while reporting
   their absent delay samples separately.
4. **Raw data and verification:** Raw scalar/vector outputs, exclusions, failed
   commands, and the script that generates every table and plot. Spot-check at
   least one published table row directly from the raw ``.sca`` or ``.vec``
   file.

Design figures that clarify uncertainty
---------------------------------------

* Label every axis with explicit physical units and state the population,
  time window, sample count, and interval method in the caption.
* Plot **paired differences** whenever pairing drives the analysis (as in
  :doc:`comparisons`), and keep identical axis limits across comparable panels.
* For a sensitivity grid, display every tested level and explicitly label
  missing or cutoff cells (as in :doc:`validation`).
* Drive figures and tables from the exact same reduced dataset. Any update to a
  published expectation follows the
  :doc:`reference review process </doc/project/guide/change-a-baseline>`.

If your study motivates a new protocol or model change in C++ and NED,
continue with the :doc:`Developer’s guide <../developers-guide/ch-maritime>`
and :doc:`Contributor’s guide <../contributors-guide/index>`.

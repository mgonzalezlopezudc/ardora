Reporting a reproducible experiment
===================================

.. image:: ../chapter-art/photorealistic/what-the-interval-allows.svg
   :alt: The approximate 95% interval runs from minus 4 to 64 percentage points, including the 10-point target. The five-pair mean is 30.

A reader deciding whether to change the fleet's access protocol
needs the size of the gain, its uncertainty and the conditions
that produced it. This chapter uses the :doc:`paired experiment
<comparisons>` to write a result, distinguish calibration from
validation and assemble the files needed to check the claim.

What can the five pairs establish?
-----------------------------------

One way to report the comparison is to put the decision next to
the numbers.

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

   Locate the evidence for the receiver in the upper panel.
   In the lower panel, follow packets from the same recording
   session. A random split can put the same sea conditions on
   both sides of the comparison.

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

Reproducing the ARDORA result
------------------------------

Can someone reproduce the first pair’s 50-point gain? Both runs offered 40
packets. One delivered 40 and the other 20. The difference is 20 packets out
of 40, or 50 percentage points. Include enough information to recover both
counts and the common denominator.

1. **The commands and builds.** Give the INET and ARDORA revisions,
   local patches, both library digests, optional features, Python and
   SciPy versions, simulation horizon, warm-up, event window and seed
   mapping.
2. **The inputs.** Include conversion scripts, units, coordinate frames,
   missing-data rules and usage rights. The manifest commands in
   ``tests/maritime/research.md`` help detect changed files.
3. **The calculation.** State which records qualify, what you count and
   how you weight runs. A run with zero deliveries contributes zero
   to its delivery fraction. It has no delivery delays to average.
4. **The evidence.** Keep raw scalar and vector files, failed commands,
   exclusions and the scripts behind every plot and table. Recompute
   one row directly from the ``.sca`` or ``.vec`` file.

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

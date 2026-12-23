Report a reproducible result
============================

A trustworthy simulation claim pairs three items in the same paragraph: the
**decision**, the **measured effect with uncertainty**, and the **strongest
limitation**. For the :doc:`paired example <comparisons>`, report all five
seed-level differences and the 95% interval alongside the 30-point mean—and
state explicitly that generalizing to a moving fleet requires new geometries
and traffic distributions.

**How this guide is organized.** First, separate model calibration from
session-grouped holdout validation and classify claims across the five evidence
tiers. Next, assemble the four-part reproducibility package, and finish with a
checklist for uncertainty-aware plots.

.. figure:: evidence-pipeline.svg
   :width: 100%
   :align: center
   :alt: Top panel lists five evidence tiers from Synthetic to Field-validated. Bottom panel contrasts leaky random packet splits against session-grouped holdouts.

   Qualify each claim according to its evidence tier (top), and hold out entire
   recording sessions—not random subsets of packets—when validating a fitted
   channel or modem model (bottom).

Separate calibration from validation
------------------------------------

Suppose you record three sea-trial sessions and randomly assign 80% of packets
to fit a PER table and 20% to test it. Your test score will look impressively
low—not because the model generalizes, but because packets from the same
session share weather, geometry, and multipath.

Instead, **group packets by recording session** and hold out entire sessions
before fitting or selecting any model:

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

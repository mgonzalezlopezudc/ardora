Report a reproducible result
============================

State the decision, the measured effect and the strongest limitation
together. For the :doc:`paired example <comparisons>`, report the five
seed-level differences and the interval alongside the mean. A claim
about a moving fleet would need new geometries and traffic distributions.

Prepare the evidence
--------------------

#. Save the exact command, revisions, local changes, both library digests,
   optional features and package versions. Record the simulation horizon,
   warm-up, event window and seed mapping.
#. Preserve inputs and conversion scripts. Record units, reference frames,
   missing-data policy and usage rights. The manifest commands in
   ``tests/maritime/research.md`` help detect changed files.
#. Define eligibility, numerator, denominator and weighting. Separate
   per-packet estimates from equally weighted per-run estimates. Include
   zero-delivery runs in the delivery fraction and report their absent
   delay samples separately.
#. Keep raw results, exclusions, failed commands and a script that
   reproduces each reported table. Check at least one row independently
   from the original scalar or vector.

Separate calibration from validation
-------------------------------------

When fitting a modem table, group packets from the same recording
session together. Hold out entire sessions before fitting or choosing
a model. Compare candidates on identical held-out outcomes and preserve
the previous model as a control. Report residuals by range, packet size
and signal quality, including conditions with too few observations.

The :doc:`evidence categories </doc/project/rule/scientific-modelling>`
apply to individual claims. Record unsupported conditions in the
qualification record even if the simulator accepts those parameters.

Prepare a figure
----------------

Label axes with units and identify the population, time window, sample
count and interval method in the caption. Show paired differences when
pairing drives the analysis. Keep the same axis limits between comparable
panels. For a sensitivity grid, show every level and label missing cells.
Use the same reduced data for figures and tables. A change to a published
expectation follows the :doc:`reference review </doc/project/guide/change-a-baseline>`.

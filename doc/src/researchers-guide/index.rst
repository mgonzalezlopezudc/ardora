Researcher’s guide
==================

How much does listening before transmission actually improve underwater
delivery? In a four-sensor experiment, carrier sensing raised mean delivery by
**30 percentage points**—yet two of the five paired runs showed zero
improvement at all. Reporting only the mean would make a noisy result look
decisive.

This guide shows how to design, qualify, and report simulation studies in
ARDORA so another researcher can judge both the effect size and its limits.

.. figure:: study-lifecycle.svg
   :width: 100%
   :align: center
   :alt: Three-stage workflow diagram: 1. Compare Protocols on matched paired workloads, 2. Qualify the Model against six reference checks, 3. Report and Package reproducible artifacts.

   The three stages of a defensible ARDORA simulation study—moving from
   matched paired protocol comparisons through receiver/PHY qualification to a
   reproducible evidence package.

.. list-table:: Three stages of a defensible study
   :header-rows: 1
   :widths: 26 42 32

   * - Stage
     - Core question
     - Guide page
   * - **1. Compare**
     - Does protocol B beat protocol A on matched workloads, and how wide is the uncertainty interval?
     - :doc:`comparisons`
   * - **2. Qualify**
     - Do the receiver's error rates, power budgets, and travel times match independent references?
     - :doc:`validation`
   * - **3. Report**
     - What evidence tier supports each claim, and what inputs must travel with the paper?
     - :doc:`reporting`

**Prerequisites.** Follow :doc:`/install` and keep the same release builds of
INET and ARDORA throughout a campaign. Run the commands in this guide from the
ARDORA root with OMNeT++, INET, and ARDORA loaded. The paired analysis also
requires SciPy—record its version alongside your results.

.. toctree::
   :maxdepth: 1

   comparisons
   validation
   reporting

For a missing observation at shore, trace the
:doc:`gateway experiment </doc/project/guide/experiments>`.
When a study leads to a model change, follow the
:doc:`Contributor’s guide <../contributors-guide/index>`.

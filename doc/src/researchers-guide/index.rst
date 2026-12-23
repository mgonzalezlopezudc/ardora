Researcher’s guide
==================

Would you spend battery power listening before each transmission?
In a four-sensor experiment, carrier sensing improved delivery by
**30 percentage points** on average. Three pairs of runs gained
50 points each. Two gained nothing. Which result should you expect
when you deploy another sensor?

Start with the :doc:`time it takes to hear a neighbour
<../users-guide/ch-underwater>`. Then work through the study below.
Keep two questions separate. How much does the answer vary when
you repeat the simulation? How well does the simulated channel
represent the water where the sensors will operate?

.. figure:: study-lifecycle.svg
   :width: 100%
   :align: center
   :alt: Three-stage workflow diagram: 1. Compare Protocols on matched paired workloads, 2. Qualify the Model against six reference checks, 3. Report and Package reproducible artifacts.

   Follow one claim across the figure. A gain in delivery depends
   on who transmits when, which overlapping packets the receiver
   can decode and whether another researcher can replay those events.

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

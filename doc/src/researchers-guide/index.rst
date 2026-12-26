Researcher’s guide
==================

.. image:: ../chapter-art/photorealistic/the-cost-of-listening.svg
   :alt: Four sensors send to a single receiver. Does the gain from listening justify the energy spent?

Would you spend battery power listening before each transmission?
In an ARDORA experiment with four sensors, carrier sensing improved
delivery by **30 percentage points** on average. Is that enough
evidence to change the fleet?

Each pair uses the same four sensors and the same times at which readings
become ready. Only the access rule changes. We will measure the gain for each
pair, estimate the uncertainty across pairs and check the receiver against
independent references. Then we will write a result another researcher can
reproduce.

Why the starting times matter
------------------------------

If two sensors start together, neither can hear the other in time.
A later start can give one sensor a chance to defer. In five
comparisons, three pairs gained 50 points each and two gained
nothing. To see the mechanism, move the start of one burst in
:doc:`../users-guide/sharing`. Then compare how the
:doc:`access protocols <../users-guide/ch-underwater>` react to a
busy channel. Keep the application start times fixed when switching
protocols within a pair.

.. figure:: study-lifecycle.svg
   :width: 100%
   :align: center
   :alt: Three-stage workflow diagram: 1. Compare Protocols on matched paired workloads, 2. Qualify the Model against six reference checks, 3. Report and Package reproducible artifacts.

   Follow one claim across the figure. A gain in delivery depends
   on who transmits when, which overlapping packets the receiver
   can decode and whether another researcher can replay those events.

From a comparison to a claim
----------------------------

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

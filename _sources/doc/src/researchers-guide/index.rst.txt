Researcher’s guide
==================

.. image:: ../chapter-art/photorealistic/the-cost-of-listening.svg
   :alt: Four sensors send to a single receiver. Does the gain from listening justify the energy spent?

In five comparisons, listening before sending improved delivery by **30
percentage points** on average. Look for the run that gained 30 points.
There isn’t one.

Four sensors sent the same readings at the same times within each pair.
Switching interfaces changes both access and frame length. At
10 kbit/s the two-byte difference accounts for 1.6 ms of airtime.
See :doc:`the experimental controls <../users-guide/controlled-experiments>`.
Before spending battery power on listening,
find out why a change that helped so much on one schedule did nothing on
another.

Why the starting times matter
------------------------------

If two sensors start together, neither can hear the other in time.
A later start can give one sensor a chance to defer. In five
comparisons, three pairs gained 50 points each and two gained
nothing. To see the mechanism, move the start of one burst in
:doc:`../users-guide/sharing`. Then compare how the
:doc:`access protocols <../users-guide/carrier-sensing>` react to a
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
requires SciPy. Record its version alongside your results.

.. toctree::
   :maxdepth: 1

   comparisons
   validation
   reporting
   warning-paths

For a missing observation at shore, trace the
:doc:`gateway experiment </doc/project/guide/experiments>`.
When a study leads to a model change, follow the
:doc:`Contributor’s guide <../contributors-guide/index>`.

Apply these methods to the :doc:`fleet study <../systems/58>` or the
:doc:`two-sender experiment <../development/70>`.

Two vehicles, one preferred task
================================

Two autonomous underwater vehicles (AUVs) choose the same survey site. You
could send the closer vehicle there and leave the other one the second job.
What if that puts the second vehicle a long way from its first stop?

There are only two ways to divide two tasks between two vehicles.
Add the lengths for each assignment. Now consider what happens
if just one vehicle receives its peer's costs. In ARDORA each
vehicle has to reach its own decision before the deadline.

.. figure:: pair-scenario.svg
   :width: 100%
   :alt: Two vehicles can take straight or swapped routes to two tasks.

   Two vehicles can take straight or swapped routes to two tasks. Schematic, not to scale.

What each vehicle learns from a bid
-----------------------------------

The vehicles start 2 m apart at a depth of 10 m. Each
:ned:`CooperativeTaskApp` computes the distance to both tasks and sends the
pair as a 21-byte bid. One sends at 1 s and the other at 1.4 s. Only bids that
arrive before 2 s count.

With both bids, a vehicle can add the distances for each possible pairing. The
shorter total wins. A tie gives task 0 to vehicle 0 in the ranking. Each
vehicle gives :ned:`CooperativeWaypointMobility` its own destination. A
vehicle that missed the other bid waits, even if its peer is already moving.

Travel distance and agreement after packet loss
-----------------------------------------------

.. figure:: task-allocation-comparison.svg
   :width: 100%
   :alt: Vehicles assigned in the first round, TaskMatched 2, TaskLoss 1, TaskCollision 0.

   One deterministic scenario per configuration. Each bar shows run 0.

The selected routes total 22.806 m versus 24.340 m for the swapped assignment. With
one-way loss, one vehicle takes task 0 while the other waits. Both can act in the
next round. With colliding broadcasts neither can decide.

Matching minimizes the sum of straight-line distances. It does not check whether the
routes cross or whether both peers learned the same outcome.

Run one configuration
---------------------

Follow the :ref:`maritime setup instructions <maritime-study-setup>`.
From the ARDORA root, run ``TaskMatched`` once (run 0).
The subshell prints the results directory and leaves you at the root.

.. code-block:: bash

   (
       cd showcases/maritimecooperation || exit 1
       results=$(mktemp -d) || exit 1
       echo "$results"
       ardora --release -u Cmdenv -f omnetpp.ini -c TaskMatched \
           -r 0 --result-dir="$results"
   )

Reproduce the comparison
------------------------

Compare ``TaskMatched``, ``TaskLoss`` and ``TaskCollision``. Each tuple
in the log gives one vehicle's decisions over successive rounds. Count
nonnegative first entries across the two vehicles. Task 0 counts as an
assignment. The same checker also runs the crossing controls.

Run the :ref:`complete cooperation suite <maritime-study-results>`
once. To repeat just this analysis on its 15 saved runs, use the same
shell at the ARDORA root.

.. code-block:: bash

   python3 showcases/maritimecooperation/check_cooperation.py \
       "$campaign/results/cooperation/omnetpp"

The measurements are also in ``$campaign/results/cooperation/checker.log``.
Inspect the :download:`omnetpp.ini <../omnetpp.ini>` configuration and
:download:`check_cooperation.py <../check_cooperation.py>` in
``showcases/maritimecooperation``. The
:download:`experiment notes <../TASKS.md>` give the full set of cases.
See the :download:`diagnostic plots <task-allocation.png>` for additional measurements.

Continue with :doc:`avoidance`.

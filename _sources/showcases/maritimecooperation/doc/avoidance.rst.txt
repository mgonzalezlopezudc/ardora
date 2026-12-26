When should a crossing vehicle yield?
=====================================

At the closest sample, the two vehicles at the crossing are just 0.283 m
apart. Let one yield and the smallest sampled gap grows to 4.201 m. The
last vehicle arrives six seconds later.

Find the timer that sets the length of the stop. When it runs out, what
does the waiting vehicle need to hear before it moves again? Repeat the
crossing without that report.

.. figure:: cross-scenario.svg
   :width: 100%
   :alt: An eastbound vehicle crosses the path of a northbound peer.

   An eastbound vehicle crosses the path of a northbound peer. Schematic, not to scale.

From a position report to a stop
--------------------------------

One vehicle heads east and the other north, both at the same depth and at 1
m/s. Each :ned:`CooperativeAvoidanceApp` sends a 56-byte position and velocity
report once a second over the acoustic link.

The vehicle that should yield uses a recent report to predict the smallest
separation over the next 8 s. If it expects a gap below 2 m and can stop
safely, it asks :ned:`CooperativeWaypointMobility` to hold for at least 6 s.
Compare the minimum separation first, then the extra time the stop costs. The
smallest sampled gap can miss a closer pass between samples.

Closest approach and arrival time
---------------------------------

.. figure:: avoidance-comparison.svg
   :width: 100%
   :alt: Minimum sampled separation (m), AvoidanceDisabled 0.283, AvoidanceYield 4.201, AvoidanceStale 0.283, AvoidanceResumeAfterLoss 4.201.

   One deterministic scenario per configuration. Each bar shows run 0.

Rejecting reports older than 100 ms leaves the vehicle unable to act in time. With
fresh reports the last arrival shifts from 10.9 to 16.9 s. Losing the report needed
to resume delays arrival further to 19.9 s.

The probe samples every 50 ms. A sampled minimum can miss a closer pass between
observations. The model also permits immediate stopping.

Run one configuration
---------------------

Follow the :ref:`maritime setup instructions <maritime-study-setup>`.
From the ARDORA root, run ``AvoidanceYield`` once (run 0).
The subshell prints the results directory and leaves you at the root.

.. code-block:: bash

   (
       cd showcases/maritimecooperation || exit 1
       results=$(mktemp -d) || exit 1
       echo "$results"
       ardora --release -u Cmdenv -f omnetpp.ini -c AvoidanceYield \
           -r 0 --result-dir="$results"
   )

Reproduce the comparison
------------------------

Compare ``AvoidanceDisabled`` with ``AvoidanceYield``. The reported
minimum uses true vehicle separation sampled every 50 ms. Check the last
``waypointReached`` time separately to see the cost of waiting. The same
checker also runs the task allocation controls.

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
:download:`experiment notes <../NAVIGATION.md>` give the full set of cases.
See the :download:`diagnostic plots <avoidance.png>` for additional measurements.

Continue with :doc:`observations`.

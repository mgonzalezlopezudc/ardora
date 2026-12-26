Following a leader and confirming a berth
=========================================

A follower misses a position report and keeps moving. Lose a single
confirmation at a charging berth and a vehicle can sit there drawing down
its battery. Why keep going in one case and wait in the other?

A follower can project the last velocity it heard. At the dock even a
perfect position fix can’t tell the vehicle whether it has permission to
charge. Measure the cost of each missing message in metres for the follower
and joules for the waiting vehicle.

.. figure:: triangle-scenario.svg
   :width: 100%
   :alt: Two followers occupy slots behind a moving leader.

   The diagram shows the formation experiment. Schematic, not to scale.

Defining a place in the formation
---------------------------------

Two followers aim for positions 4 m behind the leader and 3 m to either side.
Each :ned:`CooperativeObservationApp` uses reports from the leader to update a
target for :ned:`CooperativeWaypointMobility`. Here a *slot* means a place in
the formation. Measure the follower’s distance from where it belongs relative
to the **actual** leader.

A dock poses a different problem. :ned:`CooperativeDockApp` controls a berth,
a place for one vehicle. :ned:`CooperativeDockingVehicleApp` needs a message
confirming permission to charge. Even an exact prediction of the dock’s
position cannot supply that permission.

Predicting motion and waiting for permission
--------------------------------------------

.. figure:: formation-docking-comparison.svg
   :width: 100%
   :alt: Root mean square slot error (m), FormationTriangle 1.368, FormationHoldLast 1.981, FormationBlackout 3.608, FormationStale 13.957.

   One deterministic scenario per configuration. Each bar shows run 0.

Using velocity improved on holding the last reported position. A blackout makes the
estimate less useful. Rejecting stale reports throughout gave the largest error of
these four cases.

In the separate Docking run a station grants a time-limited reservation, then
confirms arrival. Charging at 3 W for 5 s increases stored energy from 25 to 40 J.
DockingLostConfirmation ends at 25 J. A reservation alone cannot start charging. The
model abstracts mechanical capture and alignment.

Run one configuration
---------------------

Follow the :ref:`maritime setup instructions <maritime-study-setup>`.
From the ARDORA root, run ``FormationTriangle`` once (run 0).
The subshell prints the results directory and leaves you at the root.

.. code-block:: bash

   (
       cd showcases/maritimecooperation || exit 1
       results=$(mktemp -d) || exit 1
       echo "$results"
       ardora --release -u Cmdenv -f formation-docking.ini -c FormationTriangle \
           -r 0 --result-dir="$results"
   )

Reproduce the comparison
------------------------

Compare ``FormationHoldLast`` with ``FormationTriangle``. Pool squared
slot distances over both followers and all 50 ms samples before taking
the square root. For the charging comparison use ``Docking`` and
``DockingLostConfirmation``.

Run the :ref:`complete cooperation suite <maritime-study-results>`
once. To repeat just this analysis on its 14 saved runs, use the same
shell at the ARDORA root.

.. code-block:: bash

   python3 showcases/maritimecooperation/check_formation_docking.py \
       "$campaign/results/formation-docking/formation-docking"

The measurements are also in ``$campaign/results/formation-docking/checker.log``.
Inspect the :download:`formation-docking.ini <../formation-docking.ini>` configuration and
:download:`check_formation_docking.py <../check_formation_docking.py>` in
``showcases/maritimecooperation``. The
:download:`experiment notes <../FORMATION-DOCKING.md>` give the full set of cases.
See the :download:`diagnostic plots <formation-docking.png>` for additional measurements.

Continue with :doc:`energy-shared-dock`.

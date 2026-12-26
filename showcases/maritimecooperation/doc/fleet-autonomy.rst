Fleet allocation and leader recovery
====================================

At 3 s all three vehicles have sent bids. Nobody takes a job. By 18 s each
has picked a different one. What did they learn between those two
decisions?

In the recovery run, list the bids each vehicle could read at each
deadline. It knows its own costs and needs the other two bids to
reconstruct the fleet’s costs. Check the task identifiers before counting
three commitments as a successful assignment.

.. figure:: fleet-scenario.svg
   :width: 100%
   :alt: Three vehicles exchange bids over pairwise acoustic links.

   Three vehicles exchange bids over pairwise acoustic links. Schematic, not to scale.

How the vehicles rebuild the assignment
---------------------------------------

Each :ned:`CooperativeFleetTaskApp` sends a 29-byte bid listing the cost of
reaching each of three tasks. One broadcast can fill a row in two neighbours’
tables. All three vehicles need all three rows for everyone to decide. That
takes six successful receptions for three transmissions.

Each vehicle with a complete table first finds the assignments that cover the
most feasible tasks. It rounds each travel distance to millimetres and chooses
the assignment with the smallest total. It then tells
:ned:`CooperativeWaypointMobility` only where **its own vehicle** should go.
An incomplete table leaves that vehicle waiting.

.. figure:: bids-at-three-seconds.svg
   :width: 100%
   :alt: At 3 s only vehicle 0 has all three bids. Both other vehicles lack bid 0.

   Read across one vehicle’s row in ``FleetTaskAsymmetricLoss``, run 0. Noise
   spoils the first broadcast. Vehicle 0 already knows its own costs and can
   still use the other two broadcasts.

Commitments after a lost round
------------------------------

.. figure:: fleet-autonomy-comparison.svg
   :width: 100%
   :alt: Vehicles committed at 3 s, FleetTaskNominal 3, FleetTaskAsymmetricLoss 1, FleetTaskCollision 0, FleetTaskRecovery 0.

   One deterministic scenario per configuration. Each bar shows run 0.

Under asymmetric loss one vehicle can decide while the other two wait. In the
recovery case the second round delivers all six peer rows. No central coordinator
needs to redistribute the tasks.

Leader election is a separate experiment in fleet-formation.ini. In
FleetFormationRejoin a strict majority of the three-member roster requires two votes.
Leader 0 fails at 15 s. Rank 1 leads at 29 s. Rank 0 restarts at 35 s and leads again
at 49 s. These synchronized rounds do not establish agreement under arbitrary
partitions.

Run one configuration
---------------------

Follow the :ref:`maritime setup instructions <maritime-study-setup>`.
From the ARDORA root, run ``FleetTaskRecovery`` once (run 0).
The subshell prints the results directory and leaves you at the root.

.. code-block:: bash

   (
       cd showcases/maritimecooperation || exit 1
       results=$(mktemp -d) || exit 1
       echo "$results"
       ardora --release -u Cmdenv -f fleet-tasks.ini -c FleetTaskRecovery \
           -r 0 --result-dir="$results"
   )

In this run, :ned:`AcousticBackgroundNoise` uses a time-dependent noise
scale. Cmdenv reports the inherited fixed ``backgroundNoise.power``
setting as unused.

Reproduce the comparison
------------------------

Compare ``FleetTaskNominal`` with ``FleetTaskRecovery``. The first
number in each round's tuple counts vehicles selecting a task. Read
rounds one and two at 3 and 18 s. The checker also needs the six
formation runs alongside the ten task runs.

Run the :ref:`complete cooperation suite <maritime-study-results>`
once. To repeat just this analysis on its 16 saved runs, use the same
shell at the ARDORA root.

.. code-block:: bash

   python3 showcases/maritimecooperation/check_fleet.py \
       "$campaign/results/fleet/fleet-tasks" \
       "$campaign/results/fleet/fleet-formation"

The measurements are also in ``$campaign/results/fleet/checker.log``.
Inspect the :download:`fleet-tasks.ini <../fleet-tasks.ini>` and
:download:`fleet-formation.ini <../fleet-formation.ini>` configurations and
:download:`check_fleet.py <../check_fleet.py>` in
``showcases/maritimecooperation``. The
:download:`experiment notes <../FLEET-AUTONOMY.md>` give the full set of cases.
See the :download:`diagnostic plots <fleet-autonomy.png>` for additional measurements.

Continue with :doc:`../../maritime/fleet`.

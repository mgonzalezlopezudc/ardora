Deciding when a waypoint is reached
===================================

A survey vehicle estimates that it is 0.6 m from a waypoint.
The sampling radius is 1.1 m. Is it close enough to declare
arrival if its position uncertainty is 0.4 m?

Compare two ARDORA controllers on the same route. One uses
estimated distance alone. The other reserves part of the radius
for uncertainty. Check the actual position at every declared
arrival. The first controller was outside the radius seven times
in twelve arrivals. The second avoided those errors in the
nominal runs at the cost of a later finish.

.. figure:: route-scenario.svg
   :width: 100%
   :alt: The vehicle compares its estimated distance with a 1.1 m acceptance radius.

   The vehicle compares its estimated distance with a 1.1 m acceptance radius. Schematic, not to scale.

Applying the 1.1 m acceptance rule
----------------------------------

A waypoint is a target position on the survey route. Every 0.25 s
:ned:`UnderwaterWaypointController` reads the position and uncertainty from
:ned:`UnderwaterPositionFusion`. It can ask :ned:`CooperativeWaypointMobility`
to move up to 1 m, pause when uncertainty is high, or declare arrival.

The guarded controller allows 1.5 times the uncertainty for possible error.
With 0.4 m uncertainty, that uses 0.6 m of the 1.1 m radius. The vehicle must
be within **0.5 m** of the target by its own estimate. At 0.6 m the simpler
controller would declare arrival and the guarded one would wait. Check the
actual position at each declaration before comparing survey times.

.. figure:: acceptance-margin.svg
   :width: 100%
   :alt: An estimate 0.6 m from the target lies inside the full 1.1 m radius but outside the guarded 0.5 m limit.

   Distance increases to the right. With 0.4 m uncertainty, reserving 1.5 times
   that value leaves the green interval for accepting the waypoint.

Arrival error and survey duration
---------------------------------

.. figure:: waypoint-navigation-comparison.svg
   :width: 100%
   :alt: Mean time to complete four waypoints (s), Naive 16.75, Guarded 27.08, GuardedAdaptive 29.83, GuardedOutage 35.00.

   Three runs per configuration, using seeds 0, 1 and 2. Values are means of the per-run results.

The checker uses true position at acceptance. The guarded outage runs also had zero
misses. Combining the guard with adaptive ranging left one miss in twelve. With no
ranges the guarded vehicle accepted no waypoint within 60 s, so it has no completion
time to plot.

The guard is a decision rule with a tunable margin. It gives no guaranteed
probability of arrival, and commanded steps omit vehicle dynamics.

Run one configuration
---------------------

Follow the :ref:`maritime setup instructions <maritime-study-setup>`.
From the ARDORA root, run ``Guarded`` for seeds 0, 1 and 2.
The subshell prints the results directory and leaves you at the root.

.. code-block:: bash

   (
       cd showcases/underwaterranging || exit 1
       results=$(mktemp -d) || exit 1
       echo "$results"
       ardora --release -u Cmdenv -f waypoint-navigation.ini -c Guarded \
           -r 0..2 --result-dir="$results"
   )

Reproduce the comparison
------------------------

Compare ``Naive`` with ``Guarded``. ``missionTime`` is the simulation
time of the fourth acceptance. Count ``outsideTolerance`` whenever the
true distance at acceptance exceeds 1.1 m. Sum the three runs to count
misses across twelve arrivals. Compare ``NaiveOutage`` with
``GuardedOutage`` for the interrupted route.

Run the :ref:`complete navigation suite <maritime-study-results>`
once. To repeat just this analysis on its 36 saved runs, use the same
shell at the ARDORA root.

.. code-block:: bash

   python3 showcases/underwaterranging/check_waypoint_navigation.py \
       "$campaign/results/waypoint-navigation/waypoint-navigation"

The measurements are also in ``$campaign/results/waypoint-navigation/checker.log``.
Inspect the :download:`waypoint-navigation.ini <../waypoint-navigation.ini>` configuration and
:download:`check_waypoint_navigation.py <../check_waypoint_navigation.py>` in
``showcases/underwaterranging``. The
:download:`experiment notes <../WAYPOINT-NAVIGATION.md>` give the full set of cases.
See the :download:`diagnostic plots <figures/waypoint-navigation-results.svg>` for additional measurements.

Continue with :doc:`anchor-selection`.

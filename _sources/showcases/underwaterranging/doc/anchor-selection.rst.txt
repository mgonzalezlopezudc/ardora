Which anchor should answer next?
================================

A vehicle knows its depth well but may have drifted east.
Should it call the closest beacon? A range changes most when
the vehicle moves along the line to the beacon. An anchor
directly overhead can reveal little about that eastward error.

Use the :ref:`two-anchor example <ug:underwater:guidance>` to
predict a choice, then compare the same controller with a
round-robin schedule over a complete survey in ARDORA.

At 63 requests, choosing by predicted information gain reduced root
mean square position error (RMSE). At 16 requests the ranking
reversed. Compare each pair below before choosing a policy.

.. figure:: survey-scenario.svg
   :width: 100%
   :alt: The vehicle ranges to three shallow anchors and a deeper fourth anchor.

   Trace a line from the vehicle to each anchor. Which line has
   the strongest vertical component? The drawing is schematic.
   The uneven layout changes the spacing between anchors.

How a predicted measurement changes uncertainty
-----------------------------------------------

An **anchor** is a beacon whose position the vehicle knows.
:ned:`UnderwaterPositionFusion` estimates how uncertain the position is in
each direction. For each candidate, the controller predicts how much a new
distance measurement would reduce the sum of those variances. It accounts for
the possibility that the instrument consistently overestimates or
underestimates distance.

:ned:`SyntheticRangingEndpoint` requests a reply from one anchor at a time.
The largest predicted reduction normally wins. An anchor that has waited 12 s
for a revisit takes priority. The sparse schedule adds 2 s between
measurements. Compare the position errors at the same request budget before
attributing an improvement to the choice of anchor.

The schematic shows the baseline.
In the uneven layout, three anchors cluster within 4 m of one another.

Why the request budget matters
------------------------------

.. figure:: anchor-selection-comparison.svg
   :width: 100%
   :alt: Mean position RMSE (m), Rotation · fast 0.475, Information · fast 0.435, Rotation · sparse 0.727, Information · sparse 0.780, Rotation · uneven 0.848, Information · uneven 0.685.

   Read each pair from rotation to information gain. For the uneven
   layout, mean error falls by 0.163 m. With sparse requests it rises
   by 0.053 m. Each bar averages the RMSE of three runs with seeds
   0, 1 and 2.

Compare RoundRobin and Information within each pair. A large predicted benefit can
keep drawing requests to an unreachable anchor. In the single-anchor outage,
deferring a failed anchor for 5 s reduced failures from 18 to 3 and RMSE from 0.521
to 0.464 m.

The score estimates the value of one successful observation. It cannot anticipate
future motion, packet loss or the best sequence over the whole mission.

Run one configuration
---------------------

Follow the :ref:`maritime setup instructions <maritime-study-setup>`.
From the ARDORA root, run ``Information`` for seeds 0, 1 and 2.
The subshell prints the results directory and leaves you at the root.

.. code-block:: bash

   (
       cd showcases/underwaterranging || exit 1
       results=$(mktemp -d) || exit 1
       echo "$results"
       ardora --release -u Cmdenv -f anchor-selection.ini -c Information \
           -r 0..2 --result-dir="$results"
   )

Reproduce the comparison
------------------------

Read the pairs as ``RoundRobin`` versus ``Information``, then append
``Sparse`` or ``UnevenGeometry`` to both names. Each bar averages the
three per-run 3D position RMSEs. The failure comparison uses
``InformationSingleOutage`` and ``InformationDeferredSingleOutage``.
The latter permits more attempts within the same 40 s (63 versus 61).

Run the :ref:`complete navigation suite <maritime-study-results>`
once. To repeat just this analysis on its 63 saved runs, use the same
shell at the ARDORA root.

.. code-block:: bash

   python3 showcases/underwaterranging/check_anchor_selection.py \
       "$campaign/results/anchor-selection/anchor-selection"

The measurements are also in ``$campaign/results/anchor-selection/checker.log``.
Inspect the :download:`anchor-selection.ini <../anchor-selection.ini>` configuration and
:download:`check_anchor_selection.py <../check_anchor_selection.py>` in
``showcases/underwaterranging``. The
:download:`experiment notes <../ANCHOR-SELECTION.md>` give the full set of cases.
See the :download:`diagnostic plots <figures/anchor-selection-results.svg>` for additional measurements.

Continue with :doc:`../../maritimecooperation/doc/task-allocation`.

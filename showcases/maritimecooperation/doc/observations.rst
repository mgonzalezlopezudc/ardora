From acoustic observations to target tracking
=============================================

A tracker receives a position while its target is moving. Should
it aim for the reported point or project the target's motion?
The answer depends on the age of the report and how well the
last velocity describes the next part of the track.

Start with a stationary receiver to separate transmission time
from range. Then follow a moving target. In that experiment
projecting the position from successive reports reduces the mean
separation from 2.076 to 1.159 m. Check how long the prediction
remains useful when reports go missing.

.. figure:: track-scenario.svg
   :width: 100%
   :alt: A tracker projects the target beyond its reported position.

   The diagram shows the moving-target experiment. Schematic, not to scale.

From a beacon timestamp to a position fix
-----------------------------------------

A beacon is a transmitter at a known position. Here the beacon and receiver
clocks agree. :ned:`CooperativeObservationApp` can therefore subtract the time
a report left the beacon from the time the complete report arrived.

The 32-byte report itself takes 176 ms to transmit. Subtract that time
**before** multiplying by 1,500 m/s. Otherwise every inferred distance would
be 264 m too long. Four beacons give enough information in this geometry for
14 position estimates, the first at 1.894 s. With all four beacons in one
plane the estimator produced none.

Tracking a moving target through a gap
--------------------------------------

.. figure:: observations-comparison.svg
   :width: 100%
   :alt: Mean tracker–target separation (m), TrackingHoldLast 2.076, Tracking 1.159, TrackingLoss 3.235, TrackingStale 13.917.

   One deterministic scenario per configuration. Each bar shows run 0.

In a separate moving-target experiment, both tracking policies accepted ten reports.
Velocity prediction reduced root mean square position error at reception from 0.178 to 0.057 m. With loss
only seven reports arrived in time. The stale control accepted none.

Prediction assumes constant velocity between updates. The beacon study requires clock
synchronization and calibrated packet duration. It does not supply the tracker’s
local position.

Run one configuration
---------------------

Follow the :ref:`maritime setup instructions <maritime-study-setup>`.
From the ARDORA root, run ``Tracking`` once (run 0).
The subshell prints the results directory and leaves you at the root.

.. code-block:: bash

   (
       cd showcases/maritimecooperation || exit 1
       results=$(mktemp -d) || exit 1
       echo "$results"
       ardora --release -u Cmdenv -f observations.ini -c Tracking \
           -r 0 --result-dir="$results"
   )

Reproduce the comparison
------------------------

Compare ``TrackingHoldLast`` with ``Tracking``. The bars average true
separation at 50 ms intervals over 20 s. Report RMSE instead measures
target position error at accepted receptions. With no accepted reports
that metric is undefined. For beacon geometry compare ``Localization``
with ``LocalizationCoplanar``.

Run the :ref:`complete cooperation suite <maritime-study-results>`
once. To repeat just this analysis on its 9 saved runs, use the same
shell at the ARDORA root.

.. code-block:: bash

   python3 showcases/maritimecooperation/check_observations.py \
       "$campaign/results/observations/observations"

The measurements are also in ``$campaign/results/observations/checker.log``.
Inspect the :download:`observations.ini <../observations.ini>` configuration and
:download:`check_observations.py <../check_observations.py>` in
``showcases/maritimecooperation``. The
:download:`experiment notes <../OBSERVATIONS.md>` give the full set of cases.
See the :download:`diagnostic plots <observations.png>` for additional measurements.

Continue with :doc:`formation-docking`.

34. Autonomous survey missions
==============================

.. image:: ../chapter-art/users-guide/survey.webp
   :class: chapter-art
   :width: 100%
   :alt: A survey vehicle passes just beside a seabed sampling station, illuminating the sand with its lamps.

A controller declares a sampling site reached. The evaluator finds the
vehicle outside the requested radius. Which result counts? Record both.
The declaration explains the controller's action, while true distance
at that instant measures the simulated mission outcome.

.. _ug:underwater:guidance:

Navigate with uncertain position estimates
------------------------------------------

A vehicle needs a position estimate between acoustic replies, not only
when a complete set of ranges is available. The estimator must therefore
combine old information with new measurements and account for uncertainty
as the vehicle moves.

A range to one beacon tells you how far away it is. It says little
about which way to turn. A motion estimate predicts where the vehicle
should be now. **Sensor fusion** combines that prediction with new
measurements. The difference between the predicted and measured
range provides a correction along the line to the beacon.

Suppose you know your northing and depth quite well, but you could
be 10 m east of where you think you are. You have time for one more
range. Two anchors lie at your depth, both 100 m from your predicted
position. One lies due north and the other due east. Which would
tell you more about that possible error?

.. figure:: maritime/anchor-geometry.svg
   :width: 650px
   :alt: Two possible positions 10 m apart are 100 and 100.5 m from the north anchor, but 100 and 90 m from the east anchor.

   Look down from above. Slide the vehicle east from the open
   circle to the filled one. The line to the northern anchor
   swings through an angle. The line to the eastern anchor
   shortens by the full displacement.

* **North.** The new distance is :math:`\sqrt{100^2+10^2}` m, about
  100.5 m. A range error of a metre could easily hide the change.
  Moving 10 m west would give exactly the same distance.
* **East.** The new distance is 90 m. A 10 m change is easy to
  distinguish at the same precision. Moving west would increase
  the distance instead.

The two ranges illustrate sensitivity in one direction. They would
leave a full 3D position ambiguous. In the :doc:`anchor selection
experiment </showcases/underwaterranging/doc/anchor-selection>` the
vehicle has four anchors. Predicting which one can reduce uncertainty
most helps only if its reply arrives in time.

Between replies, **dead reckoning** advances the last fix by the
estimated motion. A persistent eastward velocity error of 0.1 m/s
adds 6 m of eastward error each minute without correction. Pressure
can help with depth. For nearly uniform density :math:`\rho`, water
pressure above surface pressure grows approximately as
:math:`\rho g d` with depth :math:`d` and gravitational acceleration
:math:`g`. A good pressure reading still leaves the horizontal drift
unobserved.

Choose the estimator by the decision it serves. For a relay that needs
a valid depth or position to forward a packet, use
:ned:`RuntimeRangePositionEstimator`. It combines observations from several
anchors into a fix that can expire. For a survey vehicle that must keep
moving between fixes, use :ned:`UnderwaterPositionFusion`. It updates a
position estimate from displacement, pressure-derived depth and individual
acoustic ranges. It also estimates velocity biases and a common range bias.

In ``showcases/underwaterranging``, compare two
policies on the same four-waypoint route. Use a release build with the
OMNeT++, INET and ARDORA environments loaded.

.. code-block:: bash

   results=$(mktemp -d)
   echo "$results"
   for cfg in RoundRobinWaypoint InformationWaypoint; do
       ardora --release -u Cmdenv -f anchor-selection.ini -c "$cfg" -r 0 \
           --result-dir="$results" || break
   done

Both configurations adapt the time between requests. The second also
uses the filter's predicted information gain to choose an anchor and
defers failed anchors. For a comparison that isolates selection with
fixed timing and no deferral, use ``RoundRobin`` and ``Information`` instead.

.. figure:: maritime/navigation-decisions.svg
   :width: 100%
   :alt: A vehicle 0.60 m from a waypoint with 0.40 m uncertainty can slow its ranging but still needs to move closer.

   An illustrative decision in ``InformationWaypoint``. The filter supplies
   position and uncertainty to the ranging endpoint and the controller.
   The controller computes the distance from that position to the waypoint.

The filter reports uncertainty in metres as the square root of the sum
of its three position variances. This describes the filter's confidence.
The actual position error requires a comparison with simulated truth.

1. **When to range.** At 0.40 m uncertainty the endpoint can leave a
   2 s gap after an exchange. At 0.85 m or above, or if feedback expires,
   it returns to fast acquisition. At or below 0.55 m it relaxes again.
   Between those thresholds it keeps its previous mode.
2. **Which anchor to ask.** The endpoint skips anchors in temporary
   backoff after a failure. With fresh scores it first considers untried
   or overdue anchors, then the range expected to reduce position variance
   most. With stale scores it uses round-robin order among eligible
   anchors. Inspect ``vehicle.endpoint.requestAnchor``
   in both runs. Only ``InformationWaypoint`` also records
   ``anchorSelectionReason`` in this pair.
3. **Whether to accept arrival.** Once the controller is free to
   move, it adds a margin to the estimated 3D distance. For 0.40 m
   of uncertainty, ``arrivalMargin`` is 1.5 × 0.40 = 0.60 m.
   At a distance of 0.60 m the sum is 1.20 m, outside the 1.10 m
   tolerance. At 0.45 m the sum is 1.05 m, inside tolerance.
   Compare ``estimatedDistance``, ``arrivalMargin`` and
   ``completedWaypoint``.

In ``waypoint-navigation.ini``, ``GuardedOutage`` disables the anchor
endpoints from 12 to 24 s. Motion and depth still update the estimate. The vehicle
holds if uncertainty reaches 0.85 m and resumes at or below 0.55 m.
In ``GuardedFeedbackLoss``, the fusion module itself stops from 12
to 20 s. The controller waits for a new estimate once its last one
is 0.75 s old. The simulated sensor errors are
synthetic. The margin gives no guaranteed arrival probability, and
bounded movement commands omit propulsion and steering dynamics.

Use the study plots to compare
:doc:`sensor fusion </showcases/underwaterranging/doc/fusion>`,
:doc:`request timing </showcases/underwaterranging/doc/adaptive-ranging>`,
:doc:`anchor choice </showcases/underwaterranging/doc/anchor-selection>`
and :doc:`waypoint accuracy </showcases/underwaterranging/doc/waypoint-navigation>`.
For a first check, look for waypoint 0 in ``vehicle.controller`` at
14.00 s in ``RoundRobinWaypoint`` and 12.75 s in ``InformationWaypoint``
in run 0. Earlier acceptance does not establish smaller position error.
Use ``-r 0..2`` to compare means across the three seeds.

Let a sampling event change vehicle motion and propulsion energy
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

Suppose the vehicle can leave as soon as it finishes taking a
sample. What is one second saved at the station worth? Compare
these runs from ``showcases/underwatermobility``.

.. code-block:: sh

   for c in Timeout EarlyCompletion; do
       ardora --release -u Cmdenv -f livepropulsion.ini -c "$c" -r 0
   done

At the sampling site, :ned:`UnderwaterMissionMobility` waits for
completion or timeout before taking the corresponding departure leg.
:ned:`SurveyPropulsionEnergyConsumer` measures propulsion separately from
radio electronics. Both runs spend 15 s cruising at 4 W (60 J). Holding
position costs 1 W for 3 s in ``Timeout`` and 2 s in ``EarlyCompletion``.
That extra second accounts for the 1 J difference between **63 J** and
**62 J**.


A mission-level comparison
--------------------------

The :doc:`autonomous survey tutorial </tutorials/maritime/doc/autonomous-survey>`
connects estimation, arrival, task allocation and return. For every
declared arrival, overlay the estimate and simulator truth at the same
time and calculate true distance to the target. Report the number within
tolerance, energy remaining and missed returns. Do not feed the truth
back into a controller that is meant to use its estimate.

Compare ``Naive`` and ``Guarded`` in ``waypoint-navigation.ini``, run 0.
Both declare four arrivals. The first finishes at **16.50 s**, with
only one arrival inside the 1.10 m radius. The second takes until
**27.00 s** and reaches all four sites within tolerance. The extra
10.50 s buys three more successful visits on this run.

Exercises
---------

1. With estimated distance 0.6 m and uncertainty 0.4 m, the controller's
   margin stays at **0.6 m**. The largest estimated distance that
   meets a 1.1 m tolerance is 1.1 − 0.6 = **0.5 m**. A distance
   of 0.45 m passes this test once the uncertainty hold clears.
2. Run ``Timeout`` and ``EarlyCompletion`` in ``livepropulsion.ini``.
   The model's respective 63 J and 62 J differ by one second of 1 W
   station holding. Radio and propulsion are different consumers.
3. Compare ``GuardedOutage`` and ``GuardedFeedbackLoss``. The first
   continues receiving motion and depth while ranges are absent. The
   second can hold because the complete estimate is stale. Inspect the
   observation times before treating them as the same failure.

The :doc:`waypoint navigation study
</showcases/underwaterranging/doc/waypoint-navigation>` documents the
synthetic sensor errors and instantaneous-heading actuator. The margin
is not a field-calibrated probability of arrival. Next,
:doc:`Chapter 35 <cooperation>` asks how several vehicles share mission work.

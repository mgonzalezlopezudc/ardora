32. Dead reckoning and sensor fusion
====================================

.. image:: ../chapter-art/users-guide/fusion.webp
   :class: chapter-art
   :width: 100%
   :alt: A glider drifts across a current while an acoustic beacon sends a new position reference.

A vehicle keeps moving while it waits for acoustic replies. A position
fix becomes stale unless some estimate of motion advances it. The model
can then use a new range or depth observation to correct the prediction.
Keep the position available to the controller separate from truth used
to score the result.

What changes when the relay moves?
-----------------------------------

What exactly is wrong with four individually accurate ranges?
Picture a vehicle moving along a straight line between two beacons
100 m apart. It is 40 m from the left beacon when measured. Two
seconds later it has moved 3 m to the right and measures 57 m to
the right beacon. A stationary point cannot be 40 m from one end
and 57 m from the other. The sum is less than the distance between
the beacons.

Move both measurements to the second instant using the known motion.
The left distance becomes 43 m, and 43 + 57 = 100 m. In three
dimensions you need the direction of motion relative to each beacon.
Adding 3 m to every range would be wrong.

The estimator can avoid changing the measured distance. Instead,
translate the earlier anchor by the vehicle's estimated displacement.
At the second instant a **virtual anchor** at 3 m is still 40 m from
the vehicle at 43 m. The real beacon stays at zero.

.. figure:: virtual-anchor.svg
   :width: 100%
   :alt: The first 40 m range is shifted 3 m to the right. It meets the later 57 m range at x equals 43 m.

   Read down the rows. The last row uses both measured distances
   unchanged. The earlier constraint moves with the vehicle.

In three dimensions the same construction shifts each anchor by a
vector. If the vehicle moved east while the beacon lay north, the
range need not have changed much. The vector shift preserves the
distance constraint without assuming that motion was along the line
of sight.

The moving relay in the
:doc:`capstone experiment </showcases/maritimecapstone/doc/index>`
uses three settings together.

1. On :ned:`SyntheticRangingEndpoint`, ``timestampAtMidpoint = true``
   dates the range halfway between the **start** of request
   transmission and the arrival of the first reply bit at the
   requester. This timestamp places the measurement on the track.
   For distance, the round-trip interval begins at the **end** of
   request transmission. Try both rules with the :doc:`first
   exchange in Chapter 30 <ranging>`. The midpoint between 0.100 and
   0.43431 s would date the range at about **0.267 s**. Subtracting
   0.372 s from 0.43431 s gives the **62.31 ms** round trip.
2. On :ned:`RuntimeRangePositionEstimator`, ``motionCompensation = true``
   shifts each anchor to the time of the newest usable range.
   The estimator uses the simulated position and velocity to estimate
   displacement. It extrapolates backwards at constant velocity, so
   a turn during the exchange can introduce error.
3. With ``deadReckoningFusion = true``, the estimator can combine a new
   fix with the previous valid fix advanced by the estimated motion.
   Advancing a known position this way is **dead reckoning**.
   Here ``drFusionAlpha = 0.85`` gives the new fix 85% of the weight
   and the advanced position 15% when both are available.

Connect :ned:`RuntimePositionAdapter` to :ned:`UnderwaterForwarder`
and set ``useLivePosition = true`` on the forwarder. Hop-by-hop vector
forwarding (HH-VBF) can then use the estimated 3D position.

.. figure:: maritime/mobile-ranging-hhvbf.svg
   :width: 100%
   :alt: Four anchors locate a moving relay between a deep AUV and a buoy. With motion compensation the buoy receives all three observations. With a static estimate it receives none.
   :align: center

   Follow the moving relay. The dashed lines to the anchors supply
   the measurements. The green corridor shows where a position
   estimate can qualify the vehicle to forward. The relay can miss
   a forwarding opportunity even when the data packet reaches it.

In ``MobileLocalizedVbf``, the relay reports ``estimateUnavailable = 0``
and the buoy receives all three readings. In ``MobileUncompensatedVbf``
the relay has no usable fix on three occasions and the buoy receives
nothing. Both configurations use live positions.

Which aid mattered? In the :ref:`six controlled runs
<capstone-motion-controls>`, compensating for motion alone restores
all three deliveries on this route. Midpoint timestamping on its own
restores none. You would need position errors to compare the accuracy
of the runs with equal delivery counts.

For a relay, withholding a packet can be the right response to a
missing fix. A vehicle steering between waypoints needs another option.
It must decide how far it can safely rely on its last estimate.

How quickly does position error grow?
--------------------------------------

Between fixes, a persistent velocity error of 0.1 m/s produces 6 m
of position error in one minute. Pressure-derived depth can reduce
vertical uncertainty but cannot resolve horizontal drift by itself.
:ned:`UnderwaterPositionFusion` combines displacement, depth and ranges
in an extended Kalman filter. Its state includes position, velocity biases
and a common range bias. Its uncertainty describes the filter's assumed
model and is not a guaranteed bound on true error.

In the :doc:`fusion comparison </showcases/underwaterranging/doc/fusion>`,
run ``DeadReckoning`` and ``Fused`` in ``fusion.ini`` for seeds 0 through 2
on the same 40 s route. The published means of per-run 3D root mean square
errors are 5.995 m and 0.475 m. The second case adds both depth and acoustic
ranges, so the difference does not isolate either input. Keep motion
and add depth alone in ``MotionDepth``. The error falls only to 5.386 m
because depth cannot correct horizontal drift. To see the contribution
of motion, compare ``RangeDepth`` (1.262 m) with ``Fused`` (0.475 m).
In ``Outage``, a loss of ranging from
12 to 24 s has about 0.89 m RMSE during that interval and 0.70 m over the
whole run including recovery. These synthetic settings do not calibrate
a field navigation system.

Exercises
---------

1. A 0.05 m/s uncorrected velocity bias persists for 80 s. It adds **4 m**
   of error in that direction. Reversing the bias reverses the drift.
2. In the 100 m beacon example above, a 3 m motion correction moves the
   old virtual anchor to 3 m. Verify that distances 40 m and 57 m meet
   at x = **43 m**.
3. Follow the moving-relay exercise in :doc:`Lab 2
   </tutorials/maritime/doc/labs>` and compare
   ``MobileLocalizedVbf`` with ``MobileUncompensatedVbf``. The reported
   run delivers three unique readings versus none. Record unavailable
   estimates as well as delivery. Do not mix the optional 3D control into
   this comparison. The lab requires INET VisualizationOsg even in
   command-line mode.

Next, :doc:`Chapter 33 <vehicle-motion>` distinguishes the motion a controller
commands from the track it actually experiences.

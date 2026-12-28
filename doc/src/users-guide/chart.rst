.. _vessel-motion-and-position-reports:

2. Understanding motion and geography
=====================================

.. image:: ../chapter-art/users-guide/chart.webp
   :class: chapter-art
   :width: 100%
   :alt: A ferry leaves a stone quay as a tidal stream sweeps across its course.

The ferry leaves its berth with its bow pointing due north. Draw a
line north from the berth on the chart. Thirty seconds later the coast
station plots the ferry 90 m east of that line, although the compass
has read north throughout. Could both instruments be right?

Two ways to measure motion
---------------------------

Imagine watching the ferry from the **quay**, the fixed structure
alongside which it was moored. Now imagine watching it from a small
boat drifting with the water. A **tidal stream** is a current caused
by the tide. It carries the drifting boat along with the ferry, so
the two observers see different paths.

Suppose the ferry moves north at 4 m/s **through the water** while
the stream flows east at 3 m/s **over the ground**. In 30 s the ferry
travels 120 m north relative to the drifting boat. In that same time
the boat drifts 90 m east relative to the quay. To locate the ferry
on the chart, we need both displacements.

.. figure:: maritime/course.svg
   :width: 650px
   :alt: A northward run of 120 m and an eastward drift of 90 m give a 150 m track at 037 degrees. Projecting the bow direction alone misses the ferry by 90 m.

   Start at the berth and follow the two perpendicular arrows.
   The diagonal joins the same endpoints. The coast station sees
   the diagonal, even though the bow points north the whole time.

Three quantities in a position report now have distinct jobs.

* **Heading** is where the bow points. True heading here is 000°.
  We assume the ferry moves straight along its hull through the water.
  Wind can push a real vessel sideways as well.
* **Course over ground** (COG) is the direction of motion on the
  chart. Measure clockwise from true north. East is 090°. Here
  :math:`\tan^{-1}(90/120)\approx 37^\circ`, written 037°.
* **Speed over ground** (SOG) is the length of the diagonal divided
  by elapsed time. The ferry covered 150 m in 30 s, giving 5 m/s.
  One **knot** is one nautical mile (1,852 m) per hour, so a
  display in knots would read about 9.7.

Both instruments can therefore be right. The compass tells us which
way the ferry points. To predict its next position on the chart, the
coast station needs its course and speed over ground.

The general rule is to add **velocities**. Each has a direction as
well as a magnitude. Adding the speeds alone would give 7 m/s, or
210 m in 30 s, as if the current were carrying the ferry along its
bow direction. We chose perpendicular, constant velocities here to
make the geometry easy to check.

.. admonition:: The return crossing

   Keep the same current and steer due south
   through the water at 4 m/s for another 30 s. Where are you? The two
   north–south contributions cancel. Both eastward drifts remain.
   You finish 180 m east of the berth. An underwater vehicle following
   a survey line faces the same problem when it turns around.

Read a position from a chart
-----------------------------

A **fix** is an estimate of position at a particular time. A series
of fixes gives a **track**. A nautical chart places the track in the
context of the coast, water depths and fixed landmarks. Start by
checking the coordinates and the time attached to each fix.

A fix often gives two angles. **Latitude** measures how far north or
south of the equator the ship lies. **Longitude** measures how far
east or west it lies from the prime meridian, the line of zero
longitude. To estimate speed from two fixes we must first convert
the changes in angle to distances.

In the :doc:`chart exercise </showcases/ais/chart/doc/index>` a cargo
ship starts off A Coruña near latitude 43.45° north. Over 180 s its
latitude increases by 0.005° and its longitude decreases by 0.010°.
With east taken as positive, the second fix lies northwest of the
first. We can infer the direction of the displacement even though
neither fix tells us which way the bow pointed.

Why does twice the change in longitude give less than twice the
distance? Imagine circles drawn around the Earth parallel to the
equator. They get smaller toward the poles. On a sphere, the radius
of the circle at latitude :math:`\phi` is :math:`R\cos\phi`,
where :math:`R` is the radius of the Earth.
For a short leg, use about 111 km per degree of latitude and
:math:`111\cos\phi` km per degree of longitude.

* Northward, :math:`0.005 \times 111` km gives 555 m.
* Westward, :math:`0.010 \times 111 \cos(43.45^\circ)` km gives about 806 m.
* Combining these perpendicular displacements gives a separation of
  about 979 m. Dividing by 180 s gives the magnitude of the mean
  velocity, 5.44 m/s or 10.6 knots.

If both fixes are exact, their separation is a lower bound on distance
travelled. The ship might have turned between them. With noisy fixes,
even a stationary ship can appear to move. For a long voyage, replace
the local approximation with a geographic model. For an underwater
link, we also need the vertical separation.

How much water lies beneath the vehicle?
----------------------------------------

The survey vehicle must stay above the seabed while it moves between
instruments. A chart position tells us where to look for the bottom,
but it does not by itself tell us how much water lies below the vehicle.
Draw a vertical cross-section with the surface at zero and the vertical
axis pointing upward. Put the vehicle at −15 m and the seabed directly
below it at −40 m. How far below the vehicle is the bottom at that point?

**Depth** is measured downward from a stated surface. **Elevation** is
measured upward from a stated reference level, or **datum**. With the
same datum and units for both positions, the vertical clearance below
the vehicle is its elevation minus the seabed elevation. For this
example the clearance is −15 − (−40) = **25 m**. The bottom depth is
40 m and the vehicle depth is 15 m, so subtracting the depths in the
opposite order gives the same answer.

Now hold the vehicle at 15 m depth while the bottom rises to 20 m depth.
Its elevation is still −15 m, but the bottom elevation is −20 m and
clearance falls to **5 m**. A route that holds depth constant does not
hold clearance constant. Conversely, to keep 25 m clearance over this
shallower bottom, the vehicle would need to be at 5 m above the surface.
That target is impossible for a submerged vehicle. A controller needs
another route or a smaller clearance target.

The shape of the seabed is called **bathymetry**. A simulation may
use a synthetic seabed or one derived from survey measurements. Before
applying a clearance calculation to a particular site, check where the
bottom elevations came from and which datum they use.

Here we assumed a flat, stationary water surface. If the tide changes
the water level, a vehicle holding a constant depth below the surface
also changes its elevation relative to the chart datum. Express both
positions relative to the same datum and account for uncertainty in
the water level and bottom survey. The local survey coordinates in
:doc:`Chapter 29 <ch-underwater>` use height increasing upward.

What if the next report goes missing?
--------------------------------------

Between fixes a display can either leave the last position in place or
estimate a new one. The latter is a prediction, not another measurement.
Its usefulness depends on how closely the assumed motion matches the
vessel's actual manoeuvres.

Return to the ferry. A tracker receives the fix at 30 s and predicts
another 90 m east and 120 m north over the next 30 s. If the ferry
continues as before, the prediction is exact in this example. If it
turns immediately for the return leg, the prediction is **240 m**
too far north. The last fix is equally old in both cases. Age tells
you how long you have been predicting. The manoeuvre determines how
wrong that prediction becomes.

Tracking a vessel in ARDORA
----------------------------

In ``showcases/ais/vesseltracking``, the ship's mobility module
knows its simulated position. The shore station's :ned:`AisVesselTracker`
has to work from reports. The abstract ``Track`` configuration sets three
different limits on what happens between reports.

.. code-block:: ini

   *.shore.tracker.predictionMode = "constantVelocity"
   *.shore.tracker.staleAfter = 15s
   *.shore.tracker.predictionHorizon = 20s
   *.shore.tracker.expireAfter = 25s

Start a clock when the tracker receives a position report with usable
course and speed. Suppose no further report arrives. The three limits
answer different questions about the same fix.

* **How recent is it?** At 15 s the tracker labels the fix stale.
  At 17 s it can still project the vessel along the reported course.
* **How far ahead may we predict?** The tracker returns a prediction
  through 20 s inclusive. At 21 s it still holds the fix, but a request
  for a prediction returns no position.
* **When does the fix expire?** At 25 s the tracker marks it expired.
  The vessel entry itself can remain until a separate limit,
  ``retentionTime``, measured from the last reception.

These intervals start at reception. If a report spent time in transit,
the position it describes is already that much older. Extending the
prediction horizon lets the marker move farther along the old course
without giving the station any new evidence of a turn.

How should we judge a tracker?
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

Compare ``ReliableTracking`` with ``TrackingOutage`` in the
:doc:`tracking showcase </showcases/ais/vesseltracking/doc/index>`.
At one instant mark the last fix, the predicted position and the
ship's simulated position. Measure from the fix to the ship to find
how far it lies from the last reported point. Then measure from the
prediction to the ship to find the **prediction error**.

What happens to that second measurement at 21 s without an update?
There is no prediction to score. A tracker could report a small mean
error simply by withholding predictions when conditions are difficult.
Report **availability** alongside error, using the fraction of sample
times at which the tracker supplied a prediction.

In run 0 the mean prediction error was about **20 cm in both cases**.
Yet the reliable case supplied 299 predictions in 300 samples, compared
with just 159 in the outage case. A reader looking only at the two
means would miss the 140 additional instants at which the station had
no prediction.

The counts alone cannot distinguish a silent transmitter from a failed
radio path. If your counts differ, check the configuration, run number,
navigation trace and warm-up interval before interpreting the difference.

Check your understanding
------------------------

1. The ferry still makes 4 m/s north through the water, but the
   eastward current drops to 1 m/s. How far and in which direction
   does the ferry travel over the ground in 30 s?
2. A vehicle is at elevation −12 m and the seabed is at −32 m relative
   to the same datum. How does clearance change if the bottom rises
   by 7 m while the vehicle holds its elevation?
3. Run ``ReliableTracking`` and ``TrackingOutage`` using the
   :doc:`tracking showcase </showcases/ais/vesseltracking/doc/index>`.
   Identify the reference trace for each run. What fraction of the
   sample times contributes to each mean prediction error?

**Check your results.** The ferry travels 120 m north and 30 m east,
about 124 m on course 014°. The vehicle's clearance falls from 20 m
to 13 m. For run 0 the recorded prediction counts give about 99.7%
availability in the reliable case and 53% during the outage experiment.

You can now use a chart to distinguish a vessel's heading from its track
and a cross-section to calculate clearance. In :doc:`Chapter 3 <at-sea>`, place the
buoy and instrument at different horizontal and vertical positions, then
use their separation to compare communication media. To investigate a
reporting gap as the ferry leaves port, see the :doc:`radio horizon
<horizon>`.

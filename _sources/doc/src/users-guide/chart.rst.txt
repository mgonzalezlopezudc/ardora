.. _vessel-motion-and-position-reports:

2. Understanding motion and geography
=====================================

.. image:: ../chapter-art/users-guide/chart.webp
   :class: chapter-art
   :width: 100%
   :alt: A ferry leaves a stone quay as a tidal stream sweeps across its course.

Mark the ferry’s **berth**, the place where it ties up, on a map.
Draw a line due north from that point. As the ferry sets off, its
**bow**, the front of the vessel, points along the line.
Thirty seconds later a station on the coast plots the ferry 90 m east
of it. The compass still reads north.

A **nautical chart** is a map for navigation. Its fixed features, such
as the edge of the dock or **quay**, give us a reference for motion
over the ground. The ferry also moves relative to the water. In a
**tidal stream** the water itself moves relative to the quay as the
tide rises or falls. Try drawing both movements on the same chart.
Should the coast station predict the next position from the direction
the bow points, or from the movement it sees on the chart?

Two ways to measure motion
---------------------------

Suppose the ferry makes 4 m/s north **through the water**. A tidal
current carries the water east at 3 m/s **over the ground**. In the
30 s between reports, the ferry moves 120 m north relative to the
water. The water itself moves 90 m east relative to the quay.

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

The speeds make the triangle easy to check. They describe an
illustrative current and ferry, with both velocities held constant.
In general, add the velocity of the hull relative to the water to
the velocity of the water relative to land. Add the **vectors**.
Adding the two speeds would predict 210 m in 30 s.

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

Latitude describes angular position north or south of the equator.
Longitude describes angular position east or west of the reference
meridian. Neither coordinate alone is a distance in metres. The distance
represented by a longitude change also depends on latitude, as the next
example shows.

For example, the :doc:`chart exercise </showcases/ais/chart/doc/index>`
starts off A Coruña near latitude 43.45° north. In 180 s the cargo
ship's latitude increases by 0.005° and its longitude decreases by
0.010°. Positive longitude points east here. The ship is moving
northwest over the ground. We have no
measurement of bow direction from those two positions alone.

Why does twice the change in longitude give less than twice the
distance? Imagine circles drawn around the Earth parallel to the
equator. They get smaller toward the poles. On a sphere, the radius
of the circle at latitude :math:`\phi` is :math:`R\cos\phi`.
For a short leg, use about 111 km per degree of latitude and
:math:`111\cos\phi` km per degree of longitude.

* Northward distance is roughly 555 m.
* Westward distance is roughly 806 m.
* The straight line on this local chart is about 979 m. The two
  fixes give a mean velocity with magnitude 5.44 m/s, or 10.6 knots.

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

The example assumes a flat, stationary surface and bottom values at the
vehicle's horizontal position. Real chart depths and water levels may use
different reference levels. Convert both to one datum before subtracting,
and account for uncertainty and changes in water level when making an
operational clearance decision. The local survey coordinate convention
in :doc:`Chapter 29 <ch-underwater>` uses height increasing upward. **Bathymetry** describes
the shape of the seabed. A simulated bottom can be synthetic or come
from a survey. Check the source before applying the result to a site.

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

Suppose a fresh fix with usable course and speed arrives and no
update follows. After 17 s the track is stale but the prediction
can still advance. The horizon
allows prediction through 20 s after receipt. At 21 s the
station still stores the position but returns no prediction. At
25 s the tracker marks the stored fix as expired.
The tracker can retain the vessel entry longer, up to its separate
``retentionTime`` limit measured from the last reception.
Increasing the horizon lets the marker move farther along the old
course. It cannot tell the tracker that the ferry turned.

Compare ``ReliableTracking`` with ``TrackingOutage`` in the
:doc:`tracking showcase </showcases/ais/vesseltracking/doc/index>`.
At one instant mark the last fix, the predicted position and the
simulated position. The distance from the fix to the ship measures
displacement. The distance from the prediction to the ship measures
tracking error. The showcase gives commands and a recorded run for both
cases. In that run the outage produces 159 predictions in 300 samples,
compared with 299 in the reliable case. A low mean error among available
predictions does not describe the missing positions. If your counts
differ, check the selected configuration, run number, matching navigation
trace and warm-up interval before interpreting the result. A missed report
can have several causes, including the transmitter being offline or a
failed radio path. The counts alone do not identify which occurred.

Check your understanding
------------------------

* **Calculate.** The ferry keeps its 4 m/s northward velocity through
  water, but the eastward current drops to 1 m/s for 30 s. Plot both
  arrows and calculate the ground displacement. The check is 120 m north,
  30 m east and about 124 m along a course of 014°.
* **Reason.** A vehicle is at elevation −12 m and the bottom is at
  elevation −32 m, both relative to the same surface. What is its
  clearance? If the bottom rises by 7 m and the vehicle holds elevation,
  clearance falls from 20 m to 13 m. A different datum
  for either number would require conversion first.
* **Simulate.** Run ``ReliableTracking`` and ``TrackingOutage`` using the
  commands in the :doc:`tracking showcase
  </showcases/ais/vesseltracking/doc/index>`. Compare prediction
  availability as well as error, and identify the reference trace used for
  each case. The recorded outcomes above give a check for run 0, not a
  guarantee for different settings.

You can now use a chart to distinguish a vessel's heading from its track
and a cross-section to calculate clearance. In :doc:`Chapter 3 <at-sea>`, place the
buoy and instrument at different horizontal and vertical positions, then
use their separation to compare communication media. To investigate a
reporting gap as the ferry leaves port, see the :doc:`radio horizon
<horizon>`.

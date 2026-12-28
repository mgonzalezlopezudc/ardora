.. _vessel-motion-and-position-reports:

2. Understanding motion and geography
=====================================

.. image:: ../chapter-art/users-guide/chart.webp
   :class: chapter-art
   :width: 100%
   :alt: A ferry leaves a stone quay as a tidal stream sweeps across its course.

The ferry leaves its berth with its bow pointing due north. Draw a
line north from the berth on the chart. Thirty seconds later the
coast station plots the ferry 90 m east of that line, although the
compass aboard the ferry has read north throughout. How can both
observations be correct?

Two ways to measure motion
---------------------------

Imagine two observers watching the departure. One stands on the
**quay**, the fixed structure alongside which the ferry was moored.
The other sits in a small boat drifting with the water. A current
caused by the tide, called a **tidal stream**, carries both vessels
east. The observer in the boat shares this motion. The observer on
the quay sees its full effect.

Suppose the ferry moves north at 4 m/s **through the water** while
the stream flows east at 3 m/s **over the ground**. After 30 s the
ferry is 120 m farther north relative to the drifting boat. In that
same time the boat has drifted 90 m east relative to the quay.
To locate the ferry on the chart, combine those two displacements.

.. figure:: maritime/course.svg
   :width: 650px
   :alt: A northward run of 120 m and an eastward drift of 90 m give a 150 m track at 037 degrees. Projecting the bow direction alone misses the ferry by 90 m.

   Start at the berth and follow the two perpendicular arrows.
   The diagonal joins the same endpoints. The coast station sees
   the diagonal, even though the bow points north the whole time.

The triangle gives us three quantities we will encounter in vessel
reports. All directions here are measured clockwise from true north,
so north is written 000° and east 090°.

* **Heading** describes the direction of the bow. The ferry's heading
  remains 000°. In this example the ferry moves straight ahead through
  the water. A crosswind could also push it sideways relative to the
  water.
* **Course over ground** (COG) describes the direction of motion on
  the chart. Since we measure the angle from north, the eastward
  displacement is the opposite side of the triangle. The course is
  therefore :math:`\tan^{-1}(90/120)\approx 37^\circ`, written 037°.
* **Speed over ground** (SOG) tells us how fast the ferry moves along
  that course. The diagonal measures :math:`\sqrt{120^2+90^2}=150` m.
  Covering it in 30 s gives 5 m/s. Marine displays often use **knots**.
  One knot is one nautical mile (1,852 m) per hour, so the display
  would show about :math:`5\times 3600/1852\approx 9.7` knots.

Which quantities should the coast station use to predict the ferry's
next position? The reported course and speed over ground already
include the eastward drift. Adding the current again would count it
twice.

If all we know is how the ferry moves through the water, we must add
the current ourselves. The direction matters. A 3 m/s current flowing
north would increase the ferry's speed over ground from 4 to 7 m/s.
The same current flowing east gives us the 5 m/s diagonal we just
calculated.

.. admonition:: The return crossing

   Suppose the ferry turns and steers due south through the water at
   4 m/s for another 30 s. Will it return to its berth?

   The southward leg cancels the 120 m of northward motion. The stream,
   however, carries the ferry another 90 m east. After a minute the
   ferry is **180 m east of its berth**. A survey vehicle that reverses
   direction in a steady current has the same problem.

Read a position from a chart
-----------------------------

The ferry's course and speed let us predict a new position from an
old one. Often we need to work in the opposite direction. Given two
reported positions and their times, what can we learn about the
vessel's motion?

An estimate of position at a particular time is a **fix**. A series
of fixes gives us a **track**. On a nautical chart, a fix is usually
specified by two angles. **Latitude** measures angular position north
or south of the equator and **longitude** measures angular position
east or west of the prime meridian, the line of zero longitude.

In the :doc:`chart exercise </showcases/ais/chart/doc/index>` a cargo
ship starts off A Coruña near latitude 43.45° north. Over 180 s its
latitude increases by 0.005° and its longitude decreases by 0.010°.
With east taken as positive, the second fix lies northwest of the
first. We can infer the direction of the displacement even though
neither fix tells us which way the bow pointed.

The change in longitude is twice the change in latitude. Does that
mean the ship went twice as far west as it went north?

Imagine a series of circles around the Earth parallel to the equator.
Each circle spans 360° of longitude, but the circles shrink towards
the poles. On a spherical Earth of radius :math:`R`, the circle at
latitude :math:`\phi` has radius :math:`R\cos\phi`. A degree of
longitude therefore covers only :math:`\cos\phi` times the distance
it covers at the equator.

For a short leg near A Coruña, take one degree of latitude as 111 km.
One degree of longitude then spans about
:math:`111\cos(43.45^\circ)\approx 80.6` km. Multiplying each angular
change by its own scale gives :math:`0.005 \times 111 = 0.555` km
north and :math:`0.010 \times 80.6 = 0.806` km west. The westward
displacement is about 1.45 times the northward displacement.

The straight line between the fixes measures about
:math:`\sqrt{555^2 + 806^2}\approx 979` m. Dividing by 180 s gives
5.44 m/s, or 10.6 knots. This is the magnitude of the ship's mean
velocity over the interval. If the ship turned between fixes, it
travelled farther and its average speed was higher.

That last conclusion assumes exact positions. With noisy fixes even
a stationary ship can appear to move. The calculation also assumes
that a single scale for longitude applies throughout the leg. On a
voyage spanning many degrees of latitude we would need to account
for the changing scale.

What if the next report goes missing?
--------------------------------------

Suppose the coast station has to show the ferry's position at 60 s,
but the latest fix dates from 30 s. It could leave the marker at the
last reported position or advance it along the reported course. Which
would put the marker closer to the ferry?

At 30 s the ferry was 90 m east and 120 m north of the berth. Projecting
its motion for another 30 s puts the marker 180 m east and 240 m north.
Consider the two possible continuations of the crossing.

* **The ferry holds its course.** The prediction is exact. A marker
  left at the last fix would be 150 m behind the ferry.
* **The ferry turns south at 30 s.** As in the return crossing above,
  the ferry ends up 180 m east of the berth, level with it in the
  north–south direction. The prediction is now **240 m too far north**.
  The last fix is still only 150 m from the ferry.

The same prediction improves the display in one case and makes it worse
in the other. The operator cannot tell from the age of the fix alone
which case applies. A tracker therefore needs a rule for how long it
will keep projecting an old report.

Tracking a vessel in ARDORA
----------------------------

We projected the ferry's motion 30 s ahead on paper. Would the
simulated tracker still offer a prediction after such a long gap? In ARDORA's
:doc:`tracking showcase </showcases/ais/vesseltracking/doc/index>`
the answer depends on three settings.

The simulated ship broadcasts position reports through the Automatic
Identification System (AIS). At shore, :ned:`AisVesselTracker` has
access to the received reports. We can independently check its
predictions against the ship's simulated motion. The two runs below
share these settings from ``Track`` in
``showcases/ais/vesseltracking/omnetpp.ini``.

.. code-block:: ini

   *.shore.tracker.predictionMode = "constantVelocity"
   *.shore.tracker.staleAfter = 15s
   *.shore.tracker.predictionHorizon = 20s
   *.shore.tracker.expireAfter = 25s

Start the clock when a report with usable course and speed reaches
shore. If no further report arrives, the tracker marks the fix
**stale** at 15 s. This warns the operator that the report is old,
but the tracker continues to project the vessel along its last
reported course through 20 s.

Beyond that **prediction horizon** the tracker supplies only the last
fix. At 25 s the fix itself **expires**. The tracker can still retain
the vessel's entry until ``retentionTime`` has elapsed since its last
reception. By the time we ask for our 30 s projection, neither a
prediction nor a usable fix is available.

These times are measured from reception. If a fix was already two
seconds old when it reached shore, it describes a position 17 s in
the past when the tracker first marks it stale.

How should we judge a tracker?
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

In ``ReliableTracking`` the ship reports throughout a straight voyage.
In ``TrackingOutage`` it follows the same route but goes offline for
90 s. At each one-second sample we would like to know how far the
predicted position lies from the ship's actual position at that
instant. That distance is the **prediction error**.

What error should we record when the tracker supplies no prediction?
Assigning zero would reward a tracker for going silent. Leaving the
sample out of the mean is appropriate only if we also report how
often a prediction was available.

In run 0 the mean error was about **20 cm in both cases**. The
difference appears when we count the samples. Of 300 sampling
instants, the reliable run supplied 299 predictions and the outage
run supplied 159. The fraction of instants with a prediction is
called **prediction availability**.

Why did a 90 s outage cost 140 predictions? The ship went offline at
150 s, but the tracker could still use the last report through the
sample at 160 s. That covered the first 11 samples of the outage.
When the ship restarted at 240 s, the station still had to wait for
a new report. The first sample with a prediction came at 301 s,
another 61 samples after restart.

The gap in predictions therefore lasted **90 − 11 + 61 = 140 samples**,
from 161 s through 300 s inclusive. The :doc:`tracking showcase
</showcases/ais/vesseltracking/doc/index>` shows how to find both ends
of the gap in the recorded trace.

The counts alone cannot distinguish a silent transmitter from a failed
radio path. If your counts differ, check the configuration, run number,
navigation trace and warm-up interval before interpreting the difference.

How much water lies beneath the vehicle?
----------------------------------------

So far we have used the horizontal separation between two positions.
An underwater survey adds a third coordinate. Even a perfect fix on
the chart leaves an important question open. Can the vehicle follow
its route at the chosen depth without hitting the seabed?

Draw a vertical cross-section with the sea surface at zero and the
vertical axis pointing upward. Put the vehicle at −15 m and the seabed
directly below it at −40 m. The gap between them is the vehicle's
**vertical clearance**.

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
to 13 m. Both tracking runs use
``linear.csv`` as the reference. Dividing the prediction counts by 300
gives 99.7% availability in the reliable case and 53% in the outage
experiment.

You can now use a chart to distinguish a vessel's heading from its track
and a cross-section to calculate clearance. In :doc:`Chapter 3 <at-sea>`, place the
buoy and instrument at different horizontal and vertical positions, then
use their separation to compare communication media. To investigate a
reporting gap as the ferry leaves port, see the :doc:`radio horizon
<horizon>`.

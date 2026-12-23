Where did the ship go?
=======================

A ferry leaves a berth and heads due north. Half a minute later
the coast station plots it 90 m east of the line you drew from the
berth. Is the receiver wrong?

Before inspecting a single radio packet, draw the journey twice.
On the first sketch, follow the water. On the second, stand on the
quay and watch the ferry pass.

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

**Try the return leg.** Keep the same current and steer due south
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

The distance between fixes is a lower bound on distance travelled.
The ship might have turned between them. Use a geographic model for
a long voyage. For an acoustic hop, add the vertical separation as
you did in :doc:`at-sea`. In either case, check which way the axes
point before interpreting an arrow on a screen.

What if the next report goes missing?
--------------------------------------

Return to the ferry. A tracker receives the fix at 30 s and predicts
another 90 m east and 120 m north over the next 30 s. If the ferry
continues as before, the prediction is exact in this example. If it
turns immediately for the return leg, the prediction is **240 m**
too far north. The last fix is equally old in both cases. Age tells
you how long you have been predicting. The manoeuvre determines how
wrong that prediction becomes.

For a real trace, compare three positions at the **same instant**.
Mark the last fix, the position predicted by the receiver and the
ship's actual position in the simulation. The distance from the fix
to the ship measures displacement. The distance from the prediction
to the ship measures tracking error. A tracker allowed to read the
ship's simulated coordinates directly would learn about a turn before
any report arrived.

In the :doc:`tracking experiment </showcases/ais/vesseltracking/doc/index>`,
look for a gap in the reports. Which marker survives longest? Now imagine the ferry sailing out to sea.
At what distance would you expect to lose its signal? Draw the
:doc:`radio horizon <horizon>` before looking for a collision.

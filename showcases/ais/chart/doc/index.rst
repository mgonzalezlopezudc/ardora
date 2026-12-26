From chart positions to a vessel track
======================================

The cargo ship and the tanker off A Coruña both stop at 540 s. For the last
180 s their tracks on the chart don’t grow by a millimetre. That’s a
quarter of the trip you can miss if you look only at the lines.

Pick two points while a ship is moving. Their separation gives you a
distance. How fast does the ship have to travel to make the second point on
time?

This experiment builds a scene from two short tracks. Calculate
one leg first. Then compare the chart projection, the velocity
arrows in Qtenv and the three coordinates ARDORA records as the
vessel moves.

A waypoint is a position the vessel must reach at a given time. In
:ned:`MaritimeNetwork`, :ned:`VesselTrackMobility` reads those points and
moves the vessel between them. The map and the velocity arrow both use that
motion. Compare the arrow with the displacement over one leg. No radio report
is needed to draw the ship here.

.. figure:: chart.svg
   :width: 100%
   :alt: The cargo ship travels northwest and the tanker southeast for 540 seconds before both stop for 180 seconds.

   Waypoints plotted with equal east and north local scales. Both vessels
   travel for 540 s and then hold their final position from 540 to 720 s; the
   offline chart in Qtenv adds the surrounding coastline.

Decode one leg before pressing Run
----------------------------------

From ``examples/mobility/maritime``, inspect the cargo vessel's synthetic
track. Each row specifies elapsed time in seconds, latitude and longitude in
degrees, and altitude in meters.

.. literalinclude:: ../../../../examples/mobility/maritime/tracks/synthetic/cargo01.csv
   :language: text

Over the first 180 s, latitude increases by Δφ = +0.005°
while longitude shifts by Δλ = -0.010°, placing the
vessel on a northwesterly leg. For a quick hand check near latitude
φ ≈ 43.45°, one degree of latitude spans roughly
111 km and one degree of longitude shrinks by
:math:`\cos\phi`:

.. math::

   \Delta y \approx 111\;\text{km} \cdot \Delta\phi \approx 555\;\text{m north}, \qquad
   \Delta x \approx 111\;\text{km} \cdot \cos(43.45^\circ) \cdot \Delta\lambda \approx 806\;\text{m west}.

Combining the two components gives a leg length of
:math:`\sqrt{806^2 + 555^2} \approx 979\;\text{m}`, which over 180 s yields a
speed of 5.44 m/s (about 10.6 knots).

That hand estimate uses a local tangent-plane approximation, whereas the
simulation's mobility model interpolates along great-circle arcs and represents
both vessels in a shared Earth-centered, Earth-fixed (ECEF) coordinate system.
The Qtenv canvas then projects that 3D geometry onto the 2D chart, so zooming
changes pixel distances while leaving the true simulated separation untouched.

Read three different visual cues
--------------------------------

Launch the scenario in Qtenv to compare the chart overlay with the live motion
indicators:

.. code-block:: sh

   ardora --release -u Qtenv -i images -c SyntheticTraffic -r 0

Zoom out to find the shore station and buoy. Northwest of A Coruña, zoom in
on the cargo ship carrying containers and the tanker with two circular deck
tanks. The trail shows where each ship has been, the bow shows where it
points and the arrow shows its current velocity. Pause just before 540 s.
Where do you expect each arrow to disappear?

The last two cargo fixes have the same coordinates. The tanker stops for the
same 180 s. If you average positions sampled at regular intervals, those
repeated fixes pull the average towards the endpoint of each route, away
from its geometric midpoint.

Check the underlying coordinates
--------------------------------

To verify the visual cues directly against the simulated positions, run
headlessly with vector recording enabled:

.. code-block:: sh

   ardora --release -u Cmdenv -c SyntheticTraffic -r 0 \
       '--**.position*.result-recording-modes=default,+vector'

Plot ``positionX``, ``positionY`` and ``positionZ`` in metres for either
ship. In ECEF coordinates, ``positionZ`` changes as the ship moves north
even at constant altitude. All three traces flatten during the 180 s stop.

For recorded tracks, follow ``examples/ais/imported-fleet.md``. Use the same
UTC time window for every vessel. Keep the position fixes on either side of
the window so you can interpolate at its edges. Check the preparation manifest
for rejected tracks and gaps. Shifting each ship to start
at its own first fix would fabricate close encounters between vessels that
actually passed hours apart. Continue with :doc:`../../vesselmobility/doc/index`
to see how vessel motion feeds into transmitted AIS position reports.

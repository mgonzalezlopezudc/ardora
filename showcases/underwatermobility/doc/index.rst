What does a chart leave out of a dive?
======================================

The vehicle's marker stands still on the chart. Has it stopped
moving? A vertical dive can leave both horizontal coordinates
unchanged.

Follow three tracks relative to a buoy and a seabed sensor.
The synthetic depth grid guides track preparation. In Qtenv a
fixed overlay shows the planned horizontal route. ARDORA replays
the three-dimensional positions independently. Read the depth
alongside the chart to see which way the vehicle is moving.

.. figure:: media/qtenv-underwatermobility.png
   :align: center
   :width: 540px
   :alt: Survey, buoy and fixed sensor on the blue bathymetric grid.

   The Qtenv canvas at the start of ``Survey``. The orange line shows
   the planned horizontal track. The icon marks the starting position.

:ned:`MarineTraceMobility` supplies a three-dimensional position at each
instant. Compare the vehicle’s height with the buoy’s height at the **same
time**. The square of that difference adds to the squared horizontal distance.
The resulting straight-line distance, called the *slant range*, determines the
travel time in a constant-speed acoustic model. The trace alone measures
motion.

What the 2D map leaves out
--------------------------

Two vehicle icons can overlap completely on a top-down chart while their radios
sit tens of metres apart vertically. In the local frame for this survey,
x increases eastward, y increases southward, and
z increases upward with the water surface at z = 0. Every
submerged platform therefore has z ≤ 0, with depth D = -z
(for example, 20 m below the surface corresponds to z = -20 m).
Given a local seabed depth :math:`D_{\mathrm{seabed}}(x, y)`, the vertical
clearance beneath the vehicle is

.. math::

   h_{\mathrm{clear}} = D_{\mathrm{seabed}}(x, y) - D_{\mathrm{vehicle}}.

Depth directly alters acoustic propagation geometry. Consider a vehicle 20 m
below the surface and 15 m east of a surface buoy. Its true 3D Euclidean slant
range is

.. math::

   d_{\mathrm{slant}} = \sqrt{\Delta x^2 + \Delta y^2 + \Delta z^2}
   = \sqrt{15^2 + 0^2 + (-20)^2} = 25\text{ m}.

A 2D chart-only estimate would predict 10 ms of sound travel at 1,500 m/s,
whereas including depth increases the propagation delay to 16.7 ms. Along a
changing 3D track, this slant range must be evaluated at every packet departure.

**Read the propulsion energy plot as area.** Total electrical energy expended
during a mission is the time integral of instantaneous power draw,
:math:`E = \int P(t)\,dt`. In the live mission below, two transit legs total
15 s at 4 W (15 s × 4 W = 60 J), and a 3 s
sampling dwell at 1 W adds 3 J. Completing the sample one second early saves 1 J
even though the vehicle covers the exact same path, and the slope of the
cumulative energy curve directly reveals which propulsion state is active.

Three tracks that separate the coordinates
------------------------------------------

Before introducing acoustic traffic, verify where each vehicle actually sits in
3D space. These mobility runs intentionally omit application traffic: the fixed
sensor, surface buoy, and vehicle are hosts in :ned:`UnderwaterNetwork`. The blue
bathymetric chart is a static background image and the orange trace is simply
the horizontal projection of one prepared survey route; the mobility module
continues supplying exact 3D coordinates even when running headlessly without
Qtenv.

The 300 m by 300 m scene places its origin at the local sea surface. Each line
of the survey trace lists successive ``(time, x, y, z)`` waypoints:

.. literalinclude:: ../../../examples/underwatermobility/data/track.trace
   :language: text

At 0 s the vehicle starts at (50, 50, -20) m. Over the next ten
seconds it travels 100 m east, 50 m south, and 10 m deeper—a horizontal distance
of about 111.8 m, but a slightly longer 3D path of about 112.2 m. During the
following ten seconds it covers the same horizontal displacement at constant
depth, so the kink visible in the depth profile below leaves no trace in the
top-down plan view.

.. literalinclude:: ../omnetpp.ini
   :language: ini
   :lines: 6-17

``Vertical`` serves as a control against misleading 2D animations: the vehicle
icon appears frozen on screen while diving from 20 m to 40 m and ascending back.
Inspect z at 10 s—a surface buoy positioned directly overhead would see
the acoustic travel time double during the dive even though the two icons never
separate on the canvas.

``Drift`` provides a straightforward units check: a steady eastward current of
0.2 m/s over 50 s carries the vehicle 10 m east, shifting x from 50 m to
60 m. Note that the orange survey path remains drawn on the background in both
controls as a reference overlay for ``Survey`` alone.

During offline track preparation, every segment is validated against synthetic
cell-centered seabed depths with a 1 m minimum clearance requirement. At the
fixed sensor the seabed is 120 m deep, leaving 20 m of clearance beneath the
instrument. When designing new routes, always validate intermediate points along
each segment rather than endpoints alone—a shallow ridge between two deep
waypoints can invalidate an otherwise safe straight leg.

Running the showcase
--------------------

Run the four interactive scenes
from ``showcases/underwatermobility``:

.. code-block:: sh

   ardora --release -u Qtenv -c Survey -r 0
   ardora --release -u Qtenv -c Vertical -r 0
   ardora --release -u Qtenv -c Drift -r 0
   ardora --release -u Qtenv -f waypoint-mission.ini

Results
-------

.. figure:: figures/track-depth.svg
   :align: center
   :width: 100%
   :alt: Drift stays at 20 m, Survey reaches 30 m and Vertical reaches 40 m.

   Depth increases downwards. Points mark the input waypoints, and
   each line ends at the last timestamp in its trace.

``Vertical`` cycles smoothly between 20 m and 40 m depth at a fixed horizontal
position, while ``Drift`` translates eastward at 0.2 m/s for 50 s. The waypoint
mission travels 20 m east, dwells for 3 s, and then travels 10 m south, reaching
its final waypoint at 18 s. In all cases, vehicles follow their prepared 3D
trajectories directly without runtime seabed avoidance or a hydrodynamic drag
model.

Live propulsion accounting
--------------------------

Run ``livepropulsion.ini`` with either ``Timeout`` or ``EarlyCompletion``. During
the live mission, propulsion draws 4 W while transiting and 1 W while sampling:

.. math::

   E = P_{\mathrm{move}} T_{\mathrm{move}} + P_{\mathrm{sample}} T_{\mathrm{sample}}.

In ``Timeout``, the vehicle parks at 18 s after consuming 63 J; in
``EarlyCompletion``, finishing the sample one second sooner lets the vehicle
park at 17 s and consume 62 J.

.. figure:: live-propulsion.png
   :align: center
   :width: 100%
   :alt: Three plots showing survey phase, propulsion demand, and energy used.

   Live phase, instantaneous demand, and accumulated energy from the two
   simulation runs.

The :download:`README <../README.md>` links to the full track preparation
instructions.

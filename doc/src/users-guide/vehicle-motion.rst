33. Vehicle motion and environmental disturbances
=================================================

.. image:: ../chapter-art/users-guide/vehicle-motion.webp
   :class: chapter-art
   :width: 100%
   :alt: A yellow autonomous vehicle crosses a tidal stream above a reef with kelp leaning in the current.

The propeller moves a vehicle through the water. The current
moves that water relative to the seabed. Add those two velocities
to predict the vehicle's motion over the ground.

For a simple constant-current illustration, add vectors in a common frame.
A vehicle travels north through water at 1 m/s while a current moves
east at 0.2 m/s. After 50 s its displacement is 50 m north and 10 m east.
Its ground speed is about 1.02 m/s and its course over ground is about
11.3° east of north. This assumes constant velocities, no steering
correction and a flat local frame. It is not a hydrodynamic model.

Following a survey route
------------------------

.. figure:: maritime/qtenv-underwatermobility.png
   :width: 65%
   :alt: Qtenv shows the survey vehicle, sensor and buoy over the bathymetric grid.

   The ``Survey`` scenario in ``showcases/underwatermobility``. The orange line
   projects the prepared 3D vehicle track onto the horizontal plane. Switch to
   the ``Vertical`` configuration to watch depth vary while horizontal position
   remains fixed.

What the replay actually moves
------------------------------

Open ``examples/underwatermobility/data/drift.trace``. Each group
of four numbers gives time in seconds and x, y and z in metres.
The first position is (50, 50, −20). After 50 s it is (60, 50, −20).
This trace isolates the 10 m eastward drift. It omits the northward
motion in the calculation above.

Run ``Drift`` and ``Vertical`` in ``showcases/underwatermobility``.
The mobility module follows the file. To inspect a position, pause
Qtenv or read the trace directly. The default ``Drift`` results
contain no position vector. The background line belongs to the
separate ``Survey`` run.

In ``Vertical`` the vehicle descends from 20 to 40 m depth by 10 s.
A buoy directly above it would see the range double. The simulated
buoy is at (150, 150, 0), so both horizontal offsets are 100 m.
Using all three coordinates gives an initial range of
:math:`\sqrt{100^2+100^2+20^2}` ≈ 142.83 m. At 40 m depth the
range is about 146.97 m. The horizontal icon has stayed still.

For a route with a pause, open ``waypoint-mission.ini``. Check each
3D segment against the **bathymetry**, the depth of the seabed
across the area. A ridge can cross the route between two clear
endpoints. The showcase checks prepared paths on a synthetic grid.
A vehicle steering from an uncertain position can leave that path.

The moving-relay comparison in :doc:`Chapter 32 <fusion>` shows why a track matters
to a networking decision. :doc:`Chapter 27 <geographic-routing>` explains the VBF
forwarding rule, and the :doc:`moving-relay lab </tutorials/maritime/doc/labs>`
compares the compensated and uncompensated controls. Keep the optional
``MobileLocalized3d`` separate and use unique buoy deliveries and
unavailable relay estimates as outcomes.

Exercises
---------

1. A 0.3 m/s current acts for 40 s at constant speed. With no corrective
   motion it displaces the vehicle **12 m** along the current.
2. A vehicle is 30 m deep over a 50 m deep bottom. Clearance is **20 m**.
   At a 35 m deep ridge the same vehicle has **5 m** clearance.
3. Compare the trace coordinates x at 0 and 50 s. The expected
   change is **10 m**. If it differs, check the selected configuration
   and timestamps. To change the drift, change the prescribed positions
   in a copy of the trace.

Continue to :doc:`Chapter 34 <survey>` to decide when the vehicle may declare that
it has reached a site.

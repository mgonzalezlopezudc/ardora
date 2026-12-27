.. _underwater-vehicle-motion-access-and-routing:
.. _ug:cha:underwater:

29. Underwater positioning and navigation
=========================================

.. image:: ../chapter-art/users-guide/ch-underwater.webp
   :class: chapter-art
   :width: 100%
   :alt: A glider climbs past an acoustic beacon while other vehicles survey underwater.

A vehicle leaves the surface with a satellite navigation fix. After it
dives, what can it use to tell whether it has reached a sampling site?
The simulator still knows the vehicle's position, but the controller can
only use the observations made available to it. Confusing those two
positions can make an impossible navigation system appear reliable.

An autonomous underwater vehicle (AUV) moves and makes decisions without
continuous remote control. A surface satellite receiver supplies an
absolute reference when it has a usable view of the sky. Underwater,
pressure can estimate depth, motion sensors estimate displacement, and
acoustic exchanges with surveyed anchors can constrain position. Each
has delay and error. The vehicle needs a common frame and a timestamp
before it can combine them.

.. _ug:underwater:depth:

Keep every depth in the same coordinate frame
---------------------------------------------

Depth is distance below the water surface. It increases downward. The
simulation instead represents position using a vertical coordinate that
increases upward, so translating between the two requires a sign change.

The survey scenarios use a local Cartesian coordinate frame in which **height
increases upward**. The sea surface sits at Z = 0 m, so a
seabed sensor at 30 m depth has Z = -30 m. Even when an AUV at
Z = -10 m is directly overhead horizontally, the vertical
separation is still 20 m, which at 1,500 m/s
adds 20 / 1,500 ≈ 13.33 ms of acoustic transit time.


A position is more than three numbers
-------------------------------------

Record the origin, horizontal axes, vertical datum and measurement time.
In the survey showcase x increases east, y south and z upward from the
surface. The example's 30 m depth is therefore z = −30 m. A frame with
a different surface height or downward axis requires a different
conversion. The hull and an offset acoustic transducer may also move
differently during a turn. Measure the sound path between the
transducers at the two ends of the link.

.. figure:: maritime/underwater-chapter-scenario.svg
   :width: 100%
   :alt: Underwater survey with a surface buoy, sensors, four anchors, a moving vehicle and a seabed dock.

   The vehicle can range to surveyed anchors while an evaluator compares
   its estimate with the simulated track. The sketch is not to scale.

A depth sensor and a beacon range constrain different directions. A
vehicle 30 m below a surface beacon and 50 m away from it lies 40 m
from the beacon horizontally, since :math:`50^2-30^2=40^2`. Every
point on that horizontal circle fits these two observations. Another
measurement is needed to choose a location on it.

In :doc:`reliability` the question was whether a message arrived. Here
it also matters when an observation was taken and whether it is still
valid at a decision. Start with :doc:`ranging`, then build a position
in :doc:`localization`. The :doc:`underwater mobility showcase
</showcases/underwatermobility/doc/index>` shows the frame and the
difference between the planned horizontal track and actual 3D motion.

Exercises
---------

1. A vehicle is 20 m below the surface and 15 m horizontally from a
   surface buoy. Its slant range is **25 m**, not 15 m. At 1,500 m/s
   the one-way travel time is about **16.7 ms**.
2. A chart shows a vehicle at z = −20 m above a seabed at 120 m depth.
   With the stated surface datum and upward axis, clearance is **100 m**.
   This does not establish clearance along the next leg. Check for ridges
   between waypoints.

The :doc:`mobility showcase </showcases/underwatermobility/doc/index>`
provides the track and synthetic seabed. The model replays positions and
does not automatically steer around terrain.

Where does the vehicle use its position?
----------------------------------------

.. _propagation-delay-and-channel-access:

:doc:`Predict when two senders can hear each other <carrier-sensing>`.

.. _choose-an-underwater-access-method:
.. _when-does-a-reservation-help:
.. _what-can-a-short-tone-tell-you:

:doc:`Compare reservations, short tones and assigned turns <scheduled-access>`.

.. _underwater-networks-in-ardora:

:doc:`Choose how underwater nodes connect to the surface <architectures>`.

.. _geometry-of-a-forwarding-decision:
.. _which-relay-should-forward-the-packet:

:doc:`Test how a position error affects the choice of relay <geographic-routing>`.

.. _position-from-sequential-range-measurements:

:doc:`Estimate distance from a timed exchange <ranging>`.

.. _connecting-a-ranging-system-in-ardora:
.. _from-the-first-request-to-a-position-fix:
.. _can-a-worse-depth-estimate-deliver-more-packets:

:doc:`Combine several ranges and check the position error <localization>`.

.. _what-changes-when-the-relay-moves:

:doc:`Update the position of a moving relay between fixes <fusion>`.

.. _following-a-survey-route:

:doc:`Follow a route through a current <vehicle-motion>`.

.. _let-a-sampling-event-change-vehicle-motion-and-propulsion-energy:
.. _navigate-with-uncertain-position-estimates:

:doc:`Decide when to sample and when to leave a waypoint <survey>`.

.. _choose-a-cooperative-mission:

:doc:`Divide a survey among vehicles <cooperation>`.

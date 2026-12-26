An energy-aware survey mission
==============================

With 30 J in the battery, the vehicle can reach the survey site. To get
home it has to take a longer route. Follow the detour to the dock and find
the moment it starts to pay for itself.

A **berth** is a place for one vehicle at the charging dock.
:ned:`CooperativeDockingVehicleApp` requests it from
:ned:`CooperativeDockApp`. The vehicle then has to reach the dock and receive
permission to draw power. Find the first rise in stored energy and work back
to the message that enabled it.

The vehicle starts at (0, 4, −10) m and must visit (20, 4, −10) m
and return. A dock at (10, 0, −10) m can supply 8 W for 6 s.
That adds up to 48 J, more than the starting charge. But a reservation
only sets aside the berth. Watch for the message that tells the vehicle
it may start drawing power.

.. figure:: ../maritimecooperation/doc/dock-scenario.svg
   :width: 100%
   :align: center
   :alt: An autonomous underwater vehicle reserves a seabed charging dock before departing toward the survey point.

   The order of visits in ``EnergyMission``. The dock lies off the direct
   route, so the detour also costs propulsion energy.

.. video:: ../maritimecooperation/doc/energy-mission.mp4
   :width: 100%
   :align: center

``EnergyMission``, run 0. Follow request, grant, arrival, confirmation and release. The replay gives each
step equal screen time and labels application send and receive
times.

What to watch
-------------

The grant reaches the vehicle at 0.919 s. Charging waits for confirmation at 6.855 s.
Six seconds at 8 W add 48 J. The vehicle then clears the berth and the dock receives
its release at 16.561 s. The clip ends there. Survey return occurs later at 32.855 s.

Try the comparison
------------------

With the release build and the OMNeT++, INET and ARDORA environments loaded,
start from the repository root.

.. code-block:: shell

   cd showcases/maritimecooperation
   results=$(mktemp -d)
   echo "$results"
   ardora --release -u Cmdenv -f energy-shared-dock.ini -c EnergyMission \
       -r 0 --result-dir="$results"

Compare EnergyMissionUnaware. Check mission completion alongside final battery
energy. A vehicle that declines to travel may preserve energy without completing its
survey.

To inspect the events behind the replay, append ``--record-eventlog=true``
and ``--eventlog-options=message,module`` to the simulation command.
In the results directory, compare ``dockMessageSent`` and
``dockMessageReceived`` in the vector file with the ``chargingPower`` transitions.

Explore :doc:`../maritimecooperation/doc/energy-shared-dock` or :doc:`choose another demonstration <index>`.

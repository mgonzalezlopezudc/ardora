36. Energy management, rendezvous and docking
=============================================

.. image:: ../chapter-art/users-guide/docking.webp
   :class: chapter-art
   :width: 100%
   :alt: A yellow survey vehicle approaches the open guide funnel of an underwater charging dock.

A vehicle has enough energy to reach a survey site but may not have
enough to return. Can it stop to charge on the way? A **berth** is a
place for one vehicle at the dock. A **lease** reserves it for a limited time.
The vehicle must still reach the dock and receive confirmation before
charging can begin.

For a simple budget suppose outbound travel costs 12 J, the return costs
12 J, sampling costs 4 J and the desired reserve is 5 J. The mission needs
33 J before losses. A 30 J battery is short by 3 J even though reaching
the site is feasible. A real decision must add waiting, communication,
charging losses and the energy required to reach a dock.

Isolate the charging exchange first. The following three runs start
with 25 J and use the same berth geometry. From the activated project
root run

.. code-block:: bash

   cd showcases/maritimecooperation
   results=$(mktemp -d)
   echo "$results"
   for cfg in Docking DockingLostConfirmation DockingCrashCharging; do
       ardora --release -u Cmdenv -f formation-docking.ini -c "$cfg" -r 0 \
           --result-dir="$results" || break
   done
   grep -F 'second.energyStorage residualEnergyCapacity:last' "$results"/*.sca

In the nominal case 3 W for 5 s raises stored energy from 25 to 40 J.
Losing the confirmation leaves 25 J. A crash at 9 s interrupts charging
at about 31.435 J. These runs model packet-controlled permission and
energy transfer. They do not model mechanical capture. For a lost grant
with retransmission, compare the
:doc:`reliable docking controls </showcases/maritimecooperation/doc/adaptive-reliable-dock>`.


Compare whole missions
----------------------

In ``energy-shared-dock.ini``, ``EnergyMissionUnaware`` and
``EnergyMission`` both begin with 30 J. In the model the energy-aware
vehicle first visits a berth and receives 8 W for 6 s, or 48 J, then
returns at 32.855 s with 18.410 J. It continues to draw idle power,
leaving 16.624 J at the common 40 s horizon. The direct vehicle depletes
its battery. ``EnergyMissionSufficient`` starts with 70 J and needs no
charging stop. These outcomes use a particular synthetic route and loads.

.. figure:: /showcases/maritimecooperation/doc/survey-energy.svg
   :width: 100%
   :alt: Charging enables a return with remaining energy while the direct mission depletes its battery.

   The curves compare stored energy over the same 40 s horizon. The
   return marker occurs before the final energy balance.

For the energy-aware run, 30 + 48 − 61.376 = **16.624 J**.
Why does the last battery sample still show 17 J? It was recorded
at 38.496 s. The remaining 1.504 s at 0.25 W cost another 0.376 J.
Reconcile consumption, generation and storage at a common horizon, including
capacity clipping and shutdown when present. A failed mission may use
less energy simply because it stopped. Report return status, time and
unfinished tasks alongside joules.

At a shared berth, compare ``SharedDockFifo`` and ``SharedDockPriority``.
Vehicle 2's wait falls from 23.741 to 10.870 s under the priority
configuration, while vehicle 1's rises from 11.871 to 28.030 s. These
queue-only runs measure service and do not establish survey completion.
See the :doc:`energy and shared dock study
</showcases/maritimecooperation/doc/energy-shared-dock>` for commands
and the accounting method.

When does charging start?
--------------------------

.. video:: /showcases/maritimecooperation/doc/energy-mission.mp4
   :width: 100%
   :playsinline:
   :alt: A vehicle requests a berth, travels to it, confirms arrival and releases the dock.

Pause when the grant reaches the vehicle at **0.919 s**. Has a
joule crossed the connector? The vehicle receives the dock’s confirmation at
**6.855 s**. Crediting 8 W from the grant would invent almost
47.5 J before service begins. Compare that with the 48 J actually
supplied over six seconds. The :doc:`charging replay
</showcases/maritime/energy>` ends at release. Check the subsequent
return separately in :doc:`the mission budget <../systems/56>`.

Exercises
---------

1. A charger supplies 3 W for 5 s. Ignoring losses and capacity limits,
   the stored energy rises by **15 J**. The nominal docking example
   goes from 25 to 40 J.
2. Compare ``DockingLostConfirmation`` with ``Docking``. The reported
   final energies are **25 J** and **40 J**, respectively. A grant does
   not establish that charging began.
3. Run the energy-aware and unaware configurations at the same 40 s
   horizon. Check both return status and the balance above, including the
   idle draw after return. These models do not simulate mechanical capture
   or battery ageing.

Part V practical work — Did the vehicle reach the site?
-------------------------------------------------------

Use the moving relay in :doc:`Lab 2 </tutorials/maritime/doc/labs>`
first. Count missing position estimates and unique readings separately.
With motion compensation the relay has a usable estimate on all three
occasions. Availability alone says little about accuracy. Recall
the :doc:`shifted anchor survey <localization>`. All four ranges
can fit even when the estimated depth is wrong by 86 m.

In the :doc:`autonomous survey </tutorials/maritime/doc/autonomous-survey>`
mark each declared arrival on the estimated track. At the same instant,
mark the simulated position. Compare its **3D distance** to the
target with the tolerance. A point inside the circle on a chart
can still be too far above or below the site.
Only the evaluator may use that second mark to score the visit.
A controller that declares four arrivals can reach just one site
within tolerance. Record the sites reached, the return outcome and
remaining energy for the relevant comparisons. Each pair starts
afresh, so avoid adding their energy bills into one voyage.

Continue to :doc:`Chapter 37 <ch-observations>` to follow an underwater observation
through a surface gateway.

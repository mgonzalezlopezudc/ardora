How long should a vehicle charge?
=================================

A vehicle has a berth and enough time to charge. Should it stay
until the fixed charging interval ends? Every extra second can
increase its reserve, but it also lengthens the mission.

Compare the charge the controller requests with the time it
actually receives power. In the nominal ARDORA run an adaptive
stop saves about a second. A two-second cap leaves too little
energy to finish. Follow the confirmation messages before
attributing a shortened charge to the controller.

.. figure:: dock-scenario.svg
   :width: 100%
   :alt: The vehicle reserves a berth before heading to the survey point.

   The diagram shows the charging decision on the survey route. Schematic, not to scale.

How the vehicle decides when to leave
-------------------------------------

A **berth** is a place at the charging dock, reserved here for a limited time.
:ned:`CooperativeDockApp` controls access. On the vehicle,
:ned:`CooperativeDockingVehicleApp` estimates how many more joules it needs to
finish the route. Dividing by the charging power gives the time it would like
to stay. At 8 W, 4.967 s supplies about 39.74 J.

The vehicle must leave time to clear the berth. If the reservation ends too
soon, it takes what charge it can. Check whether it got home before treating a
short stop as a saving.

Charge duration and mission completion
--------------------------------------

.. figure:: adaptive-reliable-dock-comparison.svg
   :width: 100%
   :alt: Energy received at the berth (J), AdaptiveFixed 48.000, AdaptiveCharge 39.737, AdaptivePartial 16.000.

   One deterministic scenario per configuration. Each bar shows run 0.

The six-second AdaptiveFixed baseline finishes at 32.855 s.
AdaptiveCharge finishes at 31.822 s. AdaptivePartial accepts the limited charge but
cannot fund the mission. Less time at the dock is useful only if the return remains
feasible.

A separate lost-grant pair tests retries. ReliableGrantOff receives no energy and the
reservation expires at 20.5 s. ReliableGrantOn receives 15 J and completes at 14.355
s. The station becomes free at 14.559 s when the release arrives. Retries are bounded
and can still fail.

Run one configuration
---------------------

Follow the :ref:`maritime setup instructions <maritime-study-setup>`.
From the ARDORA root, run ``AdaptiveCharge`` once (run 0).
The subshell prints the results directory and leaves you at the root.

.. code-block:: bash

   (
       cd showcases/maritimecooperation || exit 1
       results=$(mktemp -d) || exit 1
       echo "$results"
       ardora --release -u Cmdenv -f adaptive-reliable-dock.ini -c AdaptiveCharge \
           -r 0 --result-dir="$results"
   )

Reproduce the comparison
------------------------

Compare ``AdaptiveFixed``, ``AdaptiveCharge`` and ``AdaptivePartial``.
The bars integrate charging power over the permitted interval before
subtracting any consumption. An empty completion list means the survey
did not finish. Use ``ReliableGrantOff`` and ``ReliableGrantOn`` for
retries. The complete check includes the rounding cases.

Run the :ref:`complete cooperation suite <maritime-study-results>`
once. To repeat just this analysis on its 26 saved runs, use the same
shell at the ARDORA root.

.. code-block:: bash

   python3 showcases/maritimecooperation/check_adaptive_reliable_dock.py --complete \
       "$campaign/results/adaptive-dock/combined"

The measurements are also in ``$campaign/results/adaptive-dock/checker.log``.
Inspect the :download:`adaptive-reliable-dock.ini <../adaptive-reliable-dock.ini>` and
:download:`adaptive-rounding.ini <../adaptive-rounding.ini>` configurations and
:download:`check_adaptive_reliable_dock.py <../check_adaptive_reliable_dock.py>` in
``showcases/maritimecooperation``. The
:download:`experiment notes <../ADAPTIVE-RELIABLE-DOCK.md>` give the full set of cases.
See the :download:`diagnostic plots <adaptive-reliable-dock.png>` for additional measurements.

Continue with :doc:`../../maritime/energy`.

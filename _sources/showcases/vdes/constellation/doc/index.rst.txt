From one satellite pass to the next
===================================

Two ships pass from the coverage of one low-Earth-orbit (LEO) satellite to
the next. You check the ship’s log and find a usable slot for a reading.
The operator on land is still waiting. Which part of the trip can a better
handover actually shorten?

The satellite schedule governs the first hop. A separate contact
controls forwarding from the ground station. Follow the same
sample through both waits before comparing coverage with delivery.

Start with ``ConstellationHandover`` to see when each ship acquires a
**bulletin**, the satellite's advertised schedule. Then give one ship
a reading to send on each pass. The ground station stores each reading
in a **bundle**, a message that can wait for the next link to open.
You can change when the ground link opens without moving either satellite.

.. video:: constellation-packets.mp4
   :width: 100%
   :align: center

``ConstellationHandover``, run 0. Compare the bulletin, access control,
vessel request and satellite response on the two passes. The second
exchange starts 120 s after the first.

A **pass** is the interval in which a moving satellite can serve a ship. In
the delivery runs :ned:`MarineSatMultiBearerGateway` submits the reading for a
satellite pass. :ned:`MarineVdeSatReceiver` accepts it on the satellite side.
After the ground connection, :ned:`MarineDtnMultiBearerGateway` can leave it
in the care of :ned:`BundleProtocolAgent`. Compare the time the reading
reaches the ground with its application receipt at shore. An entire second
wait can occur on land.

Constellation schedule
----------------------

.. figure:: pass-handover.svg
   :width: 100%
   :align: center
   :alt: The first bulletin expires at 120 s. Ships acquire the next at 182.39 s. A separate ground contact spans 70 to 110 s.

   Two-satellite LEO VDE-SAT schedule showing Pass 1 (``sat[0]``) and Pass 2
   (``sat[1]``) bulletin windows, :ned:`VdeSatMac` handover transitions, and the
   configured ground-relay contact in the handover configuration. That
   configuration does not submit observations to the relay.

Both satellites follow prescribed 600 km ECEF trajectories
(:ned:`VdesSatelliteTrajectory`) and advertise non-overlapping
1-minute bulletin windows:

- **Pass 1** (``sat[0]``, ``satelliteId = 1``): Bulletin configured for advertisement at
  t = 0 s, active during [60 s, 120 s),
  with RAC access control at t = 62 s. ``ship[0]`` submits an
  acknowledged short data request at t = 64 s.
- **Pass 2** (``sat[1]``, ``satelliteId = 2``): After ``sat[0]``'s bulletin
  expires at t = 120 s, ``sat[1]`` is configured to advertise at
  t = 125 s, active during [180 s, 240 s),
  with RAC access control at t = 182 s. ``ship[1]`` submits an
  acknowledged short data request at t = 184 s.

Measure the interruption
------------------------

From ``showcases/vdes/constellation`` with the simulation environments
active, run the three cases in separate result files. Read the ship's
active satellite and the counts at the ground relay and shore.

.. code-block:: sh

   results=$(mktemp -d)
   for cfg in ConstellationHandover ConstellationTwoPassDelivery ConstellationTwoPassMissedContact; do
       ardora --release -u Cmdenv -c "$cfg" -r 0 --result-dir="$results" || exit 1
   done
   awk '$1=="vector" && $3=="VdesConstellationDtn.ship[0].satMac" && $4=="activeSatelliteId:vector" {id=$2}
        id!="" && $1==id {print $3, "s, active satellite", $4}' "$results/ConstellationHandover-#0.vec"
   grep -E 'ship\[0\].satMac satelliteHandovers:last |groundRelay.agent (accepted|udpSubmitted|expired|storedRecords) |shore.app\[1\] unique ' "$results"/ConstellationTwoPass*.sca

Read the four changes of ``activeSatelliteId`` in order. At 62.392 s
the ship acquires ID 1. At 120 s it loses that schedule. It acquires
ID 2 at 182.392 s and returns to zero at 240 s. Zero means no active
schedule. The gap lasts **62.392 s**, even though the advertised
windows are only 60 s apart. The scalar ``satelliteHandovers:last``
counts entries into a satellite schedule, including initial acquisition.
Expect two on each ship.

Where did the second reading stop?
-----------------------------------

Now follow a single source. The two delivery configurations generate
readings at 64 and 184 s. Both reach the ground relay. Predict which
one will be lost if the second ground contact never opens.

.. list-table::
   :header-rows: 1

   * - Ground contacts (s)
     - Accepted at relay
     - Submitted over UDP
     - Unique at shore
   * - 110–160 and 230–240
     - 2
     - 2
     - 2
   * - 110–160 only
     - 2
     - 1
     - 1

In ``ConstellationTwoPassDelivery`` the operator receives the readings
at about 110.001 and 230.001 s. Each is about 46 s old. In
``ConstellationTwoPassMissedContact`` only the ground contact plan
changes. Both satellite acquisitions still succeed. The second bundle
is still waiting when the run ends at 240 s. Increasing satellite
transmit power would leave that closed ground link unchanged.

Why is there an expiry in both runs?
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

Both relay logs show ``expired = 1`` and ``storedRecords = 1``.
Before concluding that a reading was lost, find the time of the
expiry. Add ``--cmdenv-express-mode=false`` to the run commands
and look for ``bundle expiry`` at ``groundRelay.agent``.

.. figure:: retained.svg
   :width: 100%
   :alt: The first bundle enters the relay at 96.421 s, leaves a copy at shore just after 110 s and expires locally at 214 s.

   The short green interval is the wait for the ground link. During
   the long blue interval the relay and shore both have a copy.

At **214 s** the relay removes the first local copy, 150 s after
sampling. The second reading only enters the relay at 216.421 s.
It cannot be the expired bundle. At the end, one relay has sent
this second reading and the other has yet to send it. The difference
appears in ``udpSubmitted`` and the shore count. For another example
of one bundle leaving several copies, see
:doc:`/doc/src/users-guide/ch-bundles`.

Follow one reading through the ground station
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

For the single-reading experiment, trace the intermediate steps.
The ``ConstellationObservation`` configuration generates one observation at
64 s and submits it through the ship's allocated VDE-SAT service. The satellite
validates the record and sends it over a two-second modeled ground path. A UDP
bridge hands it to the ground relay, which submits a BPv7 bundle for delivery
during the contact from 110 to 160 s. The shore sink records a unique delivery.
The missed-contact and expired configurations are negative controls: the first
closes the contact before the record arrives, and the second gives the bundle
too little lifetime to reach the contact. Both leave the shore count at zero.
These are configured demonstration schedules, not orbital visibility predictions.

3D multi-satellite visualization
--------------------------------

To inspect the constellation passes in live 3D OpenSceneGraph, launch
**Constellation3d** in Qtenv and switch to the **3D scene** tab:

.. code-block:: sh

   ardora --release -u Qtenv -c Constellation3d -r 0

.. video:: constellation-3d.mp4
   :width: 100%
   :align: center

Live Qtenv 3D :ned:`VdesOsgVisualizer` recording of ``Constellation3d`` showing
luminous sky-blue LEO ``VDE-SAT`` pass arcs sweeping over the vessels and
coastal skyline with live VDES transmission counters.

:ned:`VdesOsgVisualizer` renders ``VDE-SAT`` transmissions and receptions in
luminous sky-blue alongside AIS, ASM, and VDE-TER, projecting the 600 km ECEF
satellite endpoints onto the local sky dome so each satellite pass sweeps
cleanly across the viewport. Running **Constellation3d** in Cmdenv produces
the same vessel ``satelliteHandovers`` scalars as **ConstellationHandover**.
The observation test also checks that the 3D configuration delivers one record;
these checks do not establish equality of every simulation result.

Generating custom Keplerian LEO pass schedules
----------------------------------------------

To build custom multi-satellite constellations beyond the two-pass showcase
example, run ``generate_leo_pass.py`` from ``showcases/vdes/constellation/``:

.. code-block:: sh

   python3 generate_leo_pass.py \
     --altitude-km 600 --inclination-deg 97.8 --num-sats 4 \
     --min-elevation-deg 10 --duration-s 3600 --sample-step-s 30

The script computes sampled trajectories and visibility windows and emits
configuration snippets. Merge them into a configuration with matching ship
coordinates and traffic times; generating a schedule alone does not ensure
that a record is sent during a usable pass. See ``ORBIT-GENERATOR.md`` in the
showcase directory for model assumptions, selection policies and limitations.

Related showcases
-----------------

- :doc:`Single-satellite discovery and occultation <../../satellite/doc/index>`
- :doc:`North Light 3D VDES visualization </showcases/maritime-osg-vdes/doc/index>`
- :doc:`Maritime Seabed-to-Shore Tutorial </tutorials/maritime/doc/index>`

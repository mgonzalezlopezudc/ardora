When does a vehicle carry someone else's data?
==============================================

The buoy logs three observations from a sensor and three from an autonomous
underwater vehicle (AUV). The vehicle has been past the sensor on its way
to the buoy. Did it bring back any of the sensor’s data?

Start with two independent sources. Then let the vehicle collect
and store the sensor's records for a later encounter. A vehicle
performing this service is often called a **data mule**. Follow
the original source identifier across the contact. Counting the
packets sent by the vehicle alone cannot tell the two missions
apart.

.. figure:: swarm-mission.svg
   :width: 100%
   :align: center
   :alt: Source 601 sends two optical reports and one acoustic report directly to the buoy. Vehicle 602 sends its own three reports by sound. The buoy forwards all six during a shore contact.

   Follow the two paths to the buoy. The sensor has a choice of
   links. The moving vehicle has only sound. Both must wait for the
   same connection to shore. Distances in this drawing are schematic.

Inspect the application on the vehicle named ``dataMule``. With
:ned:`MarineObservationSource` it reports its own measurements. With
:ned:`MarineObservationGateway` it can carry a sensor’s readings until it can
reach the buoy. Trace a record by the **original sensor’s identifier** through
the vehicle and on to :ned:`MarineDtnObservationSink`. Counting packets sent
by the vehicle would mix these two jobs.

Two sources and one contact
----------------------------

The sensor and the buoy's receiving equipment are 10 m apart at
5 m depth. The sensor reports at 1, 5 and 9 s. Its optical window
ends at 8 s, so the third reading must travel by sound. The vehicle
reports at 2.5, 7 and 11.5 s. The buoy can submit bundles to shore
from 16 s up to 26 s.

Three effects are easy to confuse in this experiment.

* **Current changes position.** Recall the :doc:`ferry
  </doc/src/users-guide/chart>`. The vehicle moves at 1.6 m/s
  through the water along the positive x axis. At 25 m depth the
  surface contribution in that direction is
  :math:`0.4 e^{-25/40} \approx 0.214` m/s. Add 0.1 m/s of deep
  current. The vehicle advances along x at about 1.914 m/s over
  the ground. It also drifts along y.
* **The sound-speed profile changes travel time.** In
  ``DataMuleThermocline`` the speed decreases by 0.08 m/s per metre
  of depth. In ``DataMuleMunk`` the speed minimum is 1,300 m down,
  far below the instruments. Both integrate travel time along a
  straight path. Ray bending is disabled.
* **Storage changes delivery time.** A reading that arrives at the
  buoy a millisecond earlier may still leave in the same scheduled
  transfer. Compare arrival times at the buoy separately from counts
  at shore.

.. video:: maritimeswarm-packets.mp4
   :width: 100%
   :align: center

``DataMuleThermocline``, run 0. The sensor and AUV report independently to
the buoy. Watch the sensor switch from optical to acoustic transmission
before the shore contact opens.

Compare the same 28 seconds
---------------------------

From ``showcases/maritimeswarm``, run the two profiles. For the
3D view add ``DataMule3d`` to the loop with INET's
``VisualizationOsg`` feature enabled.

.. code-block:: bash

   results=$(mktemp -d)
   for cfg in DataMuleThermocline DataMuleMunk; do
       ardora --release -u Cmdenv -c "$cfg" -r 0 --result-dir="$results" \
           '--**.energyStorage.powerConsumption.result-recording-modes=+timeavg' || exit 1
   done
   awk '/powerConsumption:timeavg / {printf "%s %s %.3f J\n", FILENAME, $2, 28 * $NF}
        /shore.app\[1\] unique / {print FILENAME, $NF, "delivered"}' "$results"/*.sca

Each of the three configurations delivers six unique observations.
Over 28 s the modeled radios draw **5.906 J** at the sensor,
**8.035 J** on the vehicle and **2.921 J** at the buoy, to three
decimal places. Propulsion is a separate expense in the later
collection experiment.

Why does subtracting the last recorded battery value from the
initial 1,000 J give only 6.403 J for the vehicle? Its last battery
update occurs at 11.6768 s. The radio continues listening at 0.1 W
for 16.3232 s, drawing another 1.63232 J. Multiplying time-average
power by the run length includes that final interval.

Scheduled collection and offline planning
-----------------------------------------

``ScheduledMule`` is a separate, stationary contact experiment: the sensor
sends three acoustic observations to the mule, which stores them until the
configured [12 s, 15 s) offload window. The buoy forwards admitted records to
shore over its scheduled DTN contact. UDP submissions have no application
acknowledgement or retry; submission does not guarantee delivery. The window
is an assumed schedule, not a contact detected from mobility or radio range.
``ScheduledMuleMissed`` places the offload after the 28 s simulation limit.
For seed 0, the first configuration admitted and submitted three records at
the mule and delivered three unique records to shore; the missed-window run
admitted three, submitted none, and had three still queued at the end.

The paired collection experiment below uses ``mission_planner.py`` to assign
jobs before simulation. It takes JSON containing ``mules``, ``jobs``,
``power_w``, ``load_w`` and ``charge_w``. Each mule has a string ``id``, a
Cartesian ``depot`` in metres, ``speed`` in m/s, and initial ``energy`` and
``capacity`` in joules. Each job has a string ``id``, a ``position``, a
``release`` time, and an arrival ``deadline`` in seconds. Jobs are considered
in deadline and then ID order. The nearest mule able to arrive by the deadline
and complete the round trip with its available energy is selected, breaking
ties by mule ID. The planner adds a constant propulsion load, an onboard
equipment load and an optional drag term proportional to the cube of speed
through water. For a uniform ``current_mps`` vector, it uses part of that
speed to counteract cross-current drift and computes a different ground speed
on each leg. The vehicle must make positive progress in both directions.
It charges at constant power until full at its depot before its next trip.
An unassigned job has a null mule. The plan excludes radio energy, service
time and communication failures. It does not change during the simulation.

Suppose a vehicle travels 2 m out and 2 m back at 1 m/s. Propulsion draws 2 W
and onboard equipment draws another 1 W, called the *hotel load*. The four
seconds of travel cost 12 J. A 3 W charger replaces that energy in 4 s if the
vehicle started with a full battery.

Two AUVs carry records home
----------------------------

Run these commands in the showcase directory. Use a fresh output directory.

.. code-block:: shell

   python3 mission_planner.py collection.json
   python3 run-collection.py --mode release /tmp/paired-collection

The runner converts the two assignments in ``collection.json`` to
``assignments.ini``, then runs four 28 s configurations. Both AUVs start
near the buoy at x = 10 m, z = −5 m. They travel at 2 m/s in still water
to x = 0 m and x = 24 m. Each sensor sends a distinct acoustic observation
0.5 s before closest approach. The assigned AUV turns at 5 or 7 s, returns
to the depot at 10 or 14 s and opens a scheduled offload window 0.1 s
later. The buoy transducer is 1 m from the depot. The runner checks actual
position vectors at the turns and returns and follows the original bytes
through each gateway to shore. Offload uses predicted arrival times, so
an unexpected delay would require replanning.

Each AUV draws 1 W for equipment, 1 W for base propulsion and
``0.125 × 2³ = 1 W`` for drag while underway. The drive consumer and radio
draw from the same 1,000 J battery. At the depot a 3 W generator runs long
enough to replace the planned travel energy. The radio remains active.
These powers and speeds are synthetic.

.. list-table:: Seed 0 results. Battery draw is net of charging, sampled in 0.01 J steps.
   :header-rows: 1

   * - Configuration
     - Records at shore
     - West AUV draw (J)
     - East AUV draw (J)
   * - ``Cooperative``
     - 2
     - 4.50
     - 4.51
   * - ``NoCharge``
     - 2
     - 34.50
     - 46.51
   * - ``RadioOnly``
     - 2
     - 4.50
     - 4.51
   * - ``MissedOffload``
     - 1
     - 4.51
     - 2.75

In the first three runs the two records arrive at roughly 16.001 s and
16.501 s. Disabling charging exposes the 30 J and 42 J travel costs.
In the final run the east AUV keeps its observation in the queue beyond
the end of the run. Saving transmit energy here costs one delivery.

View the drifting vehicle
-------------------------

To follow the current-drifting AUV in live 3D OpenSceneGraph (with expanding
acoustic wavefronts, blue-green optical cones, amber DTN transfer arcs, and the
lower-left color legend):

.. code-block:: shell

   ardora --release -u Qtenv -c DataMule3d -r 0

.. video:: swarm-3d.mp4
   :width: 100%
   :align: center

In the Qtenv 3D view of ``DataMule3d``, follow the vehicle as it drifts with
the current. The blue-green cone shows where it can aim the optical link. The
turquoise wavefront shows sound spreading through the water. Compare the amber
storage ring with the events listed on screen.

Related guides
--------------

- :doc:`Maritime End-to-End Capstone Showcase </showcases/maritimecapstone/doc/index>`
- :doc:`Maritime Seabed-to-Shore Tutorial </tutorials/maritime/doc/index>`
- :doc:`Interactive Maritime Physics Explorer </tutorials/maritime/doc/explorer>`

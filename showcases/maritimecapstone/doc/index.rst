From two instruments to one shore station
==========================================

.. image:: ../../../doc/src/chapter-art/photorealistic/waiting-for-the-contact.svg
   :alt: The sensor and vehicle send four readings each. The buoy has all eight before the contact at 18 s.

You replace three slow acoustic transmissions with flashes of light. The
buoy gets the readings sooner. At 18 s, when the first contact with shore
opens, the two runs look identical. All eight readings are waiting in the
queue.

Did the change buy you anything? Compare the energy the seabed sensor spent
on its four readings. Keep the vehicle’s four acoustic transmissions in the
experiment so the two sources still compete for service.

Now check the battery of the passing autonomous underwater vehicle (AUV).
It uses the same acoustic modem in both runs. Could the sensor’s switch to
light change what the vehicle spends?

Two sources and one scheduled contact
--------------------------------------

Draw a line at 18 s on a timeline. To the left of the line, mark the
sampling times of the two sources.

* The fixed sensor (source 101) samples at **1, 5, 9 and 13 s**. Its
  optical window closes at 10 s. In ``HybridDtnPass`` it sends the
  first three by light and the last by sound. In ``AcousticOnlyDtnPass``
  the window opens after the run ends, so all four travel by sound.
* The vehicle (source 202) samples at **2.5, 7, 11.5 and 16 s** as it
  travels at 1.5 m/s along a survey line at a depth of 18 m. It sends
  all four readings by sound.

The two :ned:`MarineObservationSource` applications number their readings
independently. At the buoy :ned:`MarineDtnMultiBearerGateway` submits them to
:ned:`BundleProtocolAgent` for storage. When the contact opens,
:ned:`BundleUdpCla` carries the bundles to shore. Check that
:ned:`MarineDtnObservationSink` received four readings from **each** source
before comparing energy costs.

The buoy stores each reading in a bundle. Its contact with shore lasts
from 18 s up to 28 s. At one submission every 0.5 s, the eighth can
leave at **21.5 s**. Count seven gaps between eight starts. The last
submission still needs time to cross the link.

.. figure:: collection.svg
   :width: 100%
   :alt: Four sensor samples and four vehicle samples accumulate before 18 s. The eight bundled readings leave the buoy at half-second intervals from 18 to 21.5 s.

   The sampling times are identical in both runs. In the acoustic
   control, replace the three optical markers with acoustic ones.
   The contact still opens at 18 s. The drawing marks starts, so
   the distance between symbols does not represent packet length.

Run the comparison
------------------

Follow :doc:`/install` and load the OMNeT++, INET and ARDORA environments.
Start in ``showcases/maritimecapstone``. Use a fresh directory so the
analysis cannot pick up results from an earlier experiment. The tables
require Python 3. Add ``--plot-dir "$results/plots"`` to the analysis
command to generate figures with NumPy and Matplotlib.

.. code-block:: bash

   results=$(mktemp -d)
   echo "$results"
   for cfg in HybridDtnPass AcousticOnlyDtnPass; do
       ardora --release -u Cmdenv -c "$cfg" -r 0 --result-dir="$results" || break
   done
   python3 analyze_capstone.py "$results"

With INET's ``VisualizationOsg`` feature, add ``Capstone3d`` to the loop.
Then run ``ardora --release -u Qtenv -c Capstone3d -r 0`` to watch
the optical beams, acoustic wavefronts and the wait at the buoy.
Compare the same counters and energy measurements with ``HybridDtnPass``.

What changed while shore was out of reach?
-------------------------------------------

Check that the runs reached **34 s**. For each node the analysis
multiplies ``powerConsumption:timeavg`` at its energy storage module by
34 s. This includes idle listening after the last exchange. The table
covers underwater radios. It excludes propulsion and the shore link.

.. list-table::
   :header-rows: 1
   :widths: 26 14 14 16 15 15

   * - Configuration
     - DTN Admitted
     - Shore Unique
     - Sensor Energy (J)
     - AUV Energy (J)
     - Buoy Energy (J)
   * - ``HybridDtnPass``
     - 8
     - 8
     - 7.01
     - 10.47
     - 3.79
   * - ``AcousticOnlyDtnPass``
     - 8
     - 8
     - 12.31
     - 10.58
     - 5.38
   * - ``Capstone3d``
     - 8
     - 8
     - 7.01
     - 10.47
     - 3.79

.. figure:: energy_comparison.svg
   :width: 100%
   :alt: Over 34 seconds the hybrid policy uses 7.01 J at the sensor, 10.47 J at the vehicle and 3.79 J at the buoy. The acoustic control uses 12.31, 10.58 and 5.38 J.

   All eight readings reach shore in both cases. The sensor saves
   about **43%** of its radio energy. Look closely at the middle
   pair of bars. Why does the vehicle save anything at all?

The vehicle overhears acoustic traffic addressed to the buoy.
Its radio draws 0.30 W while receiving and 0.10 W when idle.
In the acoustic control it hears three extra bursts of 0.1784 s
each. Their additional cost is 3 × 0.1784 × (0.30 − 0.10) =
**0.10704 J**. Check the intervals at 0.30 W in the
``powerConsumption:vector`` trace for ``auv.energyStorage``. A change at one
transmitter can alter the energy cost at every listener within reach.

What about freshness? In the hybrid run the first reading reaches
shore at 18.00001181 s and the last at 21.50001173 s. Subtract the
sampling times of 1 and 16 s. The first is about **17 s old** and
the last only **5.5 s old**. To improve the first number, try moving
the contact earlier and check which later samples are ready in time.
To reduce energy, change the underwater link. The best change depends
on the question you ask.

The remainder of this chapter uses separate networks. The next two
experiments end at the buoy. Return to the observatory at the end
for a route that continues through a ground relay to shore.

Can the relay tell where it is?
--------------------------------

A vehicle at 90 m depth sends three readings toward a buoy. A relay
at 40 m depth could move each reading 50 m upward. In the first pair
of runs, depth-based routing makes that decision. The access method
changes between ``MultiHopFama`` and ``MultiHopTLohi``.

Now require a three-dimensional position. In ``MultiHopVbfLocalized``
four acoustic beacons help a stationary relay estimate its position.
The relay can forward only when its estimate places it inside the
allowed corridor toward the buoy. In ``MobileLocalizedVbf`` the relay
moves 1.5 m every second. By the fourth reply it has left the place
where it heard the first.

The moving case timestamps the ranges at their midpoints, compensates
for motion and combines fixes with dead reckoning. In
``MobileUncompensatedVbf`` all three aids are disabled together.
Before checking the buoy, look at ``estimateUnavailable`` at the
relay. A missing fix can prevent a transmission even on a clear channel.

.. code-block:: shell

   results=${results:-$(mktemp -d)}
   for cfg in MultiHopFama MultiHopTLohi MultiHopVbfLocalized \
              MobileLocalizedVbf MobileUncompensatedVbf; do
       ardora --release -u Cmdenv -c "$cfg" -r 0 --result-dir="$results" || break
   done
   python3 analyze_capstone.py "$results"

.. figure:: multihop_comparison.svg
   :alt: Four configurations deliver three of three readings. The moving relay without motion correction delivers zero of three.
   :width: 92%
   :align: center

   The static solver loses all three forwarding opportunities on the
   moving route. In the analysis table, the source still submits three
   packets and the relay submits zero. The comparison measures the
   three aids together. It cannot tell you which aid mattered most.

.. _capstone-motion-controls:

Which change restored forwarding?
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

Suppose your lab partner says the relay needed dead reckoning to
deliver the readings. The previous comparison cannot settle the
question. Keep the route and the four anchors fixed. Change the
estimator one setting at a time and look for the first run in which
the relay can forward.

* **Timestamping** assigns a time to each range. A midpoint timestamp
  alone does nothing to move a distance measurement to a new position.
* **Motion compensation** shifts the earlier distance constraints to a
  common instant. See the :doc:`virtual anchor construction
  </doc/src/users-guide/ch-underwater>` for a one-dimensional example.
* **Dead reckoning** predicts position from a previous fix and the
  displacement since that fix. Fusion combines that prediction with
  a new fix. This estimator requires motion compensation for fusion.

Run these cases from ``showcases/maritimecapstone``. The parent
configuration already connects the estimator to the mobility model.
Leave that connection in place throughout.

.. code-block:: bash

   trials=$(mktemp -d)
   for stamp in false true; do
       for mode in static compensated fused; do
           motion=true
           fusion=false
           if [ "$mode" = static ]; then motion=false; fi
           if [ "$mode" = fused ]; then fusion=true; fi
           dir="$trials/$stamp-$mode"
           ardora --release -u Cmdenv -c MobileLocalizedVbf -r 0 --result-dir="$dir" \
               "--*.relay.endpoint.timestampAtMidpoint=$stamp" \
               "--*.relay.estimator.motionCompensation=$motion" \
               "--*.relay.estimator.deadReckoningFusion=$fusion" || exit 1
           echo "$stamp $mode"
           grep -E 'relay.app\[0\] (estimateUnavailable|relaySubmitted) |buoy.app\[0\] sinkUnique ' "$dir"/*.sca
       done
   done

.. list-table:: Unique readings at the buoy out of three offered in 22 s
   :header-rows: 1

   * - Treatment of motion
     - Request-end timestamp
     - Midpoint timestamp
   * - Assume one fixed position
     - 0
     - 0
   * - Compensate for displacement
     - 3
     - 3
   * - Compensate and fuse
     - 3
     - 3

Read down the first column of results. Compensation alone restores
all three forwarding opportunities. In the first row the relay
records ``estimateUnavailable = 3``. The vehicle moves at 1.5 m/s
and the solver allows a root-mean-square range mismatch of only
0.25 m. A single stationary position fits these successive ranges
poorly.

Reading across, neither timestamp changes the **count** on this
route. To test position accuracy, compare errors at the same instant
on the true track. Three deliveries leave no room for that count to
improve, even if a better fix places the relay closer to its true
position.

.. video:: maritimecapstone-packets.mp4
   :width: 100%
   :align: center

``MobileLocalizedVbf``, run 0. Follow the three observations through the
moving relay. The first hop gets longer and the second gets shorter.
Ranging exchanges are omitted.

.. video:: capstone-3d.mp4
   :width: 100%
   :align: center

In the Qtenv 3D view of ``MobileLocalized3d``, find the four anchors at
different positions and depths. Violet marks show where the moving relay
estimates it is. Follow the turquoise acoustic wavefronts as HH-VBF forwards
the packet toward the buoy.

What if three sensors speak at once?
-------------------------------------

In :ned:`MaritimeCapstoneContention`, three sources at 90 m depth
each send at 1, 7 and 13 s. This is a deliberately difficult schedule.
A common clock can keep placing competing transmissions together.

* **Immediate transmission** leaves all three bursts overlapping at
  the relay.
* **Slotted FAMA** usually reserves the channel with a request and
  a clearance. These frames are broadcasts. With ``allowBroadcast``
  enabled they bypass that exchange, so starting on a slot boundary
  does nothing to separate them.
* **T-Lohi** uses short tones to contend before sending the longer
  packets. Distinct pilot frequencies let the contenders detect
  competition and back off. The cost is extra signalling and waiting.

.. code-block:: shell

   results=${results:-$(mktemp -d)}
   for cfg in ContentionUnscheduled ContentionFama ContentionTLohi; do
       ardora --release -u Cmdenv -c "$cfg" -r 0 --result-dir="$results" || break
   done
   python3 analyze_capstone.py "$results"

.. figure:: contention_comparison.svg
   :alt: The buoy receives zero of nine readings with immediate transmission and broadcast FAMA, and nine of nine with tone contention.
   :width: 90%
   :align: center

   Compare relay submissions with buoy deliveries. In the two
   zero-delivery runs the relay never forwards. Staggering the
   sampling times would test how much the result depends on synchrony.

Follow the first contention round
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

At 1 s three sensors start together. Five stations have assigned
pilot bands, but the relay and buoy have nothing to send yet.
Use the :ref:`pilot diagram <ug:tone-round>` to predict how many
**other** pilots each source should hear. Read the recorded vectors
from the directory created above.

.. code-block:: sh

   awk '$1=="vector" && $4~/^(detectedContenders|backoffSlots):vector$/ {v[$2]=$3 " " $4}
        $1 in v && $3<=4.2 {print $3, v[$1], $4}' "$results/ContentionTLohi-#0.vec"

At 1.105 s each source reports two contenders. With two detected
peers the model draws uniformly from one to six slots to skip.
A draws five, B six and C one. With one-second slots C skips 2 s
and tries again at 3 s. This time it hears no competitor and starts
sending data at 3.105 s. The relay takes its turn at 4 s.

Those draws explain this run. Pilot separation lets a listener
distinguish contenders. Random backoff separates their next attempts.
A second run with different draws could still have a tie.

.. video:: mac-contention.mp4
   :width: 100%
   :align: center

Synchronized animation comparing ``ContentionUnscheduled`` (0/9),
``ContentionFama`` (0/9), and ``ContentionTLohi`` (9/9 resolved via
distinct-frequency pilot tones).

Smart Ocean Observatory
-----------------------

The seabed sensor and a mobile AUV send six observations through a buoy.
Five take a coastal link. The oldest waits for an allocated satellite
transfer and arrives last. A ground relay stores both streams until
the scheduled contact with shore.

.. figure:: ../report/path.svg
   :alt: Sensor and vehicle reach the buoy. Coastal and satellite services feed a ground relay that stores readings for the next shore contact.
   :width: 100%
   :align: center

   The gateway chooses a service for each record. The shore sink checks
   its original source, sequence number and age.

From ``showcases/maritimecapstone``, run the paired controls with the
release library and the OMNeT++, INET and ARDORA environments loaded.

.. code-block:: shell

   out=$(mktemp -d)
   python3 observatory.py --run "$out/runs"

Open the :download:`illustrated report <../report/index.html>` for the
recorded example, or load ``Observatory.json`` from the run directory in
the :download:`interactive replay <../replay.html>`. Compare ``Waves`` with
``WaveFallback`` to see when acoustic transmission recovers a missed optical
observation and how much additional energy the radios draw.

Eight paired maritime missions
------------------------------

Open the :download:`illustrated mission report <../missions/index.html>`
or its :download:`print edition <../missions/report.pdf>`. The
:download:`interactive comparison <../missions/compare.html>`
includes all eight pairs. In the storm pair, follow the first seabed record at 64 s, then compare
the vehicle's transmission at 71 s during the acoustic noise pulse.

To reproduce the eight pairs from ``showcases/maritimecapstone/missions``,
load the OMNeT++, INET and ARDORA environments as in :doc:`/install`.

.. code-block:: shell

   out=$(mktemp -d)
   python3 run.py --run "$out/runs" --report "$out/report"

Open ``runs/compare.html`` and load ``runs/missions.json`` to select
any pair. The source and buoy trajectories are reconstructed from the
configuration. Packet arrivals and battery levels come from the
simulation records.

Related guides
--------------

- :doc:`Maritime Seabed-to-Shore Tutorial </tutorials/maritime/doc/index>`
- :doc:`Maritime Learning Map, Model Decision Matrix & Glossary </tutorials/maritime/doc/learning-map>`
- :doc:`Interactive Maritime Physics Explorer </tutorials/maritime/doc/explorer>`
- :doc:`VDE-SAT LEO Constellation Pass Handover </showcases/vdes/constellation/doc/index>`

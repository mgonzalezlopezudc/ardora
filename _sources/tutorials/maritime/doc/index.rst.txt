Maritime Seabed-to-Shore Tutorial
=================================

.. image:: ../../../images/brand/ARDORA-emblem.svg
   :align: right
   :width: 128px
   :alt: ARDORA

Three temperature readings leave a seabed sensor. The buoy receives
all three, yet the operator ashore may see only two. Can you tell where
the third reading went?

Follow the readings through five configurations. Run each baseline
first, then change one part of the network and check the result.

1. **Send three packets to a buoy.** Predict when the last bit of each
   packet will arrive.
2. **Forward the readings to shore.** Slow down the buoy and find out
   which counter records a reading that expires in its queue.
3. **Choose between light and sound.** Deliver the same readings with
   two different transmission policies and compare battery use.
4. **Wait for a connection to shore.** Let the buoy store the readings
   until it can send them. Decide which ones are still fresh on arrival.
5. **Watch the exchange in 3D.** Compare the recorded results with
   Step 4 to check whether adding the visualizer changed them.

.. figure:: tutorial-progression.svg
   :width: 100%
   :align: center

   Architecture progression across the five tutorial steps—from a single
   acoustic link to hybrid optical/acoustic energy accounting, BPv7 storage,
   and live 3D OpenSceneGraph visualization.

.. figure:: tutorial-scenarios.svg
   :width: 100%
   :align: center
   :alt: Five-panel scenario diagram showing the physical nodes, distances, depths, optical cone, DTN contact window, and 3D observer across Steps 1 to 5.

   Physical scenario evolution across Steps 1–5. Steps 1–2 use a 25 m diagonal
   acoustic link (sensor at z = −15 m, buoy at x = 20 m); Step 3 shifts both
   nodes to 10 m horizontal spacing at z = −5 m so they face each other inside
   the 20° blue-green optical cone; Steps 4–5 keep that underwater leg and add
   a scheduled [10 s, 14 s) BPv7 contact and an observer-only 3D scene.

**How this tutorial is organized.** First, save all five baseline runs into a
single temporary directory so every later exercise can compare against an
unchanged control. Then work through Steps 1–5 in order—each step adds one
new layer and pairs a baseline check with a one-parameter experiment. Finish
with the five-stage packet-drop debugging checklist and the automated
verification script before choosing your next guide.

The network definitions, settings and interface configuration are in
``tutorials/maritime/MaritimeTutorial.ned``, ``omnetpp.ini`` and
``interfaces.xml``, respectively. The examples below show excerpts from
those files. You can run them without editing anything.

Use the :doc:`physics explorer <explorer>` to try a calculation in your
browser or the :doc:`learning map <learning-map>` to choose a model and
look up terms. For more practice, try the :doc:`three one-hour labs <labs>`
or apply the same comparisons to an :doc:`autonomous survey <autonomous-survey>`.

.. toctree::
   :maxdepth: 1
   :hidden:

   learning-map
   explorer
   labs
   autonomous-survey

Save the baseline runs
----------------------

Follow :doc:`/install` for a release build. Step 5 and the full tutorial
check require INET's ``VisualizationOsg`` feature. If you built without
it, remove ``Step5`` from the loop and work through Steps 1 to 4.

Start Bash in the ARDORA root with OMNeT++ and INET loaded. Keep this
shell open. The loop prints the path to a temporary directory, and the
later commands use ``$results`` to find each baseline there.

.. code-block:: bash

   source ./setenv
   cd tutorials/maritime
   results=$(mktemp -d)
   echo "$results"
   for step in Step1 Step2 Step3 Step4 Step5; do
       ardora --release -u Cmdenv -c "$step" -r 0 --result-dir="$results/$step" || break
   done

For just the acoustic link, keep only ``Step1`` in the loop. If you have
3D support, you can also open Step 5 in Qtenv. This command saves its
output separately so you can still compare the original runs.

.. code-block:: bash

   ardora --release -u Qtenv -c Step5 -r 0 --result-dir="$results/view"

Check that the loop produced a results directory for each step you
selected. If it stopped early, look for the first error in the terminal.

Step 1: Two-Node Acoustic Link
------------------------------

The sensor sits 15 m below the surface and the buoy is 20 m away
horizontally. The sound travels along the diagonal, so the distance is
25 m. At 1,500 m/s that takes about 16.7 ms. Should you expect the
application to receive each 48-byte UDP datagram that quickly?

:ned:`Step1AcousticLink` in ``MaritimeTutorial.ned`` connects two `StandardHost <https://inet.omnetpp.org/docs/4.7/api/types/inet.node.inet.StandardHost.html>`__
nodes through :ned:`AcousticRadioMedium` using :ned:`AcousticInterface` (10 kbps) and
`GlobalArp <https://inet.omnetpp.org/docs/4.7/api/types/inet.networklayer.arp.ipv4.GlobalArp.html>`__:

.. code-block:: ini

   [Config Step1]
   network = Step1AcousticLink
   sim-time-limit = 12s

   *.sensor.numWlanInterfaces = 1
   *.buoy.numWlanInterfaces = 1
   **.wlan[0].typename = "AcousticInterface"
   **.wlan[0].bitrate = 10kbps
   **.wlan[0].radio.radioMediumModule = "acousticMedium"
   **.wlan[0].radio.receiver.analogModel.defaultSensitivity = -130dBm

Read the buoy's packet count and mean delay from
``$results/Step1/Step1-#0.sca``. Expect **3 packets** and a mean of
**0.2055 s**. Only 16.7 ms of that delay comes from propagation. The
modem spends about 188.8 ms sending the complete frame.

.. code-block:: bash

   awk '/buoy.app\[0\] packetReceived:count / {print $NF, "received"}
        /buoy.app\[0\] endToEndDelay:histogram/ {delay=1}
        delay && /^field mean / {print $3, "s"; delay=0}' "$results"/Step1/*.sca

.. admonition:: Will the packets arrive later or disappear?

   1. Move the surface buoy 3 km away and compare the mean end-to-end delay:

      .. code-block:: shell

         ardora --release -u Cmdenv -c Step1 -r 0 --result-dir="$results/distant" \
           '--*.buoy.mobility.initialX=3000m'

      **Expected result:** ``packetReceived:count = 3`` and
      ``endToEndDelay:histogram`` mean jumps to ``2.1888 s`` (+1.983 s of
      underwater acoustic propagation delay at 1500 m/s).

   2. Keep the distance fixed and raise the minimum received power to ``-80 dBm``:

      .. code-block:: shell

         ardora --release -u Cmdenv -c Step1 -r 0 --result-dir="$results/cutoff" \
           '--*.buoy.mobility.initialX=3000m' \
           '--**.wlan[0].radio.receiver.analogModel.defaultSensitivity=-80dBm'

      **Expected result:** ``packetReceived:count = 0`` because geometric
      spreading and Thorp absorption push received power below ``-80 dBm``.
      Use the :doc:`Interactive Maritime Physics Explorer <explorer>` to explore
      how distance changes transmission loss.

---

Step 2: Structured Observation Gateway to Shore
-----------------------------------------------

The buoy now sends a new packet to shore. To recognize the same reading
in both packets, follow its source ID and sequence number.

:ned:`Step2GatewayToShore` adds a 100 Mbps
`EthernetLink <https://inet.omnetpp.org/docs/4.7/api/types/inet.node.ethernet.EthernetLink.html>`__
between ``buoy`` and ``shore``. Follow one reading through three applications.

- :ned:`MarineObservationSource` on ``sensor`` sends ``"temp=12.4C"`` at
  1, 4 and 7 s. All three readings have ``sourceId = 42``.
- :ned:`MarineObservationGateway` on ``buoy`` holds up to 16 records in
  a first-in, first-out queue. It spaces transmissions by at least 0.5 s
  and applies a 20 s age limit.
- :ned:`MarineObservationSink` on ``shore`` counts each
  ``(sourceId, sequence)`` pair once.

Check ``$results/Step2/Step2-#0.sca``. Each reading contains 10 bytes,
so ``shore.app[0]`` should report ``unique = 3`` and ``uniquePayloadBytes = 30``.

.. admonition:: Can the buoy keep up?

   Keep the 3 s sampling interval. Space transmissions 5 s apart and
   lower the age limit to 2 s. Where would you expect to see a loss?

   .. code-block:: shell

      ardora --release -u Cmdenv -c Step2 -r 0 --result-dir="$results/queue" \
        '--*.buoy.app[0].serviceInterval=5s' \
        '--*.buoy.app[0].maxRecordAge=2s'

   **Expected result:** ``buoy.app[0] expiredInQueue = 1``,
   ``shore.app[0] unique = 2``, and ``uniquePayloadBytes = 20``. One observation
   waited longer than its freshness budget in the buoy FIFO and was dropped
   before shore transmission.

   .. code-block:: bash

      grep -E 'expiredInQueue |unique |uniquePayloadBytes ' "$results"/{Step2,queue}/*.sca

---

Step 3: Compare battery use with light and sound
------------------------------------------------

Steps 1 and 2 placed the sensor 25 m diagonally below the surface buoy. To test
a directional blue-green optical link alongside acoustics, Step 3 moves both
nodes to the same depth (z = −5 m), 10 m apart, facing each other inside a 20°
beam cone.

Can you deliver all three readings with less energy? Give the
sensor an optical interface (``wlan[0]``) and an acoustic modem
(``wlan[1]``). Check which one it uses for each reading, then compare
the energy left in each battery with an acoustic-only run.

:ned:`Step3HybridOpticalAcoustic` adds :ned:`OpticalRadioMedium` (520 nm, 20° beam
half-angle) and places ``sensor`` and ``buoy`` 10 m apart facing each other at
z = -5 m:

- **Adaptive selection:** ``opticalAvailability = "0s 6s"`` keeps the optical
  link open for the first two observations (t = 1 s and t = 4 s) and closes it
  before the third (t = 7 s). With ``bearerSelectionMode = "adaptive"`` and
  ``bearerUtilityMetric = "energy"``, the source prefers optical when available
  and automatically falls back to acoustic for the third record.
- **Physical radio energy:** Both ``sensor`` and ``buoy`` mount
  `SimpleEpEnergyStorage <https://inet.omnetpp.org/docs/4.7/api/types/inet.power.storage.SimpleEpEnergyStorage.html>`__ (1000 J) and `StateBasedEpEnergyConsumer <https://inet.omnetpp.org/docs/4.7/api/types/inet.physicallayer.wireless.common.energyconsumer.StateBasedEpEnergyConsumer.html>`__ on both
  transceivers (optical TX 2.5 W / idle 0.05 W; acoustic TX 10.0 W / idle
  0.10 W). Notice that :ned:`OpticalInterface` explicitly sets
  ``energySourceModule = "^.energyStorage"`` so its consumer draws from the
  host battery.

**What to check:** All 3 records still reach ``shore.app[0]`` (``unique = 3``),
while ``$results/Step3/Step3-#0.sca`` records residual battery energy:
``sensor.energyStorage residualEnergyCapacity:last ≈ 997.17 J`` (2.83 J
consumed) and ``buoy.energyStorage residualEnergyCapacity:last ≈ 999.17 J``
(0.83 J consumed).

.. admonition:: How much energy did the optical link save?

   Force all three observations onto the acoustic modem by moving the optical
   availability window past ``sim-time-limit``:

   .. code-block:: shell

      ardora --release -u Cmdenv -c Step3 -r 0 --result-dir="$results/acoustic" \
        --'*.sensor.app[0].opticalAvailability="40s 41s"'

   Check ``unique = 3`` first so you know both runs delivered the exact same
   workload. Subtracting the final battery energy from the initial 1,000 J
   gives the energy cost of each policy:

   .. list-table::
      :header-rows: 1
      :widths: 28 24 24 24

      * - Node (initial 1,000 J)
        - Hybrid (2 optical + 1 acoustic)
        - Acoustic only (3 acoustic)
        - Optical savings
      * - ``sensor.energyStorage``
        - 997.17 J left (**2.83 J** used)
        - 993.67 J left (**6.33 J** used)
        - **3.50 J** (−55%)
      * - ``buoy.energyStorage``
        - 999.17 J left (**0.83 J** used)
        - 998.82 J left (**1.18 J** used)
        - **0.35 J** (−30%)

   These savings depend on the configured power levels and the 10 m
   alignment. Try the comparison again if you change the geometry.

   .. code-block:: bash

      grep -E 'residualEnergyCapacity:last |shore.app\[0\] unique ' "$results"/{Step3,acoustic}/*.sca

---

.. _step-4-delay-tolerant-custody-delivery-bpv7:

Step 4: Scheduled Bundle Delivery (BPv7)
----------------------------------------------

Step 3 assumed the buoy could reach shore immediately over Ethernet. Step 4
keeps the same hybrid optical/acoustic underwater leg from Step 3, but closes
direct shore connectivity so the buoy must store each reading until a scheduled
contact opens.

The sensor still takes readings at 1, 4 and 7 s. The buoy cannot send
anything to shore until 10 s. By then the oldest reading is already
9 s old. Would you still use it?

The buoy now stores each observation in a Bundle Protocol version 7
(BPv7) message called a **bundle**. This form of delay-tolerant networking
(DTN) separates accepting a reading from sending it over the next link.

:ned:`Step4DtnScheduledDelivery` upgrades ``buoy`` to :ned:`TutorialDtnBuoy` and
``shore`` to :ned:`TutorialDtnShore`:

- ``buoy.app[0]`` uses :ned:`MarineDtnMultiBearerGateway` with
  ``exactRecordSelection = true`` and ``bearerSelectionMode = "adaptive"``,
  unified across UDP, VDE-TER, and DTN.
- Direct UDP and VDE-TER windows are closed during ``[0, 20s)``, while
  ``dtnAvailability = "0s 20s"`` admits observations into the local
  :ned:`BundleProtocolAgent`.
- The agent retains the bundles in ``BundleStore``. At 10 s the contact
  ``"0 10.0 14.0"`` opens. The UDP adapter ``buoy.app[1]`` submits one
  bundle per second at 10, 11 and 12 s. The receiver ``shore.app[0]``
  passes incoming bundles to ``shore.agent``. The observation sink
  ``shore.app[1]`` checks each record's original creation time.

**What to check:** ``$results/Step4/Step4-#0.sca`` records
``buoy.app[0] dtnAdmitted = 3``, ``buoy.app[1] submitted = 3`` and
``shore.app[1] unique = 3``. Each count measures a different event.

.. admonition:: Which reading expires at shore?

   Tighten the shore sink's ``maxRecordAge`` to 8 s while the DTN contact still
   opens at t = 10 s:

   .. code-block:: shell

      ardora --release -u Cmdenv -c Step4 -r 0 --result-dir="$results/expiry" \
        '--*.shore.app[1].maxRecordAge=8s'

   **Expected result:** The buoy still admits all three bundles
   (``buoy.app[0] dtnAdmitted = 3``), but at the shore sink
   ``shore.app[1] unique = 2`` and ``expiredAtDestination = 1``. Record 0
   (created at t = 1 s, age ~9 s at delivery) exceeds the 8 s
   freshness threshold, while records 1 (t = 4 s) and 2
   (t = 7 s) arrive fresh.

   The first record reaches shore at 10.0010116 s, so its age is
   9.0010116 s. Setting the limit to that exact age still rejects it.
   Increasing the limit by one simulation tick (1 ns) admits it.

   .. code-block:: bash

      grep -E 'dtnAdmitted |buoy.app\[1\] submitted |unique |expiredAtDestination ' \
          "$results"/{Step4,expiry}/*.sca

---

Step 5: Live 3D Visualization in OpenSceneGraph
-----------------------------------------------

Open the Step 5 Qtenv run from the start of the tutorial. Watch how
the buoy holds the first two readings while the sensor prepares to
send the third. Then compare the counters with Step 4.

:ned:`Step5Osg3dVisualization` adds :ned:`MaritimeOsgVisualizer` with all three
overlays enabled:

.. code-block:: ini

   [Config Step5]
   extends = Step4
   network = Step5Osg3dVisualization

   *.visualizer.radioMediumModule = "^.acousticMedium"
   *.visualizer.opticalMediumModule = "^.opticalMedium"
   *.visualizer.opticalBeamHalfAngle = 20deg
   *.visualizer.opticalBeamLength = 12m
   *.visualizer.opticalBeamPersistence = 1.5s
   *.visualizer.displayDtnTransfers = true
   *.visualizer.dtnTransferPersistence = 3.5s

When launched in Qtenv (switch to the **3D scene** tab):

- At **t = 1 s** and **t = 4 s**, translucent **blue-green optical beam cones**
  flash from ``sensor`` toward ``buoy`` as records 0 and 1 use the optical leg,
  while an **amber storage ring** pulses around ``buoy`` as :ned:`BundleProtocolAgent`
  retains the bundles. The legend calls this overlay ``DTN CUSTODY``.
  Check the sink's counters to confirm delivery.
- At **t = 7 s**, after the optical window closes, an expanding **turquoise
  acoustic wavefront** (clipped at the sea surface) carries record 2 from
  ``sensor`` to ``buoy``.
- At **t = 10 s**, when the scheduled DTN contact opens, elevated **amber-gold
  parabolic transfer arcs** bridge ``buoy`` to ``shore`` during bundle forwarding.

Compare admissions, adapter submissions, unique deliveries and final battery
energy in the two baseline runs. The following Bash commands remove the
different network names before comparing the selected scalar rows.

.. code-block:: bash

   for step in Step4 Step5; do
       awk '$1=="scalar" && ($3=="dtnAdmitted" || $3=="unique" ||
            $3=="residualEnergyCapacity:last" || ($2 ~ /buoy\.app\[1\]$/ && $3=="submitted")) {
            sub(/^[^.]+\./, "", $2); print $2, $3, $4
       }' "$results/$step/$step-#0.sca" | sort | tee "$results/$step.txt"
   done
   diff -u "$results/Step4.txt" "$results/Step5.txt"

Expect five rows per run and an empty diff. Agreement covers these values
for run 0. Packet timing requires a separate event or vector comparison.

---

How to Debug a Dropped Maritime Packet
--------------------------------------

.. figure:: debug-funnel.svg
   :width: 100%
   :align: center

   Five-stage bottom-up diagnostic flow for locating dropped maritime packets
   across PHY, MAC, IPv4/ARP, gateway freshness, and DTN storage layers.

If a reading goes missing, rerun the case in Cmdenv with
``--cmdenv-express-mode=false`` to see individual events. Follow one
reading and stop at the first stage where it disappears.

1. **PHY sensitivity & SNIR:** Check whether the receiver's
   ``defaultSensitivity`` (acoustic) or ``sensitivity`` (optical) is tighter
   than the received power, or whether ``mediumLimitCache.maxTransmissionDuration``
   is shorter than the slow acoustic frame airtime. For optical links, verify
   both nodes' ``initialHeading``/orientation keep the partner inside
   ``beamHalfAngle`` and ``fieldOfViewHalfAngle`` and beyond ``minimumDistance``.
2. **MAC deferral, contention, or broadcast support:** Check MAC drop counters
   and queue overflow scalars. Long acoustic propagation delays amplify
   hidden-terminal collisions in ALOHA; switch to :ned:`AcousticToneAccessMac`
   (T-Lohi) or :ned:`AcousticFamaMac` (Slotted FAMA) for contested channels.
3. **IPv4 MTU & ARP:** Acoustic and optical links often configure small MTUs
   (e.g., ``100B``–``256B``). Ensure ``egressIpv4Mtu`` and payload sizes fit
   without unexpected fragmentation, and verify `GlobalArp <https://inet.omnetpp.org/docs/4.7/api/types/inet.networklayer.arp.ipv4.GlobalArp.html>`__ or static routes
   match ``interfaces.xml``.
4. **Gateway queue & freshness:** Inspect ``expiredOnArrival``,
   ``expiredInQueue``, ``overflow``, and ``admissionRefused`` on
   :ned:`MarineObservationGateway` / :ned:`MarineDtnMultiBearerGateway`.
5. **DTN contact and storage:** On :ned:`BundleProtocolAgent` and :ned:`BundleUdpCla` /
   :ned:`BundleTcpCla`, verify ``contacts`` overlap ``sim-time-limit``, EIDs
   (``dtn://...``) match ``routes`` and ``localServiceEids``, and
   ``maxRecordAge`` at the sink accommodates the scheduled contact delay.

Check all five steps
--------------------

Before running the automated checker, confirm that you can answer the core
question from each step:

.. list-table:: Quick checkpoint across the five tutorial steps
   :header-rows: 1
   :widths: 14 34 26 26

   * - Step
     - Baseline outcome
     - Variation tested
     - Key lesson
   * - **Step 1**
     - 3 packets, mean 0.2055 s
     - 3 km range / −80 dBm cutoff
     - Frame airtime (188.8 ms) dominates short acoustic links; sensitivity cuts off 3 km
   * - **Step 2**
     - ``unique = 3`` (30 B)
     - 5 s spacing, 2 s max age
     - ``expiredInQueue = 1`` catches a stalled gateway queue
   * - **Step 3**
     - 3 delivered, 2.83 J sensor
     - Acoustic-only (6.33 J sensor)
     - Short-range optics cut sensor drain by 3.50 J for the same workload
   * - **Step 4**
     - ``dtnAdmitted = 3``, ``unique = 3``
     - 8 s sink ``maxRecordAge``
     - ``expiredAtDestination = 1`` (record 0 is 9.001 s old at 10 s contact)
   * - **Step 5**
     - Identical scalar diff vs. Step 4
     - Live 3D OSG overlays
     - Visualization is strictly observer-only and leaves simulation outcomes invariant

To verify every baseline and its variations, open a separate shell in
the ARDORA root with the OMNeT++, INET and ARDORA environments loaded.
This check includes the 3D configuration.

.. code-block:: shell

   python3 tests/maritime/maritime.py tutorial --mode release

The output includes the simulation commands, logs, scalar and vector results
and CSV exports. A failure identifies the affected run directory. Continue
with the :doc:`maritime learning path </showcases/maritime/index>` for checked
navigation and cooperative fleet experiments. The runner guide
``tests/maritime/README.md`` gives the commands and the study-specific source
and checker paths.

Next Steps
----------

Now that you have traced a seabed reading end to end, continue along the
learning path that matches your goal:

- Read the :doc:`User’s Guide overview </doc/src/users-guide/ch-maritime>` for
  worked protocol traces across AIS, VDES, acoustics, optics, JANUS, routing,
  BPv7 DTN, and multi-bearer gateways.
- Apply the same control-versus-variant workflow to moving AUVs and fleets in
  the :doc:`autonomous survey tutorial <autonomous-survey>`.
- Browse the :doc:`Maritime Learning Map, Model Decision Matrix & Glossary <learning-map>`
  to choose the right MAC, routing, channel, and backhaul models for your own
  scenario.
- Experiment with live link-budget and DBR formulas in the
  :doc:`Interactive Maritime Physics Explorer <explorer>`.
- Explore 3D underwater wavefronts and moving AUVs in
  :doc:`Ocean survey in OpenSceneGraph </showcases/maritime-osg-underwater/doc/index>`.
- Explore 3D coastal VDES/AIS/satellite links in
  :doc:`North Light in OpenSceneGraph </showcases/maritime-osg-vdes/doc/index>`.
- Explore multi-satellite LEO VDE-SAT pass handovers in
  :doc:`VDE-SAT LEO Constellation Pass Handover </showcases/vdes/constellation/doc/index>`.
- Compare full multi-bearer policies (UDP, VDE-TER, VDE-SAT) with grounded
  energy in ``showcases/maritimegatewayvde/adaptive/energy.ini``.

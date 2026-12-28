Follow a reading from seabed to shore
=====================================

.. image:: ../../../doc/src/chapter-art/photorealistic/the-missing-reading.svg
   :alt: The buoy receives three readings. Just two appear at shore. Where did the other one go?

A sensor on the seabed sends three temperature readings by sound. A
buoy receives all three and forwards them over a separate link to
shore. In one run the laboratory gets the first and third readings.
The second is missing. Where would you put a probe to find out why?

Start with what the two receivers tell us. If the buoy has the second
reading, changes to underwater propagation cannot recover it for the
laboratory. We need to know what happened between reception at the
buoy and delivery ashore. The buoy is a **gateway**. It accepts a
reading on one network and can hold it before sending on another.

Build up the experiment in five steps. Before each run write down
the event you expect to see, the node where it should happen and the
time you expect it. Keep the same log as the path grows.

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

.. figure:: tutorial-scenarios.svg
   :width: 100%
   :align: center
   :alt: Five-panel scenario diagram showing the physical nodes, distances, depths, optical cone, DTN contact window, and 3D observer across Steps 1 to 5.

   In Steps 1 and 2, the sensor is 15 m deep and the buoy is 20 m
   away horizontally. Step 3 puts both ends at 5 m depth, 10 m
   apart with an optical beam half-angle of 20°. Find the contact from 10 s
   up to 14 s in Step 4. Step 5 adds a 3D view of the same exchange.

Two clocks for one reading
---------------------------

Draw a row for each sample. Leave space for the sampling time, arrival
at the buoy, departure from the buoy and arrival at shore. When an event
is missing, leave its cell blank. A zero would put it at the very start
of the simulation.

The **link clock** starts when the first bit leaves the sensor. In
the first panel of the figure the straight path is
:math:`\sqrt{15^2+20^2}=25` m. At 1,500 m/s the leading edge reaches
the buoy 16.7 ms later. The modem is still sending. To predict the
arrival of the complete frame, add its airtime once. Revisit the
:doc:`cross-section of the mooring </doc/src/users-guide/at-sea>` if
you want to move the buoy.

The **age of the reading** starts at sampling. Subtract the sampling
time from any later entry in the row to obtain the age at that point.
From Step 2 onwards, use the source and sequence number to match events.
The gateway builds a new datagram but preserves the sampling time.

The five networks in ARDORA
----------------------------

Compare each change with its own step's baseline. Moving from Step 2
to Step 3 changes both the equipment and the positions. To isolate
the cost of using light, keep the Step 3 geometry and change only
the transmission policy.

The network definitions, settings and interface configuration are in
``tutorials/maritime/MaritimeTutorial.ned``, ``omnetpp.ini`` and
``interfaces.xml``, respectively. The examples below show excerpts from
those files. You can run them without editing anything.

Use the :doc:`physics explorer <explorer>` to try a calculation in your
browser or the :doc:`learning map <learning-map>` to choose a model and
look up terms. For more practice, try the :doc:`three one-hour labs <labs>`
or apply the same comparisons to an :doc:`autonomous survey <autonomous-survey>`.

Reading the event log, scalars and vectors
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

A **configuration** names the experiment. A **run number** selects
one combination of parameters and random seed within it. Keep run 0
for every comparison here. The terminal program (``Cmdenv``) and
the graphical interface (``Qtenv``) run the same model. In a name such
as ``buoy.app[0]``, the dot takes you inside the buoy and the index
selects its first application. The next one is ``buoy.app[1]``.

Look in each results directory for two complementary records. The
``.sca`` file gives summaries such as the number of readings accepted.
The ``.vec`` file records how quantities such as radio power change
over time. When a count surprises you, rerun with
``--cmdenv-express-mode=false`` to see the events in order.
The commands below use Bash, ``awk`` and ``grep`` to read the summaries.

Save the baseline runs
----------------------

Follow :doc:`/install` for a release build. Step 5 and the full tutorial
check require INET's ``VisualizationOsg`` feature. If you built without
it, remove ``Step5`` from the loop and work through Steps 1 to 4.

Start Bash in the ARDORA root. Keep this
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

Step 1. Time a single hop
------------------------------

The sensor sits 15 m below the surface and the buoy is 20 m away
horizontally. The sound travels along the diagonal, so the distance is
25 m. At 1,500 m/s that takes about 16.7 ms. How much longer must
the buoy wait for all 48 bytes of application data?

:ned:`Step1AcousticLink` in ``MaritimeTutorial.ned`` connects two `StandardHost <https://inet.omnetpp.org/docs/4.8/api/types/inet.node.inet.StandardHost.html>`__
nodes through :ned:`AcousticRadioMedium` using :ned:`AcousticInterface` (10 kbps) and
`GlobalArp <https://inet.omnetpp.org/docs/4.8/api/types/inet.networklayer.arp.ipv4.GlobalArp.html>`__:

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

The sensor hands 48 bytes to UDP. The headers from UDP down to the
modem add :doc:`63 bytes </doc/src/users-guide/ch-maritime>`. Sending
all 111 bytes at 10,000 bit/s takes 88.8 ms. Add the 100 ms preamble
to get **188.8 ms of airtime**. The first and last bits each take
16.7 ms to reach the buoy, so the last bit arrives 205.5 ms after
transmission starts.

Check the buoy's packet count and mean delay in
``$results/Step1/Step1-#0.sca``. Expect **3 packets** and **0.2055 s**.

.. code-block:: bash

   awk '/buoy.app\[0\] packetReceived:count / {print $NF, "received"}
        /buoy.app\[0\] endToEndDelay:histogram/ {delay=1}
        delay && /^field mean / {print $3, "s"; delay=0}' "$results"/Step1/*.sca

.. admonition:: Which saves more time, moving closer or sending faster?

   Run each change separately. The first puts the buoy directly above
   the sensor. The second keeps the diagonal path and doubles the rate.

   .. code-block:: bash

      ardora --release -u Cmdenv -c Step1 -r 0 --result-dir="$results/overhead" \
        '--*.buoy.mobility.initialX=0m'
      ardora --release -u Cmdenv -c Step1 -r 0 --result-dir="$results/fast" \
        '--**.wlan[0].bitrate=20kbps'

   Repeat the ``awk`` command with ``overhead`` and ``fast`` in place of
   ``Step1`` in the path. Both runs deliver three packets. Moving saves
   10 m of travel, giving **198.8 ms** mean delay. Doubling the rate
   halves the 88.8 ms of frame bits but leaves the 100 ms preamble
   intact, giving **161.1 ms**. At a much longer range the balance
   can change.

.. admonition:: Will the packets arrive later or disappear?

   1. Move the buoy 3 km horizontally from the sensor. Predict the
      new delay before running the command.

      .. code-block:: shell

         ardora --release -u Cmdenv -c Step1 -r 0 --result-dir="$results/distant" \
           '--*.buoy.mobility.initialX=3000m'

      All three packets arrive. Sound now takes about 2 s to reach
      the buoy. The frame still occupies 0.1888 s, giving a mean
      delay of **2.1888 s**.

   2. Keep that distance and raise the receiver threshold to −80 dBm.

      .. code-block:: shell

         ardora --release -u Cmdenv -c Step1 -r 0 --result-dir="$results/cutoff" \
           '--*.buoy.mobility.initialX=3000m' \
           '--**.wlan[0].radio.receiver.analogModel.defaultSensitivity=-80dBm'

      Spreading and absorption leave too little power to meet the
      new threshold. The buoy reports ``packetReceived:count = 0``.
      If the delay command prints ``nan``, there were no arrivals
      to average. Use the :doc:`physics explorer <explorer>` to see
      how distance changes transmission loss.

---

Step 2. Find the missing reading
-----------------------------------------------

Use the :doc:`gateway timeline </doc/src/users-guide/ch-observations>`
to distinguish receipt at the buoy from departure towards shore.
A packet can make every crossing and still arrive too late. In this
step the buoy limits both the rate at which it sends and the age of
the readings it will forward. Predict which limit acts first by
comparing the next available departure time with the time a reading
expires.

:ned:`Step2GatewayToShore` adds a 100 Mbps
`EthernetLink <https://inet.omnetpp.org/docs/4.8/api/types/inet.node.ethernet.EthernetLink.html>`__
between ``buoy`` and ``shore``. Follow one row of your log through three
applications.

- :ned:`MarineObservationSource` on ``sensor`` sends ``"temp=12.4C"`` at
  1, 4 and 7 s. All three readings have ``sourceId = 42``.
- :ned:`MarineObservationGateway` on ``buoy`` holds up to 16 records in
  a first-in, first-out queue. It spaces transmissions by at least 0.5 s
  and applies a 20 s age limit.
- :ned:`MarineObservationSink` on ``shore`` counts each
  ``(sourceId, sequence)`` pair once.

Check ``$results/Step2/Step2-#0.sca``. Each reading carries 10 bytes
of temperature text, so ``shore.app[0]`` should report ``unique = 3``
and ``uniquePayloadBytes = 30``. The payload counter excludes the
observation header.

Why did the first arrival at the buoy move from 1.2055 to
**1.1935 s**? The observation has a 23-byte header and 10 bytes of
text. Together they replace the 48-byte payload from Step 1.
Sending 15 fewer bytes at 10,000 bit/s saves exactly 12 ms.
Nothing about the water changed.

**First slow down the buoy.** Keep taking samples every 3 s, but
make the buoy wait at least 5 s between submissions. Then repeat
with a 2 s age limit. Which of the three readings will disappear?

.. code-block:: bash

   ardora --release -u Cmdenv -c Step2 -r 0 --result-dir="$results/slow" \
     '--*.buoy.app[0].serviceInterval=5s'
   ardora --release -u Cmdenv -c Step2 -r 0 --result-dir="$results/queue" \
     '--*.buoy.app[0].serviceInterval=5s' \
     '--*.buoy.app[0].maxRecordAge=2s'
   grep -E 'expiredInQueue |unique |uniquePayloadBytes ' "$results"/{Step2,slow,queue}/*.sca

.. figure:: queue-deadlines.svg
   :width: 100%
   :alt: With five seconds between submissions the buoy sends at 1.1935, 6.1935 and 11.1935 s. With a two-second age limit the middle record expires at 6 s and the third leaves at 7.1935 s.

   Follow record 1 in both panels. In A the buoy sends it at 6.1935 s.
   In B it expires at 6 s, about 193.5 ms before the next opportunity.
   The green dots mark submissions by the buoy.

With the original 20 s limit all three readings arrive. With the
short limit the first reading leaves immediately at 1.1935 s. The
second reaches the buoy at 4.1935 s, already 193.5 ms old. Its
two seconds run out at **6 s**, measured from sampling at 4 s.

Why does the third survive? The last actual submission was still
at 1.1935 s. By the time the third reading reaches the buoy at
7.1935 s, the five-second wait is over. Look for ``expiredInQueue = 1``
at the buoy and ``unique = 2`` with ``uniquePayloadBytes = 20`` at shore.
You can now account for the missing reading without invoking a
single bit error.

---

Step 3. Compare energy over equal intervals
------------------------------------------------

Use the :doc:`optical budget </doc/src/users-guide/optical>` to
predict which transmissions can reach the buoy. Keep the
:doc:`listening cost </doc/src/users-guide/hybrid>` in both accounts.

Can a sensor save energy even if it keeps both modems powered?
In :ned:`Step3HybridOpticalAcoustic` the two underwater endpoints
face each other at 5 m depth, 10 m apart. The transmitter sends
520 nm light in a cone with a 20° half-angle. The geometry is the
same in both runs below.

A narrow optical beam concentrates power at a nearby receiver. It also
makes pointing important. At 10 m the radius of the cone is
:math:`10\tan(20^\circ) \approx 3.64` m in a plane perpendicular to
its axis. A receiver inside that circle still needs enough light and
must face the transmitter. Keep both modems aligned here so that you
can study the cost of changing interface. Include idle listening in
the energy you charge to the sensor.

The sensor chooses between an optical interface (``wlan[0]``) and
an acoustic one (``wlan[1]``). Its optical window runs from 0 to 6 s.
It prefers light at 1 and 4 s, then sends by sound at 7 s. The
selection rule uses estimated costs. To find the energy actually
drawn in the simulation, read the power of both radios at the battery.

Move the window beyond the run to force all three readings onto the
acoustic link. Keep both radios installed so the listening costs
remain in the comparison.

.. code-block:: bash

   ardora --release -u Cmdenv -c Step3 -r 0 --result-dir="$results/acoustic" \
     '--*.sensor.app[0].opticalAvailability="40s 41s"'
   for run in Step3 acoustic; do
       echo "$run"
       awk '/shore.app\[0\] unique / {print "Delivered", $NF}
            /energyStorage powerConsumption:timeavg / {
                printf "%s  %.5f J\n", $2, 18 * $NF
            }' "$results/$run"/*.sca
   done

Both runs deliver three readings. Each lasts 18 s, so multiply
time-average power in watts by 18 s to obtain joules.

.. list-table:: Energy drawn by the two underwater radios at each node
   :header-rows: 1

   * - Node
     - Light twice, sound once
     - Sound three times
     - Difference
   * - Sensor
     - 4.45408 J
     - 7.95096 J
     - 3.49688 J (44%)
   * - Buoy
     - 1.97058 J
     - 2.80608 J
     - 0.83550 J (30%)

**Check the sensor by hand.** The optical and acoustic radios draw
0.05 and 0.10 W when idle. Leaving both idle for 18 s would cost
2.70 J. Each acoustic transmission replaces 0.1768 s of listening
with a 10 W transmission. Add only the extra power for that interval.

.. math::

   E_{\mathrm{sound}} = 2.70 + 3(10 - 0.10)\,0.1768
                      = 7.95096\ \mathrm{J}

For the hybrid run, replace two of those acoustic bursts with optical
bursts that each last 0.000768 s at 2.5 W. The extra cost per optical
burst is only (2.5 − 0.05) × 0.000768 ≈ 0.00188 J. The idle cost now
accounts for most of the sensor's energy.

**Why does the buoy draw less than 2.70 J?** In the hybrid run its
optical receiver stays in the busy state between and after optical
receptions. INET charges 5 mW for that state in this configuration,
compared with 50 mW for idle listening. Most of the buoy's apparent
saving comes from that difference. In the :doc:`Chapter 3 control
</doc/src/users-guide/at-sea>`, assigning 50 mW to both states raises
the hybrid buoy's consumption to **2.73551 J**. The sensor still
uses 4.45408 J.

.. caution::

   The last battery sample can precede the end of the run. In the
   hybrid case ``residualEnergyCapacity:last`` shows 997.1694 J at
   7.1768 s. The sensor still draws 0.15 W for another 10.8232 s.
   Subtracting the last sample from 1,000 J misses about **1.62 J**.
   The time average includes that quiet interval.

---

.. _step-4-delay-tolerant-custody-delivery-bpv7:

Step 4. Wait for a contact with shore
----------------------------------------------

Draw the :doc:`contact window </doc/src/users-guide/contacts>`
on your timeline before starting the run.

Keep the two underwater links from Step 3. This time the buoy
stores the readings until it has permission to send them to shore.

The sensor still takes readings at 1, 4 and 7 s. The buoy cannot send
anything to shore until 10 s. By then the oldest reading is already
9 s old. Would you still use it?

Work out the ages at opening before looking at the table. The three
samples are 9, 6 and 3 s old. If the buoy sends them one second apart
in arrival order, their ages at departure will be 9, 7 and 5 s. Which
one will fail an eight-second age check even if the surface link is
almost instantaneous?

The buoy now stores each observation in a Bundle Protocol version 7
(BPv7) message called a **bundle**. This form of delay-tolerant networking
(DTN) separates accepting a reading from sending it over the next link.

Two windows govern :ned:`Step4DtnScheduledDelivery`. The buoy can
accept readings for storage throughout the 20 s run. Its adapter
can send them to shore only from 10 s up to, but excluding, 14 s.
At one submission per second the four possible starts are 10, 11,
12 and 13 s. Three bundles are waiting when the window opens.

.. list-table:: The log of one source, with simulation times rounded to milliseconds
   :header-rows: 1

   * - Sequence
     - Sampled (s)
     - At buoy (s)
     - Sent to shore (s)
     - At sink (s)
     - Age (s)
   * - 0
     - 1
     - 1.001
     - 10
     - 10.001
     - 9.001
   * - 1
     - 4
     - 4.001
     - 11
     - 11.001
     - 7.001
   * - 2
     - 7
     - 7.183
     - 12
     - 12.001
     - 5.001

The slowest underwater transmission delivered the **youngest** reading
to shore. Its shorter wait at the buoy more than made up for its
extra time in the water. A faster modem alone would leave the
three shore arrival times unchanged as long as all three bundles
were still waiting in the same order at 10 s.

In ``$results/Step4/Step4-#0.sca`` check ``dtnAdmitted = 3`` at the
gateway (``buoy.app[0]``), ``submitted = 3`` at its UDP adapter
(``buoy.app[1]``) and ``unique = 3`` at the sink (``shore.app[1]``).
The :doc:`bundle chapter </doc/src/users-guide/ch-bundles>` explains
how the contact schedule controls the adapter.

.. admonition:: Which reading expires at shore?

   Tighten the shore sink's ``maxRecordAge`` to 8 s while the DTN contact still
   opens at t = 10 s:

   .. code-block:: shell

      ardora --release -u Cmdenv -c Step4 -r 0 --result-dir="$results/expiry" \
        '--*.shore.app[1].maxRecordAge=8s'

   **Compare with Step 2.** The buoy still admits all three bundles
   (``buoy.app[0] dtnAdmitted = 3``), but at the shore sink
   ``shore.app[1] unique = 2`` and ``expiredAtDestination = 1``. Record 0
   (created at t = 1 s, age ~9 s at delivery) exceeds the 8 s
   freshness threshold, while records 1 (t = 4 s) and 2
   (t = 7 s) arrive fresh. Both experiments leave the operator with
   two readings. In Step 2 the buoy discarded sequence 1. Here all
   three crossed the shore link and the sink discarded sequence 0.

   The first record reaches shore at 10.0010116 s, so its age is
   9.0010116 s. Setting the limit to that exact age still rejects it.
   Increasing the limit by one simulation tick (1 ns) admits it.

   .. code-block:: bash

      grep -E 'dtnAdmitted |buoy.app\[1\] submitted |unique |expiredAtDestination ' \
          "$results"/{Step4,expiry}/*.sca

---

Step 5. Check what the animation shows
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

Compare admissions, adapter submissions, unique deliveries and mean
radio power in the two baseline runs. The following Bash commands remove the
different network names before comparing the selected scalar rows.

.. code-block:: bash

   for step in Step4 Step5; do
       awk '$1=="scalar" && ($3=="dtnAdmitted" || $3=="unique" ||
            ($3=="powerConsumption:timeavg" && $2 ~ /energyStorage$/) ||
            ($2 ~ /buoy\.app\[1\]$/ && $3=="submitted")) {
            sub(/^[^.]+\./, "", $2); print $2, $3, $4
       }' "$results/$step/$step-#0.sca" | sort | tee "$results/$step.txt"
   done
   diff -u "$results/Step4.txt" "$results/Step5.txt"

Expect five rows per run and an empty diff. Agreement covers these values
for run 0. Packet timing requires a separate event or vector comparison.

---

Where did the missing reading go?
---------------------------------

.. figure:: debug-funnel.svg
   :width: 100%
   :align: center
   :alt: Trace a missing reading through reception, channel access, IP addressing, gateway expiry and bundle contacts.

   Start with the last event you can confirm. For the lost reading in
   Step 2, the buoy has already decoded and accepted the packet. Start
   at its queue. For a silent buoy in Step 1, start at the underwater
   receiver.

Rerun the affected configuration with ``--cmdenv-express-mode=false``.
Use the following questions to locate the first missing event.
For each answer, check :doc:`what the sender can confirm
</doc/src/users-guide/confirmation>` against the receiver's log.

1. **Did enough power reach the receiver?** Compare the received power
   with ``defaultSensitivity`` for sound or ``sensitivity`` for light.
   Check interference as well. Allow the full acoustic frame duration
   in ``mediumLimitCache.maxTransmissionDuration``. For light, use the
   nodes' orientations (``initialHeading``) to check both
   ``beamHalfAngle`` and ``fieldOfViewHalfAngle``. Verify the separation
   exceeds ``minimumDistance``.
2. **Did the sender get a turn?** Look for MAC drops and queue overflow.
   A distant sender can start before hearing a competing burst.
   Check which frames reserve the channel. Broadcasts in the
   :doc:`capstone </showcases/maritimecapstone/doc/index>` bypass
   the Slotted FAMA handshake.
3. **Could the datagram cross the interface?** Some examples have MTUs
   of just 100 to 256 bytes. Include headers when comparing the datagram
   with ``egressIpv4Mtu``. Check address resolution and static routes
   against ``interfaces.xml``.
4. **Did the gateway keep the reading long enough to send it?** Look
   for ``expiredOnArrival`` and ``expiredInQueue`` to distinguish a late
   arrival from a long wait. Check ``overflow`` and ``admissionRefused``
   on the relevant gateway, :ned:`MarineObservationGateway` or
   :ned:`MarineDtnMultiBearerGateway`.
5. **Was there a usable contact?** Inspect :ned:`BundleProtocolAgent`
   and its adapter (:ned:`BundleUdpCla` or :ned:`BundleTcpCla`). Check
   that ``contacts`` open before ``sim-time-limit`` and that the destination
   endpoint ID agrees with ``routes`` and ``localServiceEids``. Finally,
   compute the age on arrival and compare it with the sink's
   ``maxRecordAge``.

Check all five steps
--------------------

For each row, identify which node can answer the question. A
sender can report a submission. Only the receiver can tell you
whether the application got the reading.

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
     - Airtime accounts for 188.8 ms at 25 m. At 3 km the tighter sensitivity limit prevents reception.
   * - **Step 2**
     - ``unique = 3`` (30 B)
     - 5 s spacing, 2 s max age
     - Record 1 expires at the buoy before its turn to leave.
   * - **Step 3**
     - 3 delivered, 4.45 J sensor
     - Acoustic-only (7.95 J sensor)
     - Short-range optics cut sensor drain by 3.50 J for the same workload
   * - **Step 4**
     - ``dtnAdmitted = 3``, ``unique = 3``
     - 8 s sink ``maxRecordAge``
     - Record 0 is 9 s old at contact opening and 9.001 s old when shore rejects it.
   * - **Step 5**
     - Same selected scalars as Step 4
     - Live 3D OSG overlays
     - Compare the recorded deliveries and power even if the animation looks right.

The automated check runs all five baselines, including the 3D configuration,
and selected variations. Open another shell at the ARDORA root. Load OMNeT++,
INET and ARDORA there before running the check.

.. code-block:: shell

   python3 tests/maritime/maritime.py tutorial --mode release

The output includes the simulation commands, logs, scalar and vector results
and CSV exports. A failure identifies the affected run directory. Continue
with the :doc:`maritime learning path </showcases/maritime/index>` for checked
navigation and cooperative fleet experiments. The runner guide
``tests/maritime/README.md`` gives the commands and the study-specific source
and checker paths.

What the missing reading taught us
----------------------------------

Return to the two runs that each delivered only two useful readings.
With the 2 s queue limit in Step 2, the buoy received the second
reading but never submitted it. With the 8 s sink limit in Step 4,
the oldest reading crossed the surface link and failed the age check
at shore. The count alone cannot tell these cases apart. The first
blank cell in each row tells you where to look.

Now change the first row. Suppose the sensor has to learn the buoy's
address over the water. Add a request and a reply before the first
data frame. In :doc:`the gateway example </doc/src/users-guide/ch-maritime>`,
compare the time spent on those two frames with the entire time spent
on the surface link.

For further practice, choose a different observation point.

- Find out how a vehicle can report arrival and miss its sampling
  site in the :doc:`autonomous survey tutorial <autonomous-survey>`.
- Pick a channel, access rule, route and surface link for your own
  scenario using the
  :doc:`learning paths, model choices and glossary <learning-map>`.
- In the
  :doc:`Interactive Maritime Physics Explorer <explorer>`,
  vary the range in the link budget. Then change the relay’s depth
  advantage and predict how long it will wait before forwarding.

Use the :doc:`course map </doc/src/course>` to choose the next experiment
from the point where your reading disappeared.
